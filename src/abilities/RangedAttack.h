#pragma once

#include "IAbility.h"

class RangedAttack : public IAbility {
public:
    static constexpr int EnergyCost = 20;
    static constexpr int Range = 3;
    static constexpr int InitialDamage = 30;
    static constexpr int DamageUpgrade = 10;

    explicit RangedAttack(int damage = InitialDamage);

    std::string_view getTypeId() const override;
    std::string_view getName() const override;
    int getEnergyCost() const override;
    bool requiresTarget() const override;
    int getRange() const override;
    int getUpgradeParam() const override;
    bool use(Robot& user, Field& field, const Point& target) override;
    void upgrade() override;

private:
    int damage_{InitialDamage};
};
