#pragma once

#include <string>
#include <string_view>
#include "Difficulty.h"
#include "GameCommand.h"
#include "GameSaveData.h"
#include "GameTypes.h"
#include "RenderState.h"

class IGameSession {
public:
    virtual ~IGameSession() = default;

    virtual void startNewGame(const DifficultyConfig& difficulty) = 0;
    virtual void handleCommand(const GameCommand& command) = 0;
    virtual bool stepEnemyTurn() = 0;

    virtual bool canSaveOrLoad() const = 0;
    virtual bool isFinished() const = 0;
    virtual GamePhase getPhase() const = 0;
    virtual GameState getState() const = 0;
    virtual std::string_view getModeId() const = 0;

    virtual GameRenderState buildRenderState() const = 0;
    virtual GameSaveData exportSaveData() const = 0;
    virtual void loadFromSaveData(const GameSaveData& data) = 0;
    virtual void setNotification(std::string message) = 0;
};
