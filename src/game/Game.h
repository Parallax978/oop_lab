#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <typeinfo>
#include <utility>
#include <vector>
#include "AreaAttack.h"
#include "AttackBoost.h"
#include "AttackBooster.h"
#include "Burning.h"
#include "Difficulty.h"
#include "EnemyCreation.h"
#include "EnergyBattery.h"
#include "Field.h"
#include "GameCommand.h"
#include "GameSaveData.h"
#include "GameTypes.h"
#include "Healing.h"
#include "HealthPack.h"
#include "IGameSession.h"
#include "ItemPickupStatus.h"
#include "LevelData.h"
#include "LevelStrategyConcept.h"
#include "Overload.h"
#include "RangedAttack.h"
#include "RenderState.h"
#include "Robot.h"
#include "RobotFactory.h"
#include "Shield.h"
#include "Slowness.h"
#include "Teleportation.h"

namespace game_detail {
inline SavedStatusData serializeStatus(const IStatus& status) {
    SavedStatusData data;
    data.typeId = std::string(status.getTypeId());
    if (const auto* s = dynamic_cast<const Slowness*>(&status)) {
        data.param1 = s->getTurnsLeft();
    } else if (const auto* o = dynamic_cast<const Overload*>(&status)) {
        data.param1 = o->getTurnsLeft();
    } else if (const auto* b = dynamic_cast<const Burning*>(&status)) {
        data.param1 = b->getTurnsLeft();
        data.param2 = b->getDamagePerTurn();
    } else if (const auto* sh = dynamic_cast<const Shield*>(&status)) {
        data.param1 = sh->getDamageCapacity();
    } else if (const auto* ab = dynamic_cast<const AttackBoost*>(&status)) {
        data.param1 = ab->getBonus();
        data.param2 = ab->getTurnsLeft();
    } else if (const auto* ip = dynamic_cast<const ItemPickupStatus*>(&status)) {
        if (const IItem* item = ip->getItem()) {
            data.itemTypeId = std::string(item->getTypeId());
        }
    }
    return data;
}

inline std::unique_ptr<IItem> deserializeItem(std::string_view typeId) {
    if (typeId == "health_pack")    return std::make_unique<HealthPack>();
    if (typeId == "energy_battery") return std::make_unique<EnergyBattery>();
    if (typeId == "attack_booster") return std::make_unique<AttackBooster>();
    return nullptr;
}

inline std::unique_ptr<IStatus> deserializeStatus(const SavedStatusData& data) {
    if (data.typeId == "slowness")     return std::make_unique<Slowness>(data.param1);
    if (data.typeId == "overload")     return std::make_unique<Overload>(data.param1);
    if (data.typeId == "burning")      return std::make_unique<Burning>(data.param1, data.param2);
    if (data.typeId == "shield")       return std::make_unique<Shield>(data.param1);
    if (data.typeId == "attack_boost") return std::make_unique<AttackBoost>(data.param1, data.param2);
    if (data.typeId == "item_pickup") {
        auto item = deserializeItem(data.itemTypeId);
        if (!item) return nullptr;
        return std::make_unique<ItemPickupStatus>(std::move(item));
    }
    return nullptr;
}

inline std::unique_ptr<IAbility> deserializeAbility(const SavedAbilityData& data) {
    if (data.typeId == "area_attack")   return std::make_unique<AreaAttack>(data.upgradeParam);
    if (data.typeId == "ranged_attack") return std::make_unique<RangedAttack>(data.upgradeParam);
    if (data.typeId == "healing")       return std::make_unique<Healing>(data.upgradeParam);
    if (data.typeId == "teleportation") return std::make_unique<Teleportation>(data.upgradeParam);
    return nullptr;
}
}

template <LevelStrategyConcept LevelStrategy>
class Game : public IGameSession {
public:
    explicit Game(LevelStrategy strategy = LevelStrategy{})
        : levelStrategy_(std::move(strategy)) {}

    void startNewGame(const DifficultyConfig& difficulty) override {
        difficulty_ = difficulty;
        currentLevel_ = 1;
        turnNumber_ = 1;
        state_ = GameState::InProgress;
        abilityUsedThisTurn_ = false;
        showStatusCells_ = true;
        endPlayerTurnAfterRankUp_ = false;
        message_.clear();

        LevelData level = levelStrategy_.buildLevel(currentLevel_, nullptr, difficulty_);
        field_ = std::move(level.field);
        player_ = level.player;
        lastRewardedRank_ = player_->getRank();

        pendingAbilityChoices_.clear();
        pendingAbilityChoices_.push_back(std::make_unique<AreaAttack>());
        pendingAbilityChoices_.push_back(std::make_unique<RangedAttack>());
        pendingAbilityChoices_.push_back(std::make_unique<Healing>());
        pendingAbilityChoices_.push_back(std::make_unique<Teleportation>());
        phase_ = GamePhase::SelectingStartingAbility;
    }

    void handleCommand(const GameCommand& command) override {
        switch (phase_) {
        case GamePhase::SelectingStartingAbility:
            handleStartingAbilityCommand(command);
            break;
        case GamePhase::PlayerTurn:
            handlePlayerTurnCommand(command);
            break;
        case GamePhase::TargetingAbility:
            handleTargetingCommand(command);
            break;
        case GamePhase::InventoryOpen:
            handleInventoryCommand(command);
            break;
        case GamePhase::RankUpSelection:
            handleRankUpCommand(command);
            break;
        case GamePhase::EnemyTurn:
            if (command.type == CommandType::ToggleStatusCells) {
                showStatusCells_ = !showStatusCells_;
            }
            break;
        case GamePhase::Finished:
            break;
        }
    }

    bool stepEnemyTurn() override {
        if (phase_ != GamePhase::EnemyTurn || state_ != GameState::InProgress || !field_ || !player_) {
            return false;
        }

        const auto& robots = field_->getRobots();
        while (activeEnemyIndex_ < robots.size()) {
            Robot* robot = robots[activeEnemyIndex_].second.get();
            if (!robot || robot->isPlayer() || !robot->isAlive()) {
                ++activeEnemyIndex_;
                activeEnemyStarted_ = false;
                continue;
            }

            if (!activeEnemyStarted_) {
                activeEnemyStarted_ = true;
                activeEnemyMovesLeft_ = robot->getSpeed();
                activeEnemyRetreating_ = false;
                if (tryUseEnemyAbility(*robot, activeEnemyRetreating_)) {
                    return true;
                }
            }

            const auto playerPosOpt = field_->getRobotPosition(player_);
            const auto enemyPosOpt = field_->getRobotPosition(robot);
            if (!playerPosOpt || !enemyPosOpt) {
                checkLevelOrGameState();
                return false;
            }

            const Point playerPos = *playerPosOpt;
            const Point enemyPos = *enemyPosOpt;
            Point step = enemyPos;

            if (activeEnemyRetreating_) {
                if (activeEnemyMovesLeft_ <= 0 || !robot->canMove()) {
                    ++activeEnemyIndex_;
                    activeEnemyStarted_ = false;
                    continue;
                }
                constexpr std::array<Point, 4> directions = {{{0, -1}, {0, 1}, {-1, 0}, {1, 0}}};
                std::optional<Point> bestStep;
                int bestDistance = enemyPos.distance(playerPos);
                for (const Point& dir : directions) {
                    const Point candidate{enemyPos.x + dir.x, enemyPos.y + dir.y};
                    if (!field_->isWalkable(candidate) || field_->getRobotAt(candidate)) continue;
                    if (field_->getCell(candidate).getMoveCost() >
                        robot->getEnergy() / robot->getMoveEnergyCost()) continue;
                    const int distance = candidate.distance(playerPos);
                    if (distance > bestDistance) {
                        bestDistance = distance;
                        bestStep = candidate;
                    }
                }
                if (!bestStep) {
                    ++activeEnemyIndex_;
                    activeEnemyStarted_ = false;
                    continue;
                }
                step = *bestStep;
            } else {
                if (playerPos.x > enemyPos.x) ++step.x;
                else if (playerPos.x < enemyPos.x) --step.x;
                else if (playerPos.y > enemyPos.y) ++step.y;
                else if (playerPos.y < enemyPos.y) --step.y;
            }

            const ActionResult result = field_->moveRobot(
                robot, step, activeEnemyMovesLeft_ > 0 && robot->canMove());
            if (result == ActionResult::Moved) {
                --activeEnemyMovesLeft_;
                message_ = "Enemy turn";
                return true;
            }
            if (result == ActionResult::Interacted) {
                message_ = "Enemy interaction completed";
                ++activeEnemyIndex_;
                activeEnemyStarted_ = false;
                checkLevelOrGameState();
                return state_ == GameState::InProgress && phase_ == GamePhase::EnemyTurn;
            }

            ++activeEnemyIndex_;
            activeEnemyStarted_ = false;
        }

        processFactories();
        endTurn();
        if (state_ == GameState::InProgress && phase_ == GamePhase::EnemyTurn) {
            beginPlayerTurn();
        }
        return false;
    }

    bool canSaveOrLoad() const override {
        return state_ == GameState::InProgress &&
               phase_ == GamePhase::PlayerTurn &&
               field_ != nullptr &&
               player_ != nullptr &&
               player_->isAlive();
    }

    bool isFinished() const override {
        return phase_ == GamePhase::Finished;
    }

    GamePhase getPhase() const override {
        return phase_;
    }

    GameState getState() const override {
        return state_;
    }

    std::string_view getModeId() const override {
        return levelStrategy_.getModeId();
    }

    GameRenderState buildRenderState() const override {
        GameRenderState rs;
        rs.field = field_.get();
        rs.player = player_;
        rs.modeName = levelStrategy_.getDisplayName();
        rs.difficultyName = std::string(DifficultySystem::difficultyName(difficulty_.level));
        rs.activeModifiers = DifficultySystem::describeActiveModifiers(difficulty_.activeModifiers);
        rs.currentLevel = currentLevel_;
        rs.totalLevels = levelStrategy_.getTotalLevels();
        rs.turnNumber = turnNumber_;
        rs.movesLeft = (phase_ == GamePhase::PlayerTurn || phase_ == GamePhase::TargetingAbility)
            ? movesLeft_ : -1;
        rs.maxMoves = maxMoves_;
        rs.phase = phase_;
        rs.state = state_;
        rs.showStatusCells = showStatusCells_;
        if (phase_ == GamePhase::TargetingAbility) {
            rs.selectedTarget = targetingCursor_;
        }
        rs.message = message_;

        if (phase_ == GamePhase::SelectingStartingAbility) {
            rs.overlayMenuTitle = "Choose your starting ability";
            for (std::size_t i = 0; i < pendingAbilityChoices_.size(); ++i) {
                const auto& ability = pendingAbilityChoices_[i];
                rs.overlayMenuOptions.push_back(
                    std::to_string(i + 1) + ". " + std::string(ability->getName()) +
                    " - " + std::to_string(ability->getEnergyCost()) + " energy");
            }
            rs.overlayMenuFooter = "Choose a slot (1-4) to start.";
        } else if (phase_ == GamePhase::RankUpSelection && player_) {
            rs.overlayMenuTitle = "Rank " + std::to_string(lastRewardedRank_ + 1) +
                                  " reached - choose one reward";
            const bool allowUpgrades = !hasModifier(
                difficulty_.activeModifiers, GameModifier::NoAbilityUpgrades);
            if (allowUpgrades) {
                for (std::size_t i = 0; i < player_->getAbilityCount(); ++i) {
                    rs.overlayMenuOptions.push_back(
                        std::to_string(rs.overlayMenuOptions.size() + 1) + ". Upgrade " +
                        std::string(player_->getAbility(i)->getName()));
                }
            }
            for (const auto& ability : pendingAbilityChoices_) {
                rs.overlayMenuOptions.push_back(
                    std::to_string(rs.overlayMenuOptions.size() + 1) + ". Learn " +
                    std::string(ability->getName()));
            }
            rs.overlayMenuFooter = allowUpgrades
                ? "Choose a slot to upgrade or learn an ability."
                : "Modifier active: ability upgrades disabled. Choose a new ability.";
        } else if (phase_ == GamePhase::InventoryOpen && player_) {
            if (const auto* inv = player_->getInventory()) {
                rs.overlayMenuTitle = "Inventory " + std::to_string(inv->getItemCount()) + "/" +
                                      std::to_string(inv->getCapacity());
                for (std::size_t i = 0; i < inv->getItemCount(); ++i) {
                    const IItem* item = inv->getItem(i);
                    rs.overlayMenuOptions.push_back(
                        std::to_string(i + 1) + ". " + std::string(item->getName()) +
                        " - " + item->getDescription() +
                        (item->canUse(*player_) ? "" : " (unavailable)"));
                }
                if (rs.overlayMenuOptions.empty()) {
                    rs.overlayMenuOptions.push_back("Empty");
                }
                rs.overlayMenuFooter =
                    "Choose slot to use item | Inventory / Cancel - back (does not end turn).";
            }
        }
        return rs;
    }

    GameSaveData exportSaveData() const override {
        GameSaveData data;
        data.formatVersion = 1;
        data.modeId = std::string(levelStrategy_.getModeId());
        data.totalLevels = levelStrategy_.getTotalLevels().value_or(0);
        if constexpr (requires(const LevelStrategy& s) { s.getFilePath(); }) {
            data.levelsFilePath = levelStrategy_.getFilePath().string();
        }

        data.difficulty = difficulty_.level;
        data.activeModifiersMask = static_cast<std::uint8_t>(difficulty_.activeModifiers);
        data.abilityUsedThisTurn = abilityUsedThisTurn_;

        data.currentLevel = currentLevel_;
        data.turnNumber = turnNumber_;
        data.movesLeft = movesLeft_;
        data.maxMoves = maxMoves_;
        data.lastRewardedRank = lastRewardedRank_;
        data.showStatusCells = showStatusCells_;

        if (!field_) return data;

        data.width = field_->getWidth();
        data.height = field_->getHeight();
        data.cells.reserve(static_cast<std::size_t>(data.width) *
                           static_cast<std::size_t>(data.height));
        for (int y = 0; y < data.height; ++y) {
            for (int x = 0; x < data.width; ++x) {
                const Cell& cell = field_->getCell({x, y});
                SavedCellData cellData;
                cellData.walkable = cell.isWalkable();
                cellData.moveCost = cell.getMoveCost();
                cellData.discovered = cell.isDiscovered();
                for (std::size_t i = 0; i < cell.getStatusCount(); ++i) {
                    const IStatus* status = cell.getStatus(i);
                    if (!status || status->isExpired()) continue;
                    cellData.statuses.push_back(game_detail::serializeStatus(*status));
                }
                data.cells.push_back(std::move(cellData));
            }
        }

        for (const auto& factory : field_->getFactories()) {
            data.factories.push_back(SavedFactoryData{
                factory->getTopLeft(),
                factory->getSpawnInterval(),
                factory->getTurnsUntilSpawn()
            });
        }

        for (const auto& [pos, robot] : field_->getRobots()) {
            if (!robot || !robot->isAlive()) continue;
            SavedRobotData rd;
            rd.position = pos;
            rd.rawState = robot->exportRawState();
            for (std::size_t i = 0; i < robot->getAbilityCount(); ++i) {
                const IAbility* ability = robot->getAbility(i);
                rd.abilities.push_back(SavedAbilityData{
                    std::string(ability->getTypeId()),
                    ability->getUpgradeParam()
                });
            }
            if (const auto* inv = robot->getInventory()) {
                rd.inventoryCapacity = inv->getCapacity();
                for (std::size_t i = 0; i < inv->getItemCount(); ++i) {
                    if (const IItem* item = inv->getItem(i)) {
                        rd.inventoryItems.emplace_back(item->getTypeId());
                    }
                }
            }
            for (std::size_t i = 0; i < robot->getStatusCount(); ++i) {
                const IStatus* status = robot->getStatus(i);
                if (!status || status->isExpired()) continue;
                rd.statuses.push_back(game_detail::serializeStatus(*status));
            }
            data.robots.push_back(std::move(rd));
        }
        return data;
    }

    void loadFromSaveData(const GameSaveData& data) override {
        auto newField = std::make_unique<Field>(data.width, data.height);

        for (int y = 0; y < data.height; ++y) {
            for (int x = 0; x < data.width; ++x) {
                const std::size_t idx =
                    static_cast<std::size_t>(y) * static_cast<std::size_t>(data.width) +
                    static_cast<std::size_t>(x);
                const SavedCellData& cd = data.cells[idx];
                Cell& cell = newField->getCell({x, y});
                cell.setWalkable(cd.walkable);
                cell.setMoveCost(cd.moveCost);
                cell.setDiscovered(cd.discovered);
                for (const SavedStatusData& sd : cd.statuses) {
                    auto status = game_detail::deserializeStatus(sd);
                    if (status) cell.addStatus(std::move(status));
                }
            }
        }

        for (const SavedFactoryData& fd : data.factories) {
            newField->addFactory(std::make_unique<RobotFactory>(
                fd.topLeft, fd.spawnInterval, fd.turnsUntilSpawn));
        }

        Robot* loadedPlayer = nullptr;
        for (const SavedRobotData& rd : data.robots) {
            auto robot = Robot::fromRawState(rd.rawState);
            for (const SavedAbilityData& ad : rd.abilities) {
                auto ability = game_detail::deserializeAbility(ad);
                if (ability) robot->addAbility(std::move(ability));
            }
            if (auto* inv = robot->getInventory()) {
                for (const std::string& itemId : rd.inventoryItems) {
                    auto item = game_detail::deserializeItem(itemId);
                    if (item) inv->addItem(std::move(item));
                }
            }
            for (const SavedStatusData& sd : rd.statuses) {
                auto status = game_detail::deserializeStatus(sd);
                if (status) robot->restoreStatusRaw(std::move(status));
            }
            if (robot->isPlayer()) {
                loadedPlayer = robot.get();
            }
            newField->placeRobotRaw(std::move(robot), rd.position);
        }

        difficulty_ = DifficultySystem::fromSaved(data.difficulty, data.activeModifiersMask);
        abilityUsedThisTurn_ = data.abilityUsedThisTurn;
        currentLevel_ = data.currentLevel;
        turnNumber_ = data.turnNumber;
        movesLeft_ = data.movesLeft;
        maxMoves_ = data.maxMoves;
        lastRewardedRank_ = data.lastRewardedRank;
        showStatusCells_ = data.showStatusCells;
        field_ = std::move(newField);
        player_ = loadedPlayer;
        state_ = GameState::InProgress;
        phase_ = GamePhase::PlayerTurn;
        endPlayerTurnAfterRankUp_ = false;
        pendingAbilityChoices_.clear();
        message_ = "Game loaded.";

        if (player_) {
            if (const auto pos = field_->getRobotPosition(player_)) {
                field_->updateFogOfWar(*pos, player_->getViewRadius());
            }
        }
    }

    void setNotification(std::string message) override {
        message_ = std::move(message);
    }

private:
    void handleStartingAbilityCommand(const GameCommand& command) {
        if (!command.slotIndex.has_value()) return;
        const std::size_t idx = *command.slotIndex;
        if (idx >= pendingAbilityChoices_.size()) return;
        if (pendingAbilityChoices_[idx]->getEnergyCost() > player_->getEnergy()) return;

        player_->addAbility(std::move(pendingAbilityChoices_[idx]));
        pendingAbilityChoices_.clear();
        beginPlayerTurn();
    }

    void beginPlayerTurn() {
        if (!field_ || !player_ || !player_->isAlive()) {
            checkLevelOrGameState();
            return;
        }

        abilityUsedThisTurn_ = false;
        if (hasModifier(difficulty_.activeModifiers, GameModifier::RandomStatusEachTurn)) {
            auto randomStatus = DifficultySystem::createRandomTurnStatus();
            if (randomStatus) {
                const std::string statusName(randomStatus->getName());
                if (player_->addStatus(std::move(randomStatus))) {
                    message_ = "Modifier applied status: " + statusName;
                }
            }
        }

        maxMoves_ = player_->getSpeed();
        movesLeft_ = maxMoves_;
        if (const auto pos = field_->getRobotPosition(player_)) {
            field_->updateFogOfWar(*pos, player_->getViewRadius());
        }

        if (checkPendingRankUp(false)) return;

        if (!canPlayerAct(movesLeft_)) {
            message_ = "No available actions. Your turn has ended.";
            beginEnemyTurn();
            return;
        }
        phase_ = GamePhase::PlayerTurn;
    }

    void handlePlayerTurnCommand(const GameCommand& command) {
        switch (command.type) {
        case CommandType::ToggleStatusCells:
            showStatusCells_ = !showStatusCells_;
            return;
        case CommandType::EndTurn:
            message_.clear();
            beginEnemyTurn();
            return;
        case CommandType::OpenInventory:
            phase_ = GamePhase::InventoryOpen;
            return;
        case CommandType::MoveUp:
            processPlayerMove(0, -1);
            return;
        case CommandType::MoveDown:
            processPlayerMove(0, 1);
            return;
        case CommandType::MoveLeft:
            processPlayerMove(-1, 0);
            return;
        case CommandType::MoveRight:
            processPlayerMove(1, 0);
            return;
        default:
            if (command.slotIndex.has_value()) {
                beginPlayerAbility(*command.slotIndex);
            }
            return;
        }
    }

    void processPlayerMove(int dx, int dy) {
        const auto posOpt = field_->getRobotPosition(player_);
        if (!posOpt.has_value()) {
            checkLevelOrGameState();
            return;
        }
        const Point target{posOpt->x + dx, posOpt->y + dy};
        const ActionResult result = field_->moveRobot(
            player_, target, movesLeft_ > 0 && player_->canMove());

        switch (result) {
        case ActionResult::Moved:
            --movesLeft_;
            message_.clear();
            if (const auto newPos = field_->getRobotPosition(player_)) {
                field_->updateFogOfWar(*newPos, player_->getViewRadius());
            }
            if (!canPlayerAct(movesLeft_)) {
                message_ = "No available actions. Your turn has ended.";
                beginEnemyTurn();
            }
            break;
        case ActionResult::Interacted: {
            message_ = "Interaction completed. Your turn has ended.";
            field_->cleanupDeadRobots();
            const int levelBefore = currentLevel_;
            checkLevelOrGameState();
            if (state_ != GameState::InProgress || currentLevel_ != levelBefore) return;
            if (checkPendingRankUp(true)) return;
            beginEnemyTurn();
            break;
        }
        case ActionResult::Blocked:
            message_ = "You can't move in this direction";
            break;
        case ActionResult::NoEnergy:
            message_ = "You don't have enough energy for this action";
            break;
        case ActionResult::NoMoves:
            message_ = player_->canMove()
                ? "You have no moves left"
                : "An active status prevents you from moving";
            break;
        }
    }

    void beginPlayerAbility(std::size_t index) {
        if (hasModifier(difficulty_.activeModifiers, GameModifier::OneAbilityPerTurn) &&
            abilityUsedThisTurn_) {
            message_ = "Modifier active: you can use only 1 ability per turn";
            return;
        }
        const IAbility* ability = player_->getAbility(index);
        if (!ability) {
            message_ = "You don't have an ability in this slot";
            return;
        }
        if (player_->getEnergy() < ability->getEnergyCost()) {
            message_ = "You don't have enough energy for this ability";
            return;
        }
        const auto posOpt = field_->getRobotPosition(player_);
        if (!posOpt.has_value()) return;

        if (ability->requiresTarget()) {
            pendingAbilityIndex_ = index;
            targetingCursor_ = *posOpt;
            message_ = std::string(ability->getName()) + " - range: " +
                       std::to_string(ability->getRange());
            phase_ = GamePhase::TargetingAbility;
            return;
        }
        executePlayerAbility(index, *posOpt);
    }

    void handleTargetingCommand(const GameCommand& command) {
        const IAbility* ability = player_->getAbility(pendingAbilityIndex_);
        const auto startOpt = field_->getRobotPosition(player_);
        if (!ability || !startOpt) {
            phase_ = GamePhase::PlayerTurn;
            return;
        }

        if (command.type == CommandType::ToggleStatusCells) {
            showStatusCells_ = !showStatusCells_;
            return;
        }
        if (command.type == CommandType::Cancel) {
            message_ = "Ability cancelled";
            phase_ = GamePhase::PlayerTurn;
            return;
        }
        if (command.type == CommandType::Confirm) {
            executePlayerAbility(pendingAbilityIndex_, targetingCursor_);
            return;
        }

        Point next = targetingCursor_;
        if (command.type == CommandType::MoveUp)         --next.y;
        else if (command.type == CommandType::MoveDown)  ++next.y;
        else if (command.type == CommandType::MoveLeft)  --next.x;
        else if (command.type == CommandType::MoveRight) ++next.x;
        else return;

        if (field_->isInside(next) && startOpt->distance(next) <= ability->getRange()) {
            targetingCursor_ = next;
        }
    }

    void executePlayerAbility(std::size_t index, Point target) {
        const IAbility* ability = player_->getAbility(index);
        if (!ability) {
            phase_ = GamePhase::PlayerTurn;
            return;
        }
        const std::string abilityName(ability->getName());
        if (!player_->useAbility(index, *field_, target)) {
            message_ = "Cannot use this ability on the selected target";
            phase_ = GamePhase::PlayerTurn;
            return;
        }

        abilityUsedThisTurn_ = true;
        message_ = abilityName + " used";
        field_->cleanupDeadRobots();
        if (const auto pos = field_->getRobotPosition(player_)) {
            field_->updateFogOfWar(*pos, player_->getViewRadius());
        }

        const int levelBefore = currentLevel_;
        checkLevelOrGameState();
        if (state_ != GameState::InProgress || currentLevel_ != levelBefore) return;
        if (checkPendingRankUp(false)) return;

        phase_ = GamePhase::PlayerTurn;
        if (!canPlayerAct(movesLeft_)) {
            message_ = "No available actions. Your turn has ended.";
            beginEnemyTurn();
        }
    }

    void handleInventoryCommand(const GameCommand& command) {
        if (command.type == CommandType::Cancel || command.type == CommandType::OpenInventory) {
            phase_ = GamePhase::PlayerTurn;
            return;
        }
        if (!command.slotIndex.has_value()) return;
        auto* inventory = player_->getInventory();
        if (!inventory) {
            phase_ = GamePhase::PlayerTurn;
            return;
        }
        const std::size_t idx = *command.slotIndex;
        const IItem* item = inventory->getItem(idx);
        if (!item) return;

        const std::string name(item->getName());
        message_ = inventory->useItem(idx, *player_)
            ? name + " used"
            : "Cannot use " + name + " now. Item kept.";
        phase_ = GamePhase::PlayerTurn;
    }

    bool checkPendingRankUp(bool endTurnAfter) {
        if (!player_ || !player_->isAlive() || lastRewardedRank_ >= player_->getRank()) {
            return false;
        }

        std::vector<std::unique_ptr<IAbility>> newAbilities;
        newAbilities.push_back(std::make_unique<AreaAttack>());
        newAbilities.push_back(std::make_unique<RangedAttack>());
        newAbilities.push_back(std::make_unique<Healing>());
        newAbilities.push_back(std::make_unique<Teleportation>());
        std::erase_if(newAbilities, [this](const auto& candidate) {
            for (std::size_t i = 0; i < player_->getAbilityCount(); ++i) {
                if (typeid(*player_->getAbility(i)) == typeid(*candidate)) return true;
            }
            return false;
        });

        const bool noUpgrades = hasModifier(
            difficulty_.activeModifiers, GameModifier::NoAbilityUpgrades);
        if (noUpgrades && newAbilities.empty()) {
            lastRewardedRank_ = player_->getRank();
            message_ = "Rank " + std::to_string(lastRewardedRank_) +
                       " reached (upgrades disabled; all abilities already learned)";
            return false;
        }

        pendingAbilityChoices_ = std::move(newAbilities);
        endPlayerTurnAfterRankUp_ = endTurnAfter;
        phase_ = GamePhase::RankUpSelection;
        return true;
    }

    void handleRankUpCommand(const GameCommand& command) {
        if (!command.slotIndex.has_value()) return;
        const std::size_t choice = *command.slotIndex;
        const bool allowUpgrades = !hasModifier(
            difficulty_.activeModifiers, GameModifier::NoAbilityUpgrades);
        const std::size_t ownedCount = allowUpgrades ? player_->getAbilityCount() : 0;
        const std::size_t totalChoices = ownedCount + pendingAbilityChoices_.size();
        if (choice >= totalChoices) return;

        if (choice < ownedCount) {
            const std::string name(player_->getAbility(choice)->getName());
            if (!player_->upgradeAbility(choice)) return;
            message_ = name + " upgraded";
        } else {
            auto& ability = pendingAbilityChoices_[choice - ownedCount];
            const std::string name(ability->getName());
            if (!player_->addAbility(std::move(ability))) return;
            message_ = name + " learned (slot " +
                       std::to_string(player_->getAbilityCount()) + ")";
        }

        ++lastRewardedRank_;
        pendingAbilityChoices_.clear();

        if (checkPendingRankUp(endPlayerTurnAfterRankUp_)) return;

        if (endPlayerTurnAfterRankUp_) {
            endPlayerTurnAfterRankUp_ = false;
            beginEnemyTurn();
        } else {
            phase_ = GamePhase::PlayerTurn;
            if (!canPlayerAct(movesLeft_)) {
                beginEnemyTurn();
            }
        }
    }

    void beginEnemyTurn() {
        activeEnemyIndex_ = 0;
        activeEnemyStarted_ = false;
        activeEnemyMovesLeft_ = 0;
        activeEnemyRetreating_ = false;
        phase_ = GamePhase::EnemyTurn;
    }

    bool tryUseEnemyAbility(Robot& robot, bool& retreatingOut) {
        retreatingOut = false;
        const IAbility* ability = robot.getAbility(0);
        const auto enemyPosition = field_->getRobotPosition(&robot);
        const auto playerPosition = field_->getRobotPosition(player_);
        if (!robot.isAlive() || !ability || !enemyPosition || !playerPosition ||
            robot.getEnergy() < ability->getEnergyCost()) {
            return false;
        }

        Point target = *enemyPosition;
        bool teleporting = false;
        if (dynamic_cast<const Healing*>(ability)) {
            if (robot.getHp() == robot.getMaxHp()) return false;
        } else if (dynamic_cast<const Teleportation*>(ability)) {
            if (robot.getHp() > robot.getMaxHp() / 2) return false;
            int bestDistance = enemyPosition->distance(*playerPosition);
            std::optional<Point> destination;
            for (int y = 0; y < field_->getHeight(); ++y) {
                for (int x = 0; x < field_->getWidth(); ++x) {
                    const Point candidate{x, y};
                    if (enemyPosition->distance(candidate) > ability->getRange() ||
                        !field_->isWalkable(candidate) || field_->getRobotAt(candidate)) {
                        continue;
                    }
                    const int distance = candidate.distance(*playerPosition);
                    if (distance > bestDistance) {
                        bestDistance = distance;
                        destination = candidate;
                    }
                }
            }
            if (!destination) return false;
            target = *destination;
            teleporting = true;
        } else {
            return false;
        }

        const bool visibleBefore =
            enemyPosition->distance(*playerPosition) <= player_->getViewRadius();
        if (!robot.useAbility(0, *field_, target)) return false;
        retreatingOut = teleporting;

        const auto newPosition = field_->getRobotPosition(&robot);
        const bool visibleAfter = newPosition &&
            newPosition->distance(*playerPosition) <= player_->getViewRadius();
        if (visibleBefore || visibleAfter) {
            message_ = "Enemy used " + std::string(ability->getName());
            return true;
        }
        return false;
    }

    void processFactories() {
        for (const auto& factory : field_->getFactories()) {
            if (!factory->tick()) continue;
            const Point tl = factory->getTopLeft();
            bool spawned = false;
            for (int dy = -1; dy <= 2 && !spawned; ++dy) {
                for (int dx = -1; dx <= 2 && !spawned; ++dx) {
                    const Point spawnPt{tl.x + dx, tl.y + dy};
                    if (field_->isWalkable(spawnPt) && field_->getRobotAt(spawnPt) == nullptr) {
                        auto enemy = createEnemyRobot(15, 30, currentLevel_, difficulty_);
                        field_->addRobot(std::move(enemy), spawnPt);
                        spawned = true;
                    }
                }
            }
        }
    }

    void endTurn() {
        for (const auto& [pos, robot] : field_->getRobots()) {
            robot->processStatusesOnTurnEnd();
            if (robot->isAlive()) {
                robot->restoreEnergy(10);
            }
        }
        const int levelBefore = currentLevel_;
        checkLevelOrGameState();
        if (state_ != GameState::InProgress || currentLevel_ != levelBefore) return;
        field_->cleanupDeadRobots();
        ++turnNumber_;
    }

    void checkLevelOrGameState() {
        if (!field_ || !player_ || !field_->getRobotPosition(player_).has_value() ||
            !player_->isAlive()) {
            state_ = GameState::PlayerLost;
            phase_ = GamePhase::Finished;
            return;
        }

        for (const auto& [pos, robot] : field_->getRobots()) {
            if (!robot->isPlayer() && robot->isAlive()) {
                return;
            }
        }

        if (levelStrategy_.hasNextLevel(currentLevel_)) {
            transitionToNextLevel();
        } else {
            state_ = GameState::PlayerWon;
            phase_ = GamePhase::Finished;
        }
    }

    void transitionToNextLevel() {
        auto playerPtr = field_->extractRobot(player_);
        if (!playerPtr) {
            state_ = GameState::PlayerLost;
            phase_ = GamePhase::Finished;
            return;
        }

        const bool shouldClearStatuses = !hasModifier(
            difficulty_.activeModifiers, GameModifier::KeepStatusesAcrossLevel);
        playerPtr->prepareForNextLevel(shouldClearStatuses);

        ++currentLevel_;
        LevelData next = levelStrategy_.buildLevel(currentLevel_, std::move(playerPtr), difficulty_);
        field_ = std::move(next.field);
        player_ = next.player;
        turnNumber_ = 1;
        message_ = "Level " + std::to_string(currentLevel_) + " started!";
        beginPlayerTurn();
    }

    bool canPlayerAct(int movesLeft) const {
        const auto position = field_->getRobotPosition(player_);
        if (!position || !player_->isAlive()) return false;

        if (const auto* inventory = player_->getInventory()) {
            for (std::size_t i = 0; i < inventory->getItemCount(); ++i) {
                const IItem* item = inventory->getItem(i);
                if (item && item->canUse(*player_)) return true;
            }
        }

        const bool abilityBlockedByModifier =
            hasModifier(difficulty_.activeModifiers, GameModifier::OneAbilityPerTurn) &&
            abilityUsedThisTurn_;
        if (!abilityBlockedByModifier) {
            for (std::size_t i = 0; i < player_->getAbilityCount() && i < 6; ++i) {
                const IAbility* ability = player_->getAbility(i);
                if (ability && player_->getEnergy() >= ability->getEnergyCost()) return true;
            }
        }

        constexpr std::array<Point, 4> directions = {{{0, -1}, {0, 1}, {-1, 0}, {1, 0}}};
        for (const Point& dir : directions) {
            const Point target{position->x + dir.x, position->y + dir.y};
            if (!field_->isWalkable(target)) continue;
            if (field_->getRobotAt(target)) {
                if (player_->getEnergy() >= Robot::InteractionEnergyCost) return true;
            } else if (movesLeft > 0 && player_->canMove() &&
                       field_->getCell(target).getMoveCost() <=
                       player_->getEnergy() / player_->getMoveEnergyCost()) {
                return true;
            }
        }
        return false;
    }

    LevelStrategy levelStrategy_;
    DifficultyConfig difficulty_;
    std::unique_ptr<Field> field_;
    Robot* player_{nullptr};
    GameState state_{GameState::InProgress};
    GamePhase phase_{GamePhase::SelectingStartingAbility};
    int currentLevel_{1};
    int turnNumber_{1};
    int movesLeft_{0};
    int maxMoves_{0};
    int lastRewardedRank_{1};
    bool abilityUsedThisTurn_{false};
    bool showStatusCells_{true};
    bool endPlayerTurnAfterRankUp_{false};
    std::string message_;

    std::vector<std::unique_ptr<IAbility>> pendingAbilityChoices_;
    std::size_t pendingAbilityIndex_{0};
    Point targetingCursor_{0, 0};

    std::size_t activeEnemyIndex_{0};
    int activeEnemyMovesLeft_{0};
    bool activeEnemyStarted_{false};
    bool activeEnemyRetreating_{false};
};
