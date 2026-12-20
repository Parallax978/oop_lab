#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "Difficulty.h"
#include "LevelData.h"
#include "Point.h"

class Robot;

class FixedLevelStrategy {
public:
    explicit FixedLevelStrategy(std::filesystem::path filePath = "data/levels.txt");

    std::string_view getModeId() const;
    std::string getDisplayName() const;
    std::optional<int> getTotalLevels() const;
    bool hasNextLevel(int currentLevel) const;
    LevelData buildLevel(int levelNumber,
                         std::unique_ptr<Robot> existingPlayer,
                         const DifficultyConfig& difficulty) const;

    const std::filesystem::path& getFilePath() const;

private:
    struct RoughCellDef {
        Point position;
        int moveCost{1};
    };

    struct FactoryDef {
        Point topLeft;
        int spawnInterval{10};
    };

    struct EnemyDef {
        Point position;
        int baseAttack{10};
        int baseMaxEnergy{20};
        int rank{1};
        std::string abilityType;
    };

    struct StatusDef {
        Point position;
        std::string typeId;
        int param1{0};
        int param2{0};
        std::string itemTypeId;
    };

    struct LevelBlueprint {
        int width{0};
        int height{0};
        Point playerSpawn{0, 0};
        std::vector<Point> walls;
        std::vector<RoughCellDef> roughCells;
        std::vector<FactoryDef> factories;
        std::vector<EnemyDef> enemies;
        std::vector<StatusDef> statuses;
    };

    void loadFromFile(const std::filesystem::path& path);
    static void validateBlueprint(const LevelBlueprint& bp, int levelNumber);

    std::filesystem::path filePath_;
    std::vector<LevelBlueprint> levels_;
};
