#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "Difficulty.h"
#include "Point.h"
#include "Robot.h"

struct SavedStatusData {
    std::string typeId;
    int param1{0};
    int param2{0};
    std::string itemTypeId;
};

struct SavedAbilityData {
    std::string typeId;
    int upgradeParam{0};
};

struct SavedCellData {
    bool walkable{true};
    int moveCost{1};
    bool discovered{false};
    std::vector<SavedStatusData> statuses;
};

struct SavedRobotData {
    Point position;
    RobotRawState rawState;
    std::vector<SavedAbilityData> abilities;
    std::size_t inventoryCapacity{0};
    std::vector<std::string> inventoryItems;
    std::vector<SavedStatusData> statuses;
};

struct SavedFactoryData {
    Point topLeft;
    int spawnInterval{1};
    int turnsUntilSpawn{1};
};

struct GameSaveData {
    int formatVersion{1};
    std::string modeId;
    int totalLevels{0};
    std::string levelsFilePath;

    DifficultyLevel difficulty{DifficultyLevel::Normal};
    std::uint8_t activeModifiersMask{0};
    bool abilityUsedThisTurn{false};

    int currentLevel{1};
    int turnNumber{1};
    int movesLeft{0};
    int maxMoves{0};
    int lastRewardedRank{1};
    bool showStatusCells{true};

    int width{0};
    int height{0};
    std::vector<SavedCellData> cells;
    std::vector<SavedRobotData> robots;
    std::vector<SavedFactoryData> factories;
};
