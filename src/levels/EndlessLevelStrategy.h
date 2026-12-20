#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include "Difficulty.h"
#include "LevelData.h"
#include "RandomLevelGenerator.h"

class Robot;

class EndlessLevelStrategy {
public:
    std::string_view getModeId() const;
    std::string getDisplayName() const;
    std::optional<int> getTotalLevels() const;
    bool hasNextLevel(int currentLevel) const;
    LevelData buildLevel(int levelNumber,
                         std::unique_ptr<Robot> existingPlayer,
                         const DifficultyConfig& difficulty) const;

private:
    RandomLevelGenerator generator_;
};
