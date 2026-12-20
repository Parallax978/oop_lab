#pragma once

#include <memory>
#include <optional>
#include <string_view>
#include "Difficulty.h"
#include "Robot.h"

std::unique_ptr<Robot> createEnemyRobot(
    int baseAttack,
    int baseMaxEnergy,
    int initialRank = 1,
    const DifficultyConfig& difficulty = DifficultyConfig{},
    std::optional<std::string_view> forcedAbilityType = std::nullopt);
