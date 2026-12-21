#pragma once

#include <SFML/Graphics/Color.hpp>
#include <filesystem>
#include <string>
#include <unordered_map>
#include "RenderState.h"

enum class VisualEntity {
    Player,
    Enemy,
    Wall,
    Floor,
    RoughTerrain,
    Factory,
    FogHidden,
    TargetCursor,
    StatusSlowness,
    StatusOverload,
    StatusBurning,
    StatusShield,
    StatusItemPickup,
    StatusAttackBoost
};

struct EntityGlyph {
    std::string symbol{"?"};
    sf::Color color{220, 230, 240};
};

struct VisualStyleConfig {
    std::unordered_map<RenderMode, std::unordered_map<VisualEntity, EntityGlyph>> styles;

    static VisualStyleConfig createDefault();
    const EntityGlyph& getGlyph(RenderMode mode, VisualEntity entity) const;
};

struct VisualConfigLoadResult {
    VisualStyleConfig config;
    bool usedDefaults{false};
    std::string warningMessage;
};

class VisualConfigLoader {
public:
    static VisualConfigLoadResult loadFromFile(const std::filesystem::path& path);
};
