#include "RandomLevelGenerator.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <queue>
#include <random>
#include <utility>
#include "AttackBooster.h"
#include "Burning.h"
#include "EnemyCreation.h"
#include "EnergyBattery.h"
#include "Field.h"
#include "HealthPack.h"
#include "ItemPickupStatus.h"
#include "Overload.h"
#include "Robot.h"
#include "RobotFactory.h"
#include "Shield.h"
#include "Slowness.h"

namespace {
std::mt19937& rng() {
    static std::mt19937 generator(std::random_device{}());
    return generator;
}

std::unique_ptr<IItem> createRandomItem() {
    std::uniform_int_distribution<int> choice(0, 2);
    switch (choice(rng())) {
    case 0: return std::make_unique<HealthPack>();
    case 1: return std::make_unique<EnergyBattery>();
    case 2: return std::make_unique<AttackBooster>();
    }
    return std::make_unique<HealthPack>();
}

std::unique_ptr<IStatus> createRandomCellStatus(int levelNumber) {
    std::uniform_int_distribution<int> choice(0, 3);
    const int debuffTurns = 1 + std::min(2, levelNumber / 3);
    switch (choice(rng())) {
    case 0: return std::make_unique<Slowness>(debuffTurns);
    case 1: return std::make_unique<Overload>(debuffTurns);
    case 2: return std::make_unique<Burning>(2 + std::min(3, levelNumber / 2), 8 + levelNumber * 2);
    case 3: return std::make_unique<Shield>(25 + (levelNumber - 1) * 5);
    }
    return std::make_unique<Slowness>(debuffTurns);
}
}

std::vector<Point> RandomLevelGenerator::computeReachableCells(const Field& field, Point start) {
    std::vector<Point> reachable;
    if (!field.isWalkable(start)) return reachable;

    const int width = field.getWidth();
    const int height = field.getHeight();
    std::vector<std::vector<bool>> visited(
        static_cast<std::size_t>(height),
        std::vector<bool>(static_cast<std::size_t>(width), false));

    std::queue<Point> queue;
    queue.push(start);
    visited[static_cast<std::size_t>(start.y)][static_cast<std::size_t>(start.x)] = true;

    constexpr std::array<Point, 4> directions = {{{0, -1}, {0, 1}, {-1, 0}, {1, 0}}};
    while (!queue.empty()) {
        const Point current = queue.front();
        queue.pop();
        reachable.push_back(current);

        for (const Point& dir : directions) {
            const Point next{current.x + dir.x, current.y + dir.y};
            if (!field.isWalkable(next)) continue;
            const auto uy = static_cast<std::size_t>(next.y);
            const auto ux = static_cast<std::size_t>(next.x);
            if (visited[uy][ux]) continue;
            visited[uy][ux] = true;
            queue.push(next);
        }
    }
    return reachable;
}

LevelData RandomLevelGenerator::generate(int levelNumber,
                                         std::unique_ptr<Robot> existingPlayer,
                                         const DifficultyConfig& difficulty) const {
    const int level = std::max(1, levelNumber);
    const int size = std::clamp(12 + (level - 1), Field::MIN_SIZE, 24);
    auto field = std::make_unique<Field>(size, size);

    const Point playerSpawn{1, 1};
    const std::size_t totalCells = static_cast<std::size_t>(size) * static_cast<std::size_t>(size);

    // 1. Place random walls (~12% of cells), keeping player spawn & adjacent cells open
    std::vector<Point> wallCandidates;
    wallCandidates.reserve(totalCells);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            const Point pt{x, y};
            if (playerSpawn.distance(pt) <= 1) continue;
            wallCandidates.push_back(pt);
        }
    }
    std::shuffle(wallCandidates.begin(), wallCandidates.end(), rng());

    const std::size_t wallTarget = totalCells * 12 / 100;
    std::vector<Point> placedWalls;
    placedWalls.reserve(wallTarget);
    for (std::size_t i = 0; i < std::min(wallTarget, wallCandidates.size()); ++i) {
        field->getCell(wallCandidates[i]).setWalkable(false);
        placedWalls.push_back(wallCandidates[i]);
    }

    // 2. Ensure at least 60% of the field is reachable from playerSpawn via BFS
    const std::size_t minReachable = totalCells * 60 / 100;
    std::vector<Point> reachable = computeReachableCells(*field, playerSpawn);
    while (reachable.size() < minReachable && !placedWalls.empty()) {
        field->getCell(placedWalls.back()).setWalkable(true);
        placedWalls.pop_back();
        reachable = computeReachableCells(*field, playerSpawn);
    }

    // 3. Place factories (2x2) away from playerSpawn and recompute reachable cells
    const int factoryTarget = std::min(4, 1 + (level - 1) / 2);
    const int spawnInterval = std::max(4, 10 - (level - 1));
    std::vector<Point> factoryCandidates;
    for (int y = 0; y < size - 1; ++y) {
        for (int x = 0; x < size - 1; ++x) {
            const Point tl{x, y};
            if (playerSpawn.distance(tl) < 4) continue;
            factoryCandidates.push_back(tl);
        }
    }
    std::shuffle(factoryCandidates.begin(), factoryCandidates.end(), rng());

    int placedFactories = 0;
    for (const Point& tl : factoryCandidates) {
        if (placedFactories >= factoryTarget) break;
        if (field->addFactory(std::make_unique<RobotFactory>(tl, spawnInterval))) {
            ++placedFactories;
        }
    }
    reachable = computeReachableCells(*field, playerSpawn);

    // 4. Place rough terrain (moveCost = 2) on ~10% of reachable cells
    std::vector<Point> roughCandidates;
    roughCandidates.reserve(reachable.size());
    for (const Point& pt : reachable) {
        if (pt != playerSpawn) roughCandidates.push_back(pt);
    }
    std::shuffle(roughCandidates.begin(), roughCandidates.end(), rng());
    const std::size_t roughTarget = reachable.size() * 10 / 100;
    for (std::size_t i = 0; i < std::min(roughTarget, roughCandidates.size()); ++i) {
        field->getCell(roughCandidates[i]).setMoveCost(2);
    }

    // 5. Place player robot
    if (!existingPlayer) {
        existingPlayer = std::make_unique<Robot>(true, 100, 25, 60, 3, 4);
    }
    Robot* playerPtr = existingPlayer.get();
    field->placeRobotRaw(std::move(existingPlayer), playerSpawn);

    // 6. Place enemies with increasing count and higher starting ranks per level
    const int enemyTarget = std::min(10, 1 + level);
    const int minRank = level;
    const int maxRank = level + (level >= 3 ? 1 : 0);
    std::uniform_int_distribution<int> rankDist(minRank, maxRank);
    const int baseAttack = 10 + (level - 1) * 3;
    const int baseMaxEnergy = 25 + (level - 1) * 5;

    std::vector<Point> enemyCandidates;
    for (const Point& pt : reachable) {
        if (playerSpawn.distance(pt) >= 4) enemyCandidates.push_back(pt);
    }
    if (enemyCandidates.size() < static_cast<std::size_t>(enemyTarget)) {
        enemyCandidates.clear();
        for (const Point& pt : reachable) {
            if (playerSpawn.distance(pt) >= 2) enemyCandidates.push_back(pt);
        }
    }
    std::shuffle(enemyCandidates.begin(), enemyCandidates.end(), rng());

    int placedEnemies = 0;
    for (const Point& pt : enemyCandidates) {
        if (placedEnemies >= enemyTarget) break;
        auto enemy = createEnemyRobot(baseAttack, baseMaxEnergy, rankDist(rng()), difficulty);
        if (field->placeRobotRaw(std::move(enemy), pt)) {
            ++placedEnemies;
        }
    }

    // 7. Collect free reachable cells for item pickups and status cells
    std::vector<Point> freeCells;
    for (const Point& pt : reachable) {
        if (pt == playerSpawn || field->getRobotAt(pt) != nullptr) continue;
        freeCells.push_back(pt);
    }
    std::shuffle(freeCells.begin(), freeCells.end(), rng());

    std::size_t cursor = 0;
    const std::size_t itemTarget = 3 + static_cast<std::size_t>((level - 1) / 2);
    for (std::size_t i = 0; i < itemTarget && cursor < freeCells.size(); ++i, ++cursor) {
        field->getCell(freeCells[cursor]).addStatus(
            std::make_unique<ItemPickupStatus>(createRandomItem()));
    }

    // 8. Place status cells (more cells with statuses on higher levels)
    const std::size_t statusTarget = 10 + static_cast<std::size_t>((level - 1) * 5);
    for (std::size_t i = 0; i < statusTarget && cursor < freeCells.size(); ++i, ++cursor) {
        field->getCell(freeCells[cursor]).addStatus(createRandomCellStatus(level));
    }

    field->updateFogOfWar(playerSpawn, playerPtr->getViewRadius());
    return LevelData{std::move(field), playerPtr, playerSpawn};
}
