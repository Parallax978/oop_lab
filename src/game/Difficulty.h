#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include "IStatus.h"

enum class DifficultyLevel {
    Easy,
    Normal,
    Hard,
    Nightmare
};

enum class GameModifier : std::uint8_t {
    None                    = 0,
    OneAbilityPerTurn       = 1 << 0,
    RandomStatusEachTurn    = 1 << 1,
    KeepStatusesAcrossLevel = 1 << 2,
    NoAbilityUpgrades       = 1 << 3
};

inline constexpr std::uint8_t AllModifiersMask = 0x0F;

inline constexpr GameModifier operator|(GameModifier a, GameModifier b) {
    return static_cast<GameModifier>(
        static_cast<std::uint8_t>(a) | static_cast<std::uint8_t>(b));
}

inline constexpr GameModifier operator&(GameModifier a, GameModifier b) {
    return static_cast<GameModifier>(
        static_cast<std::uint8_t>(a) & static_cast<std::uint8_t>(b));
}

inline constexpr bool hasModifier(GameModifier mask, GameModifier flag) {
    return (static_cast<std::uint8_t>(mask) & static_cast<std::uint8_t>(flag)) != 0;
}

struct DifficultyConfig {
    DifficultyLevel level{DifficultyLevel::Normal};
    double enemyHpScale{1.0};
    double enemyAttackScale{1.0};
    double enemyEnergyScale{1.0};
    int modifierCount{0};
    GameModifier activeModifiers{GameModifier::None};
};

class DifficultySystem {
public:
    static DifficultyConfig createWithRandomModifiers(DifficultyLevel level);
    static DifficultyConfig fromSaved(DifficultyLevel level, std::uint8_t modifiersMask);

    static std::string_view difficultyName(DifficultyLevel level);
    static std::string_view difficultyId(DifficultyLevel level);
    static std::optional<DifficultyLevel> parseDifficultyId(std::string_view id);

    static std::vector<std::string> describeActiveModifiers(GameModifier mask);
    static std::unique_ptr<IStatus> createRandomTurnStatus();
};
