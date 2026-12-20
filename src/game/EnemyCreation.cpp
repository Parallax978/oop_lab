#include "EnemyCreation.h"

#include <algorithm>
#include <cmath>
#include <random>
#include "AreaAttack.h"
#include "Healing.h"
#include "RangedAttack.h"
#include "Teleportation.h"

namespace {
std::unique_ptr<IAbility> createAbilityByType(std::string_view typeId) {
    if (typeId == "healing")       return std::make_unique<Healing>();
    if (typeId == "teleportation") return std::make_unique<Teleportation>();
    if (typeId == "area_attack")   return std::make_unique<AreaAttack>();
    if (typeId == "ranged_attack") return std::make_unique<RangedAttack>();
    return nullptr;
}
}

std::unique_ptr<Robot> createEnemyRobot(
    int baseAttack,
    int baseMaxEnergy,
    int initialRank,
    const DifficultyConfig& difficulty,
    std::optional<std::string_view> forcedAbilityType) {
    static std::mt19937 generator(std::random_device{}());
    std::uniform_int_distribution<int> abilityChoice(0, 1);

    const int hp = std::max(1, static_cast<int>(std::round(70.0 * difficulty.enemyHpScale)));
    const int attack = std::max(1, static_cast<int>(std::round(baseAttack * difficulty.enemyAttackScale)));
    const int maxEnergy = std::max(10, static_cast<int>(std::round(baseMaxEnergy * difficulty.enemyEnergyScale)));

    auto enemy = std::make_unique<Robot>(false, hp, attack, maxEnergy, 2, 3);

    std::unique_ptr<IAbility> ability;
    if (forcedAbilityType.has_value()) {
        ability = createAbilityByType(*forcedAbilityType);
    }
    if (!ability) {
        ability = (abilityChoice(generator) == 0)
            ? std::unique_ptr<IAbility>(std::make_unique<Healing>())
            : std::unique_ptr<IAbility>(std::make_unique<Teleportation>());
    }
    enemy->addAbility(std::move(ability));

    if (initialRank > 1) {
        enemy->promoteToRank(initialRank);
    }
    return enemy;
}
