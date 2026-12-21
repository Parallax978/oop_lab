#pragma once

#include <optional>
#include <string>
#include <vector>
#include "GameTypes.h"
#include "Point.h"

class Field;
class Robot;

enum class RenderMode {
    Normal,
    StatusOverlay,
    Targeting
};

struct GameRenderState {
    const Field* field{nullptr};
    const Robot* player{nullptr};

    std::string modeName;
    std::string difficultyName;
    std::vector<std::string> activeModifiers;

    int currentLevel{1};
    std::optional<int> totalLevels;
    int turnNumber{1};
    int movesLeft{-1};
    int maxMoves{0};

    GamePhase phase{GamePhase::PlayerTurn};
    GameState state{GameState::InProgress};
    bool showStatusCells{true};
    std::optional<Point> selectedTarget;
    std::string message;

    std::string overlayMenuTitle;
    std::vector<std::string> overlayMenuOptions;
    std::string overlayMenuFooter;
};

struct MenuRenderState {
    std::string title;
    std::vector<std::string> options;
    std::string footer;
    std::string notification;
};
