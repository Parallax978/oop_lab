#include "VisualConfig.h"

#include <array>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <optional>
#include <sstream>
#include <string_view>

namespace {
std::string trim(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return std::string(text.substr(first, last - first + 1));
}

std::string toLower(std::string_view text) {
    std::string out;
    out.reserve(text.size());
    for (unsigned char ch : text) {
        out.push_back(static_cast<char>(std::tolower(ch)));
    }
    return out;
}

std::optional<RenderMode> parseMode(std::string_view name) {
    const std::string lower = toLower(name);
    if (lower == "normal")    return RenderMode::Normal;
    if (lower == "status")    return RenderMode::StatusOverlay;
    if (lower == "targeting") return RenderMode::Targeting;
    return std::nullopt;
}

std::optional<VisualEntity> parseEntity(std::string_view name) {
    const std::string lower = toLower(name);
    if (lower == "player")              return VisualEntity::Player;
    if (lower == "enemy")               return VisualEntity::Enemy;
    if (lower == "wall")                return VisualEntity::Wall;
    if (lower == "floor")               return VisualEntity::Floor;
    if (lower == "rough_terrain")       return VisualEntity::RoughTerrain;
    if (lower == "factory")             return VisualEntity::Factory;
    if (lower == "fog_hidden")          return VisualEntity::FogHidden;
    if (lower == "target_cursor")       return VisualEntity::TargetCursor;
    if (lower == "status_slowness")     return VisualEntity::StatusSlowness;
    if (lower == "status_overload")     return VisualEntity::StatusOverload;
    if (lower == "status_burning")      return VisualEntity::StatusBurning;
    if (lower == "status_shield")       return VisualEntity::StatusShield;
    if (lower == "status_item_pickup")  return VisualEntity::StatusItemPickup;
    if (lower == "status_attack_boost") return VisualEntity::StatusAttackBoost;
    return std::nullopt;
}

std::size_t utf8CodepointCount(std::string_view s) {
    std::size_t count = 0;
    for (unsigned char ch : s) {
        if ((ch & 0xC0) != 0x80) ++count;
    }
    return count;
}

VisualConfigLoadResult makeFallback(const std::string& reason) {
    return VisualConfigLoadResult{
        VisualStyleConfig::createDefault(),
        true,
        reason + " Default visual theme applied."
    };
}
}

VisualStyleConfig VisualStyleConfig::createDefault() {
    VisualStyleConfig cfg;

    auto& normal = cfg.styles[RenderMode::Normal];
    normal[VisualEntity::Player]        = {"@", sf::Color(65, 205, 180)};
    normal[VisualEntity::Enemy]         = {"E", sf::Color(230, 95, 105)};
    normal[VisualEntity::Wall]          = {"#", sf::Color(150, 164, 177)};
    normal[VisualEntity::Floor]         = {".", sf::Color(75, 95, 112)};
    normal[VisualEntity::RoughTerrain]  = {"~", sf::Color(180, 140, 85)};
    normal[VisualEntity::Factory]       = {"F", sf::Color(245, 183, 85)};
    normal[VisualEntity::FogHidden]     = {"?", sf::Color(40, 50, 65)};
    normal[VisualEntity::TargetCursor]  = {"X", sf::Color(250, 200, 80)};
    normal[VisualEntity::StatusSlowness]    = {"S", sf::Color(240, 200, 75)};
    normal[VisualEntity::StatusOverload]    = {"O", sf::Color(175, 115, 235)};
    normal[VisualEntity::StatusBurning]     = {"B", sf::Color(250, 130, 65)};
    normal[VisualEntity::StatusShield]      = {"D", sf::Color(85, 165, 245)};
    normal[VisualEntity::StatusItemPickup]  = {"I", sf::Color(100, 225, 110)};
    normal[VisualEntity::StatusAttackBoost] = {"A", sf::Color(235, 130, 195)};

    auto& status = cfg.styles[RenderMode::StatusOverlay];
    status = normal;
    status[VisualEntity::Wall]         = {"#", sf::Color(120, 135, 150)};
    status[VisualEntity::Floor]        = {".", sf::Color(55, 70, 85)};
    status[VisualEntity::RoughTerrain] = {"~", sf::Color(155, 120, 75)};
    status[VisualEntity::Factory]      = {"F", sf::Color(210, 155, 75)};

    auto& targeting = cfg.styles[RenderMode::Targeting];
    targeting[VisualEntity::Player]       = {"@", sf::Color(100, 235, 210)};
    targeting[VisualEntity::Enemy]        = {"!", sf::Color(255, 85, 95)};
    targeting[VisualEntity::TargetCursor] = {"+", sf::Color(255, 220, 70)};

    return cfg;
}

const EntityGlyph& VisualStyleConfig::getGlyph(RenderMode mode, VisualEntity entity) const {
    static const EntityGlyph fallback{"?", sf::Color(220, 230, 240)};

    if (const auto modeIt = styles.find(mode); modeIt != styles.end()) {
        if (const auto entIt = modeIt->second.find(entity); entIt != modeIt->second.end()) {
            return entIt->second;
        }
    }
    if (mode != RenderMode::Normal) {
        if (const auto normalIt = styles.find(RenderMode::Normal); normalIt != styles.end()) {
            if (const auto entIt = normalIt->second.find(entity); entIt != normalIt->second.end()) {
                return entIt->second;
            }
        }
    }
    return fallback;
}

VisualConfigLoadResult VisualConfigLoader::loadFromFile(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input.is_open()) {
        return makeFallback("Cannot open visual config '" + path.string() + "'.");
    }

    VisualStyleConfig parsed;
    std::optional<RenderMode> currentMode;
    std::string rawLine;
    int lineNumber = 0;

    while (std::getline(input, rawLine)) {
        ++lineNumber;
        const std::string line = trim(rawLine);
        if (line.empty() || line[0] == '#') continue;

        if (line.front() == '[' && line.back() == ']') {
            const std::string section = trim(std::string_view(line).substr(1, line.size() - 2));
            const auto mode = parseMode(section);
            if (!mode.has_value()) {
                return makeFallback(
                    "Unknown visual mode '[" + section + "]' on line " + std::to_string(lineNumber) + ".");
            }
            currentMode = *mode;
            continue;
        }

        if (!currentMode.has_value()) {
            return makeFallback(
                "Visual config entry outside any [mode] section on line " + std::to_string(lineNumber) + ".");
        }

        const auto eqPos = line.find('=');
        if (eqPos == std::string::npos) {
            return makeFallback(
                "Invalid visual config syntax on line " + std::to_string(lineNumber) + ".");
        }

        const std::string entityToken = trim(std::string_view(line).substr(0, eqPos));
        const std::string valueToken = trim(std::string_view(line).substr(eqPos + 1));
        const auto entity = parseEntity(entityToken);
        if (!entity.has_value()) {
            return makeFallback(
                "Unknown visual entity '" + entityToken + "' on line " + std::to_string(lineNumber) + ".");
        }

        std::istringstream valueStream(valueToken);
        std::string symbol;
        int r = -1;
        int g = -1;
        int b = -1;
        std::string extra;
        if (!(valueStream >> symbol >> r >> g >> b) || (valueStream >> extra)) {
            return makeFallback(
                "Invalid glyph/RGB format on line " + std::to_string(lineNumber) + ".");
        }
        if (utf8CodepointCount(symbol) != 1) {
            return makeFallback(
                "Symbol must be a single character on line " + std::to_string(lineNumber) + ".");
        }
        if (r < 0 || r > 255 || g < 0 || g > 255 || b < 0 || b > 255) {
            return makeFallback(
                "RGB values must be in 0..255 on line " + std::to_string(lineNumber) + ".");
        }

        auto& modeMap = parsed.styles[*currentMode];
        if (modeMap.find(*entity) != modeMap.end()) {
            return makeFallback(
                "Duplicate visual entity '" + entityToken + "' on line " + std::to_string(lineNumber) + ".");
        }

        modeMap.emplace(*entity, EntityGlyph{
            std::move(symbol),
            sf::Color(static_cast<std::uint8_t>(r),
                      static_cast<std::uint8_t>(g),
                      static_cast<std::uint8_t>(b))
        });
    }

    constexpr std::array<VisualEntity, 8> requiredNormal = {
        VisualEntity::Player, VisualEntity::Enemy, VisualEntity::Wall, VisualEntity::Floor,
        VisualEntity::RoughTerrain, VisualEntity::Factory, VisualEntity::FogHidden,
        VisualEntity::TargetCursor
    };
    const auto normalIt = parsed.styles.find(RenderMode::Normal);
    if (normalIt == parsed.styles.end()) {
        return makeFallback("Visual config is missing required [normal] section.");
    }
    for (const VisualEntity entity : requiredNormal) {
        if (normalIt->second.find(entity) == normalIt->second.end()) {
            return makeFallback("Visual config [normal] section is missing required entities.");
        }
    }

    constexpr std::array<VisualEntity, 6> requiredStatuses = {
        VisualEntity::StatusSlowness, VisualEntity::StatusOverload, VisualEntity::StatusBurning,
        VisualEntity::StatusShield, VisualEntity::StatusItemPickup, VisualEntity::StatusAttackBoost
    };
    const auto statusIt = parsed.styles.find(RenderMode::StatusOverlay);
    if (statusIt == parsed.styles.end()) {
        return makeFallback("Visual config is missing required [status] section.");
    }
    for (const VisualEntity entity : requiredStatuses) {
        if (statusIt->second.find(entity) == statusIt->second.end()) {
            return makeFallback("Visual config [status] section is missing required status entries.");
        }
    }

    return VisualConfigLoadResult{std::move(parsed), false, {}};
}
