#pragma once

#include <concepts>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include "Difficulty.h"
#include "LevelData.h"
#include "Robot.h"

template <typename T>
concept LevelStrategyConcept = requires(
    const T& strategy,
    int levelNumber,
    std::unique_ptr<Robot> existingPlayer,
    const DifficultyConfig& difficulty) {
    { strategy.getModeId() } -> std::convertible_to<std::string_view>;
    { strategy.getDisplayName() } -> std::convertible_to<std::string>;
    { strategy.getTotalLevels() } -> std::same_as<std::optional<int>>;
    { strategy.hasNextLevel(levelNumber) } -> std::same_as<bool>;
    { strategy.buildLevel(levelNumber, std::move(existingPlayer), difficulty) } -> std::same_as<LevelData>;
};
