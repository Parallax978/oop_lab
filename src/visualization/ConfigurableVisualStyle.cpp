#include "ConfigurableVisualStyle.h"

#include <SFML/Graphics.hpp>
#include <algorithm>
#include <string_view>
#include <utility>

namespace {
void drawRect(sf::RenderTarget& target, sf::Vector2f position,
              sf::Vector2f size, sf::Color color) {
    sf::RectangleShape shape(size);
    shape.setPosition(position);
    shape.setFillColor(color);
    target.draw(shape);
}

std::optional<VisualEntity> statusToVisualEntity(std::string_view typeId) {
    if (typeId == "slowness")     return VisualEntity::StatusSlowness;
    if (typeId == "overload")     return VisualEntity::StatusOverload;
    if (typeId == "burning")      return VisualEntity::StatusBurning;
    if (typeId == "shield")       return VisualEntity::StatusShield;
    if (typeId == "item_pickup")  return VisualEntity::StatusItemPickup;
    if (typeId == "attack_boost") return VisualEntity::StatusAttackBoost;
    return std::nullopt;
}

void drawCenteredGlyph(sf::RenderTarget& target, const sf::Font& font,
                       const EntityGlyph& glyph, sf::Vector2f center, unsigned charSize) {
    sf::Text text(font, sf::String::fromUtf8(glyph.symbol.begin(), glyph.symbol.end()), charSize);
    text.setFillColor(glyph.color);
    const sf::FloatRect bounds = text.getLocalBounds();
    text.setOrigin(bounds.position + bounds.size / 2.f);
    text.setPosition(center);
    target.draw(text);
}

void drawHpBar(sf::RenderTarget& target, const Robot& robot,
               sf::Vector2f origin, float cellSize, sf::Color barColor) {
    drawRect(target, origin + sf::Vector2f(cellSize * .18f, cellSize * .83f),
             {cellSize * .64f, cellSize * .07f}, {20, 28, 38});
    const float ratio = std::clamp(
        static_cast<float>(robot.getHp()) / static_cast<float>(robot.getMaxHp()),
        0.f, 1.f);
    drawRect(target, origin + sf::Vector2f(cellSize * .18f, cellSize * .83f),
             {cellSize * .64f * ratio, cellSize * .07f}, barColor);
}
}

ConfigurableVisualStyle::ConfigurableVisualStyle(const std::filesystem::path& configPath) {
    VisualConfigLoadResult result = VisualConfigLoader::loadFromFile(configPath);
    config_ = std::move(result.config);
    usedDefaults_ = result.usedDefaults;
    warning_ = std::move(result.warningMessage);
}

void ConfigurableVisualStyle::drawBoard(sf::RenderTarget& target,
                                        const sf::Font& font,
                                        const Field& field,
                                        const Robot& player,
                                        RenderMode mode,
                                        bool showStatusCells,
                                        std::optional<Point> selectedTarget) const {
    const auto playerPosition = field.getRobotPosition(&player);
    const sf::Vector2f viewSize = target.getView().getSize();
    if (viewSize.x <= 0.f || viewSize.y <= 0.f) return;

    const float margin = std::min({24.f, viewSize.x * .04f, viewSize.y * .04f});
    const float cellSize = std::min(
        (viewSize.x - 2.f * margin) / static_cast<float>(field.getWidth()),
        (viewSize.y - 2.f * margin) / static_cast<float>(field.getHeight()));
    const sf::Vector2f boardSize{
        cellSize * static_cast<float>(field.getWidth()),
        cellSize * static_cast<float>(field.getHeight())};
    const sf::Vector2f boardOrigin = target.getView().getCenter() - boardSize / 2.f;
    const float gap = cellSize * .025f;
    const unsigned charSize = std::max(10u, static_cast<unsigned>(cellSize * .56f));

    for (int y = 0; y < field.getHeight(); ++y) {
        for (int x = 0; x < field.getWidth(); ++x) {
            const Point point{x, y};
            const Cell& cell = field.getCell(point);
            const sf::Vector2f origin = boardOrigin +
                sf::Vector2f(cellSize * static_cast<float>(x), cellSize * static_cast<float>(y));
            const sf::Vector2f tileOrigin = origin + sf::Vector2f(gap, gap);
            const sf::Vector2f tileSize{cellSize - 2.f * gap, cellSize - 2.f * gap};
            const sf::Vector2f center = origin + sf::Vector2f(cellSize * .5f, cellSize * .5f);
            const bool visible = playerPosition &&
                playerPosition->distance(point) <= player.getViewRadius();

            if (!visible && !cell.isDiscovered()) {
                drawRect(target, tileOrigin, tileSize, {20, 26, 36});
                const EntityGlyph& fogGlyph = config_.getGlyph(mode, VisualEntity::FogHidden);
                drawCenteredGlyph(target, font, fogGlyph, center, charSize);
                continue;
            }

            const sf::Color tileBg = cell.getMoveCost() > 1 ? sf::Color(54, 44, 34)
                : (x + y) % 2 == 0 ? sf::Color(32, 43, 55) : sf::Color(28, 38, 49);
            drawRect(target, tileOrigin, tileSize, tileBg);

            const Robot* visibleRobot = visible ? field.getRobotAt(point) : nullptr;
            if (visibleRobot) {
                const VisualEntity entity = visibleRobot->isPlayer()
                    ? VisualEntity::Player : VisualEntity::Enemy;
                const EntityGlyph& glyph = config_.getGlyph(mode, entity);
                drawCenteredGlyph(target, font, glyph,
                                  origin + sf::Vector2f(cellSize * .5f, cellSize * .44f), charSize);
                drawHpBar(target, *visibleRobot, origin, cellSize, glyph.color);
            } else {
                std::optional<VisualEntity> statusEntity;
                if (showStatusCells && cell.isWalkable() && !field.getFactoryAt(point)) {
                    for (std::size_t i = 0; i < cell.getStatusCount(); ++i) {
                        const IStatus* status = cell.getStatus(i);
                        if (!status || status->isExpired()) continue;
                        statusEntity = statusToVisualEntity(status->getTypeId());
                        if (statusEntity.has_value()) break;
                    }
                }

                if (statusEntity.has_value()) {
                    const RenderMode statusMode = (mode == RenderMode::Targeting)
                        ? RenderMode::StatusOverlay : mode;
                    const EntityGlyph& glyph = config_.getGlyph(statusMode, *statusEntity);
                    drawCenteredGlyph(target, font, glyph, center, charSize);
                } else if (field.getFactoryAt(point)) {
                    drawCenteredGlyph(target, font, config_.getGlyph(mode, VisualEntity::Factory),
                                      center, charSize);
                } else if (!cell.isWalkable()) {
                    drawCenteredGlyph(target, font, config_.getGlyph(mode, VisualEntity::Wall),
                                      center, charSize);
                } else if (cell.getMoveCost() > 1) {
                    drawCenteredGlyph(target, font, config_.getGlyph(mode, VisualEntity::RoughTerrain),
                                      center, charSize);
                } else {
                    drawCenteredGlyph(target, font, config_.getGlyph(mode, VisualEntity::Floor),
                                      center, charSize);
                }
            }

            if (!visible) {
                drawRect(target, tileOrigin, tileSize, {0, 0, 0, 150});
            }
        }
    }

    if (selectedTarget && field.isInside(*selectedTarget)) {
        const EntityGlyph& cursorGlyph = config_.getGlyph(mode, VisualEntity::TargetCursor);
        const sf::Vector2f cellOrigin = boardOrigin + sf::Vector2f(
            cellSize * static_cast<float>(selectedTarget->x),
            cellSize * static_cast<float>(selectedTarget->y));

        sf::RectangleShape selection({cellSize - 2.f * gap, cellSize - 2.f * gap});
        selection.setPosition(cellOrigin + sf::Vector2f(gap, gap));
        selection.setFillColor(sf::Color::Transparent);
        selection.setOutlineColor(cursorGlyph.color);
        selection.setOutlineThickness(-cellSize * .06f);
        target.draw(selection);

        const unsigned cornerSize = std::max(9u, static_cast<unsigned>(cellSize * .32f));
        drawCenteredGlyph(target, font, cursorGlyph,
                          cellOrigin + sf::Vector2f(cellSize * .80f, cellSize * .22f), cornerSize);
    }
}

bool ConfigurableVisualStyle::usedDefaultConfig() const {
    return usedDefaults_;
}

const std::string& ConfigurableVisualStyle::getConfigWarning() const {
    return warning_;
}
