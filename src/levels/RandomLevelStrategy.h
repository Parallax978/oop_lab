#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include "Difficulty.h"
#include "LevelData.h"
#include "LevelLoadException.h"
#include "LevelStrategyConcept.h"
#include "RandomLevelGenerator.h"

template <int LevelCount>
class RandomLevelStrategy {
    static_assert(LevelCount >= 1, "LevelCount must be at least 1");

public:
    static constexpr int TotalLevels = LevelCount;

    std::string_view getModeId() const {
        return "random";
    }

    std::string getDisplayName() const {
        return "Random Levels (" + std::to_string(LevelCount) + ")";
    }

    std::optional<int> getTotalLevels() const {
        return LevelCount;
    }

    bool hasNextLevel(int currentLevel) const {
        return currentLevel >= 1 && currentLevel < LevelCount;
    }

    LevelData buildLevel(int levelNumber,
                         std::unique_ptr<Robot> existingPlayer,
                         const DifficultyConfig& difficulty) const {
        if (levelNumber < 1 || levelNumber > LevelCount) {
            throw LevelLoadException(
                "Requested random level out of range: " + std::to_string(levelNumber));
        }
        return generator_.generate(levelNumber, std::move(existingPlayer), difficulty);
    }

private:
    RandomLevelGenerator generator_;
};

static_assert(LevelStrategyConcept<RandomLevelStrategy<1>>);
