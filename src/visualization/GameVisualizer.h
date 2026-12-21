#pragma once

#include <SFML/Graphics.hpp>
#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "ControlHints.h"
#include "Field.h"
#include "RenderState.h"
#include "Robot.h"

template <typename VisualStyle>
class GameVisualizer {
public:
    template <typename... Args>
    explicit GameVisualizer(Args&&... styleArgs)
        : canvas_({1100, 760}), style_(std::forward<Args>(styleArgs)...) {
        bool loaded = false;
        for (const auto& path : {"assets/fonts/DejaVuSans.ttf",
                                 "C:/Windows/Fonts/segoeui.ttf",
                                 "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                                 "/System/Library/Fonts/Supplemental/Arial.ttf"}) {
            if (std::filesystem::exists(path) && font_.openFromFile(path)) {
                loaded = true;
                break;
            }
        }
        if (!loaded) {
            throw std::runtime_error("Font not found. Add assets/fonts/DejaVuSans.ttf.");
        }
    }

    void renderMenu(sf::RenderTarget& target, const MenuRenderState& menu) {
        drawMenuCanvas(menu.title, {}, menu.options, menu.notification, menu.footer);
        presentTo(target);
    }

    void renderGame(sf::RenderTarget& target,
                    const GameRenderState& state,
                    const ControlHints& hints) {
        if (state.phase == GamePhase::SelectingStartingAbility ||
            state.phase == GamePhase::RankUpSelection ||
            state.phase == GamePhase::InventoryOpen ||
            state.phase == GamePhase::Finished) {
            std::string subtitle;
            if (state.phase == GamePhase::SelectingStartingAbility) {
                subtitle = state.modeName + " | Difficulty: " + state.difficultyName;
                if (!state.activeModifiers.empty()) {
                    subtitle += "\nModifiers: ";
                    for (std::size_t i = 0; i < state.activeModifiers.size(); ++i) {
                        if (i > 0) subtitle += "; ";
                        subtitle += state.activeModifiers[i];
                    }
                }
            }
            std::string title = state.overlayMenuTitle;
            std::string footer = state.overlayMenuFooter;
            if (state.phase == GamePhase::Finished) {
                title = (state.state == GameState::PlayerWon) ? "VICTORY" : "DEFEAT";
                subtitle = state.modeName + " | Level " + std::to_string(state.currentLevel) +
                           " | Difficulty: " + state.difficultyName;
                footer = "Press " + hints.confirmKey + " or " + hints.menuKey + " to return to menu.";
            }
            drawMenuCanvas(title, subtitle, state.overlayMenuOptions, state.message, footer);
            presentTo(target);
            return;
        }

        if (!state.field || !state.player) return;

        canvas_.clear(sf::Color(17, 23, 34));

        sf::View boardView(sf::FloatRect({0.f, 0.f}, {720.f, 620.f}));
        boardView.setViewport(sf::FloatRect({24.f / 1100.f, 95.f / 760.f},
                                            {720.f / 1100.f, 620.f / 760.f}));
        canvas_.setView(boardView);

        const RenderMode mode = state.selectedTarget.has_value()
            ? RenderMode::Targeting
            : (state.showStatusCells ? RenderMode::StatusOverlay : RenderMode::Normal);
        style_.drawBoard(canvas_, font_, *state.field, *state.player, mode,
                         state.showStatusCells, state.selectedTarget);

        canvas_.setView(canvas_.getDefaultView());

        drawText("ROBOGAME", {40.f, 18.f}, 28, sf::Color(65, 205, 180));
        std::string header = state.modeName + "  |  Level " + std::to_string(state.currentLevel);
        if (state.totalLevels.has_value()) {
            header += "/" + std::to_string(*state.totalLevels);
        } else {
            header += " (Endless)";
        }
        drawText(header, {245.f, 25.f}, 19, sf::Color(195, 210, 225));

        drawText("Turn " + std::to_string(state.turnNumber) + "  |  " + state.difficultyName,
                 {775.f, 22.f}, 20);

        if (state.activeModifiers.empty()) {
            drawText("Modifiers: None", {775.f, 52.f}, 14, sf::Color(145, 158, 175));
        } else {
            std::string mods;
            for (const auto& mod : state.activeModifiers) {
                if (!mods.empty()) mods += '\n';
                mods += "- " + mod;
            }
            drawText(mods, {775.f, 50.f}, 13, sf::Color(245, 170, 105));
        }

        const Robot& player = *state.player;
        std::string info = "HP: " + std::to_string(player.getHp()) + "/" +
            std::to_string(player.getMaxHp()) +
            "\nEnergy: " + std::to_string(player.getEnergy()) + "/" +
            std::to_string(player.getMaxEnergy()) +
            "\nRank: " + std::to_string(player.getRank()) + "  XP: " +
            std::to_string(player.getExp()) + "/" + std::to_string(player.getExpToNextRank()) +
            "\nAttack: " + std::to_string(player.getAttack());
        if (state.movesLeft >= 0) {
            info += "\nMoves: " + std::to_string(state.movesLeft) + "/" +
                    std::to_string(state.maxMoves);
        }
        if (const auto* inventory = player.getInventory()) {
            info += "\nInventory: " + std::to_string(inventory->getItemCount()) + "/" +
                    std::to_string(inventory->getCapacity());
        }
        drawText(info, {775.f, 105.f}, 17);

        drawText("ABILITIES", {775.f, 252.f}, 18, sf::Color(65, 205, 180));
        for (std::size_t i = 0; i < player.getAbilityCount(); ++i) {
            const auto* ability = player.getAbility(i);
            drawText(std::to_string(i + 1) + ". " + std::string(ability->getName()) +
                     " [" + std::to_string(ability->getEnergyCost()) + "]",
                     {775.f, 278.f + static_cast<float>(i) * 24.f}, 16,
                     player.getEnergy() >= ability->getEnergyCost()
                         ? sf::Color(220, 230, 240)
                         : sf::Color(135, 145, 160));
        }

        drawText("STATUSES", {775.f, 384.f}, 18, sf::Color(65, 205, 180));
        std::string statuses;
        for (std::size_t i = 0; i < player.getStatusCount(); ++i) {
            if (!statuses.empty()) statuses += '\n';
            statuses += wrapText(player.getStatus(i)->getDescription(), 32);
        }
        const float statusLines = 1.f + static_cast<float>(
            std::count(statuses.begin(), statuses.end(), '\n'));
        unsigned statusSize = 15;
        while (statusSize > 9 && font_.getLineSpacing(statusSize) * statusLines > 125.f) {
            --statusSize;
        }
        drawText(statuses.empty() ? "None" : statuses, {775.f, 410.f}, statusSize);

        drawText("CONTROLS", {775.f, 548.f}, 18, sf::Color(65, 205, 180));
        std::string controlsText;
        if (state.selectedTarget.has_value()) {
            controlsText = hints.moveKeys + " - select target\n" +
                           hints.confirmKey + " - confirm | " + hints.cancelKey + " - cancel\n" +
                           hints.toggleStatusKey + " - toggle status cells";
        } else {
            controlsText = hints.moveKeys + " - move / interact\n" +
                           hints.slotKeys + " - ability | " + hints.inventoryKey + " - inventory\n" +
                           hints.endTurnKey + " - end turn | " + hints.toggleStatusKey +
                           (state.showStatusCells ? " - hide statuses" : " - show statuses") + "\n" +
                           hints.saveKey + " - save | " + hints.loadKey + " - load\n" +
                           hints.menuKey + " - exit to menu";
        }
        drawText(controlsText, {775.f, 574.f}, 15);

        if (state.showStatusCells && state.selectedTarget && state.field->isInside(*state.selectedTarget)) {
            const auto position = state.field->getRobotPosition(&player);
            const Cell& cell = state.field->getCell(*state.selectedTarget);
            const bool visible = position &&
                position->distance(*state.selectedTarget) <= player.getViewRadius();
            if (visible || cell.isDiscovered()) {
                std::string effects;
                for (std::size_t index = 0; index < cell.getStatusCount(); ++index) {
                    const IStatus* status = cell.getStatus(index);
                    if (!status || status->isExpired()) continue;
                    if (!effects.empty()) effects += "; ";
                    effects += status->getDescription();
                }
                if (!effects.empty()) {
                    drawText(wrapText(effects, 90), {40.f, 62.f}, 16);
                }
            }
        }

        drawText(wrapText(state.message, 100), {40.f, 720.f}, 17, sf::Color(245, 200, 110));
        presentTo(target);
    }

    const VisualStyle& getStyle() const {
        return style_;
    }

private:
    static std::string wrapText(const std::string& input, std::size_t width) {
        std::string result;
        std::size_t column = 0;
        for (char character : input) {
            if (character == '\n') {
                column = 0;
            } else if (column >= width && character == ' ') {
                result += '\n';
                column = 0;
                continue;
            } else {
                ++column;
            }
            result += character;
        }
        return result;
    }

    void drawText(const std::string& value, sf::Vector2f position,
                  unsigned size = 20, sf::Color color = sf::Color(220, 230, 240)) {
        sf::Text label(font_, value, size);
        label.setPosition(position);
        label.setFillColor(color);
        canvas_.draw(label);
    }

    void drawMenuCanvas(const std::string& title,
                        const std::string& subtitle,
                        const std::vector<std::string>& options,
                        const std::string& notification,
                        const std::string& footer) {
        canvas_.setView(canvas_.getDefaultView());
        canvas_.clear(sf::Color(17, 23, 34));
        drawText(title, {90.f, 76.f}, 32, sf::Color(65, 205, 180));
        if (!subtitle.empty()) {
            drawText(wrapText(subtitle, 85), {90.f, 126.f}, 18, sf::Color(185, 200, 218));
        }
        const float startY = subtitle.empty() ? 190.f : 210.f;
        for (std::size_t i = 0; i < options.size(); ++i) {
            drawText(options[i], {95.f, startY + static_cast<float>(i) * 52.f}, 22);
        }
        if (!notification.empty()) {
            drawText(wrapText(notification, 85), {95.f, 575.f}, 18, sf::Color(245, 185, 95));
        }
        if (!footer.empty()) {
            drawText(wrapText(footer, 90), {95.f, 670.f}, 18, sf::Color(175, 190, 208));
        }
    }

    void presentTo(sf::RenderTarget& target) {
        canvas_.display();
        target.clear(sf::Color(12, 17, 25));
        target.draw(sf::Sprite(canvas_.getTexture()));
    }

    sf::RenderTexture canvas_;
    sf::Font font_;
    VisualStyle style_;
};
