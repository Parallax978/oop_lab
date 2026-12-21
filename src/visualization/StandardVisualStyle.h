#pragma once

#include <SFML/Graphics/Font.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <filesystem>
#include <optional>
#include <string>
#include "Field.h"
#include "RenderState.h"

class StandardVisualStyle {
public:
    StandardVisualStyle() = default;
    explicit StandardVisualStyle(const std::filesystem::path&) {}

    void drawBoard(sf::RenderTarget& target,
                   const sf::Font& font,
                   const Field& field,
                   const Robot& player,
                   RenderMode mode,
                   bool showStatusCells,
                   std::optional<Point> selectedTarget = std::nullopt) const;

    bool usedDefaultConfig() const;
    const std::string& getConfigWarning() const;
};
