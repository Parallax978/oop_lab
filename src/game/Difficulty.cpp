#include "Difficulty.h"

#include <algorithm>
#include <array>
#include <random>
#include "AttackBoost.h"
#include "Burning.h"
#include "Overload.h"
#include "Shield.h"
#include "Slowness.h"

namespace {
DifficultyConfig baseConfigFor(DifficultyLevel level) {
    switch (level) {
    case DifficultyLevel::Easy:
        return DifficultyConfig{level, 0.85, 0.85, 0.90, 0, GameModifier::None};
    case DifficultyLevel::Normal:
        return DifficultyConfig{level, 1.10, 1.10, 1.05, 1, GameModifier::None};
    case DifficultyLevel::Hard:
        return DifficultyConfig{level, 1.35, 1.35, 1.20, 2, GameModifier::None};
    case DifficultyLevel::Nightmare:
        return DifficultyConfig{level, 1.65, 1.60, 1.35, 3, GameModifier::None};
    }
    return DifficultyConfig{DifficultyLevel::Normal, 1.10, 1.10, 1.05, 1, GameModifier::None};
}

std::mt19937& randomEngine() {
    static std::mt19937 generator(std::random_device{}());
    return generator;
}
}

DifficultyConfig DifficultySystem::createWithRandomModifiers(DifficultyLevel level) {
    DifficultyConfig config = baseConfigFor(level);
    std::array<GameModifier, 4> pool = {
        GameModifier::OneAbilityPerTurn,
        GameModifier::RandomStatusEachTurn,
        GameModifier::KeepStatusesAcrossLevel,
        GameModifier::NoAbilityUpgrades
    };
    std::shuffle(pool.begin(), pool.end(), randomEngine());

    const int count = std::clamp(config.modifierCount, 0, static_cast<int>(pool.size()));
    GameModifier mask = GameModifier::None;
    for (int i = 0; i < count; ++i) {
        mask = mask | pool[static_cast<std::size_t>(i)];
    }
    config.activeModifiers = mask;
    return config;
}

DifficultyConfig DifficultySystem::fromSaved(DifficultyLevel level, std::uint8_t modifiersMask) {
    DifficultyConfig config = baseConfigFor(level);
    config.activeModifiers = static_cast<GameModifier>(modifiersMask & AllModifiersMask);
    return config;
}

std::string_view DifficultySystem::difficultyName(DifficultyLevel level) {
    switch (level) {
    case DifficultyLevel::Easy:      return "Easy";
    case DifficultyLevel::Normal:    return "Normal";
    case DifficultyLevel::Hard:      return "Hard";
    case DifficultyLevel::Nightmare: return "Nightmare";
    }
    return "Normal";
}

std::string_view DifficultySystem::difficultyId(DifficultyLevel level) {
    switch (level) {
    case DifficultyLevel::Easy:      return "easy";
    case DifficultyLevel::Normal:    return "normal";
    case DifficultyLevel::Hard:      return "hard";
    case DifficultyLevel::Nightmare: return "nightmare";
    }
    return "normal";
}

std::optional<DifficultyLevel> DifficultySystem::parseDifficultyId(std::string_view id) {
    if (id == "easy")      return DifficultyLevel::Easy;
    if (id == "normal")    return DifficultyLevel::Normal;
    if (id == "hard")      return DifficultyLevel::Hard;
    if (id == "nightmare") return DifficultyLevel::Nightmare;
    return std::nullopt;
}

std::vector<std::string> DifficultySystem::describeActiveModifiers(GameModifier mask) {
    std::vector<std::string> result;
    if (hasModifier(mask, GameModifier::OneAbilityPerTurn)) {
        result.emplace_back("1 ability per turn");
    }
    if (hasModifier(mask, GameModifier::RandomStatusEachTurn)) {
        result.emplace_back("Random status each turn");
    }
    if (hasModifier(mask, GameModifier::KeepStatusesAcrossLevel)) {
        result.emplace_back("Statuses persist across levels");
    }
    if (hasModifier(mask, GameModifier::NoAbilityUpgrades)) {
        result.emplace_back("No ability upgrades on rank up");
    }
    return result;
}

std::unique_ptr<IStatus> DifficultySystem::createRandomTurnStatus() {
    std::uniform_int_distribution<int> choice(0, 4);
    switch (choice(randomEngine())) {
    case 0: return std::make_unique<Slowness>(1);
    case 1: return std::make_unique<Overload>(1);
    case 2: return std::make_unique<Burning>(2, 10);
    case 3: return std::make_unique<Shield>(20);
    case 4: return std::make_unique<AttackBoost>(10, 2);
    }
    return std::make_unique<Slowness>(1);
}
