#pragma once

#include <SFML/Graphics/Font.hpp>
#include <SFML/Graphics/RenderTarget.hpp>
#include <filesystem>
#include <optional>
#include <string>
#include "Field.h"
#include "RenderState.h"
#include "VisualConfig.h"

class ConfigurableVisualStyle {
public:
    explicit ConfigurableVisualStyle(const std::filesystem::path& configPath = "config/visual.txt");

    void drawBoard(sf::RenderTarget& target,
                   const sf::Font& font,
                   const Field& field,
                   const Robot& player,
                   RenderMode mode,
                   bool showStatusCells,
                   std::optional<Point> selectedTarget = std::nullopt) const;

    bool usedDefaultConfig() const;
    const std::string& getConfigWarning() const;

private:
    VisualStyleConfig config_;
    bool usedDefaults_{false};
    std::string warning_;
};
