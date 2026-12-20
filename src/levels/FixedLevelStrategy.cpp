#include "FixedLevelStrategy.h"

#include <fstream>
#include <sstream>
#include <utility>
#include "AttackBoost.h"
#include "AttackBooster.h"
#include "Burning.h"
#include "EnemyCreation.h"
#include "EnergyBattery.h"
#include "Field.h"
#include "HealthPack.h"
#include "ItemPickupStatus.h"
#include "LevelLoadException.h"
#include "LevelStrategyConcept.h"
#include "Overload.h"
#include "Robot.h"
#include "RobotFactory.h"
#include "Shield.h"
#include "Slowness.h"

static_assert(LevelStrategyConcept<FixedLevelStrategy>);

namespace {
std::string trim(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return std::string(text.substr(first, last - first + 1));
}

bool hasExtraTokens(std::istringstream& stream) {
    std::string extra;
    return static_cast<bool>(stream >> extra);
}

bool isValidAbilityId(std::string_view id) {
    return id == "healing" || id == "teleportation" ||
           id == "area_attack" || id == "ranged_attack";
}

bool isValidItemId(std::string_view id) {
    return id == "health_pack" || id == "energy_battery" || id == "attack_booster";
}

std::unique_ptr<IItem> makeItemById(std::string_view id) {
    if (id == "health_pack")    return std::make_unique<HealthPack>();
    if (id == "energy_battery") return std::make_unique<EnergyBattery>();
    if (id == "attack_booster") return std::make_unique<AttackBooster>();
    return nullptr;
}

std::unique_ptr<IStatus> makeStatus(std::string_view typeId, int param1, int param2,
                                    std::string_view itemTypeId) {
    if (typeId == "slowness")     return std::make_unique<Slowness>(param1);
    if (typeId == "overload")     return std::make_unique<Overload>(param1);
    if (typeId == "burning")      return std::make_unique<Burning>(param1, param2);
    if (typeId == "shield")       return std::make_unique<Shield>(param1);
    if (typeId == "attack_boost") return std::make_unique<AttackBoost>(param1, param2);
    if (typeId == "item_pickup") {
        auto item = makeItemById(itemTypeId);
        if (!item) return nullptr;
        return std::make_unique<ItemPickupStatus>(std::move(item));
    }
    return nullptr;
}

bool inside(Point pt, int width, int height) {
    return pt.x >= 0 && pt.x < width && pt.y >= 0 && pt.y < height;
}
}

FixedLevelStrategy::FixedLevelStrategy(std::filesystem::path filePath)
    : filePath_(std::move(filePath)) {
    loadFromFile(filePath_);
}

std::string_view FixedLevelStrategy::getModeId() const {
    return "fixed";
}

std::string FixedLevelStrategy::getDisplayName() const {
    return "Fixed Levels";
}

std::optional<int> FixedLevelStrategy::getTotalLevels() const {
    return static_cast<int>(levels_.size());
}

bool FixedLevelStrategy::hasNextLevel(int currentLevel) const {
    return currentLevel >= 1 && currentLevel < static_cast<int>(levels_.size());
}

const std::filesystem::path& FixedLevelStrategy::getFilePath() const {
    return filePath_;
}

void FixedLevelStrategy::loadFromFile(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input.is_open()) {
        throw LevelLoadException("Cannot open levels file: " + path.string());
    }

    int expectedCount = 0;
    bool gotHeader = false;
    bool inLevel = false;
    int currentLevelIndex = 0;
    bool gotSize = false;
    bool gotSpawn = false;
    LevelBlueprint current;

    std::string rawLine;
    int lineNumber = 0;
    while (std::getline(input, rawLine)) {
        ++lineNumber;
        const std::string line = trim(rawLine);
        if (line.empty() || line[0] == '#') continue;

        std::istringstream stream(line);
        std::string keyword;
        stream >> keyword;

        if (!gotHeader) {
            if (keyword != "LEVEL_COUNT" || !(stream >> expectedCount) ||
                expectedCount < 1 || hasExtraTokens(stream)) {
                throw LevelLoadException(
                    "Line " + std::to_string(lineNumber) + ": expected 'LEVEL_COUNT <N>' (N >= 1)");
            }
            gotHeader = true;
            continue;
        }

        if (!inLevel) {
            int parsedIndex = 0;
            if (keyword != "LEVEL" || !(stream >> parsedIndex) || hasExtraTokens(stream)) {
                throw LevelLoadException(
                    "Line " + std::to_string(lineNumber) + ": expected 'LEVEL <index>'");
            }
            const int expectedIndex = static_cast<int>(levels_.size()) + 1;
            if (parsedIndex != expectedIndex) {
                throw LevelLoadException(
                    "Line " + std::to_string(lineNumber) + ": expected LEVEL " +
                    std::to_string(expectedIndex) + ", got " + std::to_string(parsedIndex));
            }
            inLevel = true;
            currentLevelIndex = parsedIndex;
            gotSize = false;
            gotSpawn = false;
            current = LevelBlueprint{};
            continue;
        }

        if (keyword == "END_LEVEL") {
            if (hasExtraTokens(stream)) {
                throw LevelLoadException(
                    "Line " + std::to_string(lineNumber) + ": unexpected tokens after END_LEVEL");
            }
            if (!gotSize) {
                throw LevelLoadException(
                    "Level " + std::to_string(currentLevelIndex) + ": missing SIZE directive");
            }
            if (!gotSpawn) {
                throw LevelLoadException(
                    "Level " + std::to_string(currentLevelIndex) + ": missing PLAYER_SPAWN directive");
            }
            validateBlueprint(current, currentLevelIndex);
            levels_.push_back(std::move(current));
            inLevel = false;
            continue;
        }

        if (keyword == "SIZE") {
            if (gotSize || !(stream >> current.width >> current.height) || hasExtraTokens(stream)) {
                throw LevelLoadException(
                    "Line " + std::to_string(lineNumber) + ": invalid SIZE directive");
            }
            if (current.width < Field::MIN_SIZE || current.width > Field::MAX_SIZE ||
                current.height < Field::MIN_SIZE || current.height > Field::MAX_SIZE) {
                throw LevelLoadException(
                    "Line " + std::to_string(lineNumber) + ": field size out of allowed bounds");
            }
            gotSize = true;
        } else if (keyword == "PLAYER_SPAWN") {
            if (gotSpawn || !(stream >> current.playerSpawn.x >> current.playerSpawn.y) ||
                hasExtraTokens(stream)) {
                throw LevelLoadException(
                    "Line " + std::to_string(lineNumber) + ": invalid PLAYER_SPAWN directive");
            }
            gotSpawn = true;
        } else if (keyword == "WALL") {
            Point pt;
            if (!(stream >> pt.x >> pt.y) || hasExtraTokens(stream)) {
                throw LevelLoadException(
                    "Line " + std::to_string(lineNumber) + ": invalid WALL directive");
            }
            current.walls.push_back(pt);
        } else if (keyword == "ROUGH") {
            RoughCellDef def;
            if (!(stream >> def.position.x >> def.position.y >> def.moveCost) ||
                def.moveCost < 1 || hasExtraTokens(stream)) {
                throw LevelLoadException(
                    "Line " + std::to_string(lineNumber) + ": invalid ROUGH directive");
            }
            current.roughCells.push_back(def);
        } else if (keyword == "FACTORY") {
            FactoryDef def;
            if (!(stream >> def.topLeft.x >> def.topLeft.y >> def.spawnInterval) ||
                def.spawnInterval < 1 || hasExtraTokens(stream)) {
                throw LevelLoadException(
                    "Line " + std::to_string(lineNumber) + ": invalid FACTORY directive");
            }
            current.factories.push_back(def);
        } else if (keyword == "ENEMY") {
            EnemyDef def;
            if (!(stream >> def.position.x >> def.position.y >> def.baseAttack >>
                  def.baseMaxEnergy >> def.rank >> def.abilityType) ||
                def.baseAttack < 1 || def.baseMaxEnergy < 1 || def.rank < 1 ||
                !isValidAbilityId(def.abilityType) || hasExtraTokens(stream)) {
                throw LevelLoadException(
                    "Line " + std::to_string(lineNumber) + ": invalid ENEMY directive");
            }
            current.enemies.push_back(std::move(def));
        } else if (keyword == "STATUS") {
            StatusDef def;
            if (!(stream >> def.position.x >> def.position.y >> def.typeId)) {
                throw LevelLoadException(
                    "Line " + std::to_string(lineNumber) + ": invalid STATUS directive");
            }
            if (def.typeId == "slowness" || def.typeId == "overload" || def.typeId == "shield") {
                if (!(stream >> def.param1) || def.param1 < 1 || hasExtraTokens(stream)) {
                    throw LevelLoadException(
                        "Line " + std::to_string(lineNumber) + ": invalid parameters for STATUS " + def.typeId);
                }
            } else if (def.typeId == "burning" || def.typeId == "attack_boost") {
                if (!(stream >> def.param1 >> def.param2) ||
                    def.param1 < 1 || def.param2 < 1 || hasExtraTokens(stream)) {
                    throw LevelLoadException(
                        "Line " + std::to_string(lineNumber) + ": invalid parameters for STATUS " + def.typeId);
                }
            } else if (def.typeId == "item_pickup") {
                if (!(stream >> def.itemTypeId) || !isValidItemId(def.itemTypeId) || hasExtraTokens(stream)) {
                    throw LevelLoadException(
                        "Line " + std::to_string(lineNumber) + ": invalid item for STATUS item_pickup");
                }
            } else {
                throw LevelLoadException(
                    "Line " + std::to_string(lineNumber) + ": unknown STATUS type '" + def.typeId + "'");
            }
            current.statuses.push_back(std::move(def));
        } else {
            throw LevelLoadException(
                "Line " + std::to_string(lineNumber) + ": unknown directive '" + keyword + "'");
        }
    }

    if (!gotHeader) {
        throw LevelLoadException("Levels file is empty or missing LEVEL_COUNT: " + path.string());
    }
    if (inLevel) {
        throw LevelLoadException(
            "Level " + std::to_string(currentLevelIndex) + ": missing END_LEVEL");
    }
    if (static_cast<int>(levels_.size()) != expectedCount) {
        throw LevelLoadException(
            "Expected " + std::to_string(expectedCount) + " levels, found " +
            std::to_string(levels_.size()));
    }
}

void FixedLevelStrategy::validateBlueprint(const LevelBlueprint& bp, int levelNumber) {
    const std::string prefix = "Level " + std::to_string(levelNumber) + ": ";

    if (!inside(bp.playerSpawn, bp.width, bp.height)) {
        throw LevelLoadException(prefix + "PLAYER_SPAWN is out of bounds");
    }
    if (bp.enemies.empty()) {
        throw LevelLoadException(prefix + "level must contain at least one enemy");
    }

    Field probe(bp.width, bp.height);
    for (const Point& wall : bp.walls) {
        if (!inside(wall, bp.width, bp.height)) {
            throw LevelLoadException(prefix + "WALL coordinate out of bounds");
        }
        probe.getCell(wall).setWalkable(false);
    }
    for (const RoughCellDef& rough : bp.roughCells) {
        if (!inside(rough.position, bp.width, bp.height)) {
            throw LevelLoadException(prefix + "ROUGH coordinate out of bounds");
        }
        probe.getCell(rough.position).setMoveCost(rough.moveCost);
    }
    for (const FactoryDef& factory : bp.factories) {
        if (!probe.addFactory(std::make_unique<RobotFactory>(factory.topLeft, factory.spawnInterval))) {
            throw LevelLoadException(prefix + "invalid or overlapping FACTORY placement");
        }
    }
    if (!probe.isWalkable(bp.playerSpawn)) {
        throw LevelLoadException(prefix + "PLAYER_SPAWN is not walkable");
    }

    std::vector<Point> occupied;
    occupied.push_back(bp.playerSpawn);
    for (const EnemyDef& enemy : bp.enemies) {
        if (!probe.isWalkable(enemy.position)) {
            throw LevelLoadException(prefix + "ENEMY placed on non-walkable or out-of-bounds cell");
        }
        for (const Point& used : occupied) {
            if (used == enemy.position) {
                throw LevelLoadException(prefix + "ENEMY overlaps another robot or PLAYER_SPAWN");
            }
        }
        occupied.push_back(enemy.position);
    }

    for (const StatusDef& status : bp.statuses) {
        if (!probe.isWalkable(status.position)) {
            throw LevelLoadException(prefix + "STATUS placed on non-walkable or out-of-bounds cell");
        }
        if (status.position == bp.playerSpawn) {
            throw LevelLoadException(prefix + "STATUS cannot be placed on PLAYER_SPAWN");
        }
    }
}

LevelData FixedLevelStrategy::buildLevel(int levelNumber,
                                         std::unique_ptr<Robot> existingPlayer,
                                         const DifficultyConfig& difficulty) const {
    if (levelNumber < 1 || levelNumber > static_cast<int>(levels_.size())) {
        throw LevelLoadException("Requested fixed level out of range: " + std::to_string(levelNumber));
    }

    const LevelBlueprint& bp = levels_[static_cast<std::size_t>(levelNumber - 1)];
    auto field = std::make_unique<Field>(bp.width, bp.height);

    for (const Point& wall : bp.walls) {
        field->getCell(wall).setWalkable(false);
    }
    for (const RoughCellDef& rough : bp.roughCells) {
        field->getCell(rough.position).setMoveCost(rough.moveCost);
    }
    for (const FactoryDef& factory : bp.factories) {
        field->addFactory(std::make_unique<RobotFactory>(factory.topLeft, factory.spawnInterval));
    }
    for (const StatusDef& status : bp.statuses) {
        auto statusObj = makeStatus(status.typeId, status.param1, status.param2, status.itemTypeId);
        if (statusObj) {
            field->getCell(status.position).addStatus(std::move(statusObj));
        }
    }

    if (!existingPlayer) {
        existingPlayer = std::make_unique<Robot>(true, 100, 25, 60, 3, 4);
    }
    Robot* playerPtr = existingPlayer.get();
    field->placeRobotRaw(std::move(existingPlayer), bp.playerSpawn);

    for (const EnemyDef& enemy : bp.enemies) {
        auto enemyRobot = createEnemyRobot(
            enemy.baseAttack, enemy.baseMaxEnergy, enemy.rank, difficulty, enemy.abilityType);
        field->placeRobotRaw(std::move(enemyRobot), enemy.position);
    }

    field->updateFogOfWar(bp.playerSpawn, playerPtr->getViewRadius());
    return LevelData{std::move(field), playerPtr, bp.playerSpawn};
}
