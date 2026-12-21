#pragma once

#include <SFML/System/Clock.hpp>
#include <exception>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include "CommandInputSystem.h"
#include "Difficulty.h"
#include "EndlessLevelStrategy.h"
#include "FixedLevelStrategy.h"
#include "Game.h"
#include "GameVisualizer.h"
#include "IGameSession.h"
#include "LevelLoadException.h"
#include "RandomLevelStrategy.h"
#include "SaveLoadSystem.h"
#include "WindowHost.h"

enum class AppScreen {
    MainMenu,
    ModeSelect,
    DifficultySelect,
    InGame
};

enum class SelectedGameMode {
    Fixed,
    Random,
    Endless
};

template <typename VisualStyle>
class Application {
public:
    static constexpr int DefaultRandomLevelCount = 3;

    Application(std::filesystem::path controlsPath = "config/controls.txt",
                std::filesystem::path visualPath = "config/visual.txt",
                std::filesystem::path levelsPath = "data/levels.txt",
                std::filesystem::path savePath = "saves/save1.txt")
        : window_(1100, 760, "RoboGame"),
          input_(controlsPath),
          visualizer_(visualPath),
          levelsPath_(std::move(levelsPath)),
          savePath_(std::move(savePath)) {
        if (input_.usedDefaultConfig()) {
            appendMenuNotification(input_.getConfigWarning());
        }
        if (visualizer_.getStyle().usedDefaultConfig()) {
            appendMenuNotification(visualizer_.getStyle().getConfigWarning());
        }
    }

    void run() {
        while (window_.isOpen()) {
            const auto keys = window_.pollKeys();
            if (!window_.isOpen()) break;

            for (const InputKey key : keys) {
                if (const auto cmd = input_.translateKey(key)) {
                    dispatchCommand(*cmd);
                }
                if (!window_.isOpen()) break;
            }
            if (!window_.isOpen()) break;

            if (screen_ == AppScreen::InGame && activeGame_ &&
                activeGame_->getPhase() == GamePhase::EnemyTurn) {
                if (enemyStepClock_.getElapsedTime().asMilliseconds() >= 100) {
                    activeGame_->stepEnemyTurn();
                    enemyStepClock_.restart();
                }
            }

            renderCurrentScreen();
            window_.display();
        }
    }

private:
    void appendMenuNotification(const std::string& text) {
        if (text.empty()) return;
        if (!menuNotification_.empty()) menuNotification_ += '\n';
        menuNotification_ += text;
    }

    void reportError(const std::string& message) {
        if (screen_ == AppScreen::InGame && activeGame_) {
            activeGame_->setNotification(message);
        } else {
            menuNotification_ = message;
        }
    }

    void dispatchCommand(const GameCommand& cmd) {
        switch (screen_) {
        case AppScreen::MainMenu:
            handleMainMenuCommand(cmd);
            break;
        case AppScreen::ModeSelect:
            handleModeSelectCommand(cmd);
            break;
        case AppScreen::DifficultySelect:
            handleDifficultySelectCommand(cmd);
            break;
        case AppScreen::InGame:
            handleInGameCommand(cmd);
            break;
        }
    }

    void handleMainMenuCommand(const GameCommand& cmd) {
        if (cmd.type == CommandType::Cancel || cmd.type == CommandType::Select3) {
            window_.close();
            return;
        }
        if (cmd.type == CommandType::Select1) {
            menuNotification_.clear();
            screen_ = AppScreen::ModeSelect;
            return;
        }
        if (cmd.type == CommandType::Select2) {
            tryLoadGame();
        }
    }

    void handleModeSelectCommand(const GameCommand& cmd) {
        if (cmd.type == CommandType::Cancel) {
            screen_ = AppScreen::MainMenu;
            return;
        }
        if (cmd.type == CommandType::Select1) {
            pendingMode_ = SelectedGameMode::Fixed;
            screen_ = AppScreen::DifficultySelect;
        } else if (cmd.type == CommandType::Select2) {
            pendingMode_ = SelectedGameMode::Random;
            screen_ = AppScreen::DifficultySelect;
        } else if (cmd.type == CommandType::Select3) {
            pendingMode_ = SelectedGameMode::Endless;
            screen_ = AppScreen::DifficultySelect;
        }
    }

    void handleDifficultySelectCommand(const GameCommand& cmd) {
        if (cmd.type == CommandType::Cancel) {
            screen_ = AppScreen::ModeSelect;
            return;
        }

        DifficultyLevel level;
        if (cmd.type == CommandType::Select1)      level = DifficultyLevel::Easy;
        else if (cmd.type == CommandType::Select2) level = DifficultyLevel::Normal;
        else if (cmd.type == CommandType::Select3) level = DifficultyLevel::Hard;
        else if (cmd.type == CommandType::Select4) level = DifficultyLevel::Nightmare;
        else return;

        const DifficultyConfig diff = DifficultySystem::createWithRandomModifiers(level);
        try {
            switch (pendingMode_) {
            case SelectedGameMode::Fixed:
                startNewGame<FixedLevelStrategy>(diff, levelsPath_);
                break;
            case SelectedGameMode::Random:
                startNewGame<RandomLevelStrategy<DefaultRandomLevelCount>>(diff);
                break;
            case SelectedGameMode::Endless:
                startNewGame<EndlessLevelStrategy>(diff);
                break;
            }
        } catch (const std::exception& error) {
            menuNotification_ = std::string("Cannot start game: ") + error.what();
            screen_ = AppScreen::MainMenu;
        }
    }

    void handleInGameCommand(const GameCommand& cmd) {
        if (!activeGame_) {
            screen_ = AppScreen::MainMenu;
            return;
        }

        if (activeGame_->isFinished()) {
            if (cmd.type == CommandType::Confirm ||
                cmd.type == CommandType::ExitToMenu ||
                cmd.type == CommandType::Cancel) {
                activeGame_.reset();
                menuNotification_.clear();
                screen_ = AppScreen::MainMenu;
            }
            return;
        }

        if (cmd.type == CommandType::ExitToMenu) {
            activeGame_.reset();
            menuNotification_ = "Returned to main menu.";
            screen_ = AppScreen::MainMenu;
            return;
        }

        if (cmd.type == CommandType::SaveGame) {
            if (activeGame_->canSaveOrLoad()) {
                trySaveGame();
            } else {
                activeGame_->setNotification("You can save only during your turn.");
            }
            return;
        }

        if (cmd.type == CommandType::LoadGame) {
            if (activeGame_->canSaveOrLoad()) {
                tryLoadGame();
            } else {
                activeGame_->setNotification("You can load only during your turn.");
            }
            return;
        }

        const GamePhase before = activeGame_->getPhase();
        activeGame_->handleCommand(cmd);
        if (before != GamePhase::EnemyTurn && activeGame_->getPhase() == GamePhase::EnemyTurn) {
            enemyStepClock_.restart();
        }
    }

    template <typename LevelStrategy, typename... Args>
    void startNewGame(const DifficultyConfig& difficulty, Args&&... args) {
        auto game = std::make_unique<Game<LevelStrategy>>(
            LevelStrategy(std::forward<Args>(args)...));
        game->startNewGame(difficulty);
        activeGame_ = std::move(game);
        menuNotification_.clear();
        screen_ = AppScreen::InGame;
    }

    void trySaveGame() {
        const GameSaveData snapshot = activeGame_->exportSaveData();
        const SaveResult result = SaveLoadSystem::save(snapshot, savePath_);
        if (result.success) {
            activeGame_->setNotification("Game saved to " + savePath_.string());
        } else {
            activeGame_->setNotification("Save failed: " + result.errorMessage);
        }
    }

    void tryLoadGame() {
        const LoadResult result = SaveLoadSystem::load(savePath_);
        if (!result.success || !result.data.has_value()) {
            reportError("Load failed: " + result.errorMessage);
            return;
        }

        try {
            auto candidate = createSessionFromSave(*result.data);
            candidate->loadFromSaveData(*result.data);
            activeGame_ = std::move(candidate);
            menuNotification_.clear();
            screen_ = AppScreen::InGame;
        } catch (const std::exception& error) {
            reportError(std::string("Load failed: ") + error.what());
        }
    }

    std::unique_ptr<IGameSession> createSessionFromSave(const GameSaveData& data) const {
        if (data.modeId == "fixed") {
            FixedLevelStrategy strategy(data.levelsFilePath);
            if (data.currentLevel > strategy.getTotalLevels().value_or(0)) {
                throw LevelLoadException("Saved level exceeds level count in levels file.");
            }
            return std::make_unique<Game<FixedLevelStrategy>>(std::move(strategy));
        }
        if (data.modeId == "random") {
            switch (data.totalLevels) {
            case 1:  return std::make_unique<Game<RandomLevelStrategy<1>>>();
            case 2:  return std::make_unique<Game<RandomLevelStrategy<2>>>();
            case 3:  return std::make_unique<Game<RandomLevelStrategy<3>>>();
            case 4:  return std::make_unique<Game<RandomLevelStrategy<4>>>();
            case 5:  return std::make_unique<Game<RandomLevelStrategy<5>>>();
            default:
                throw std::runtime_error(
                    "Unsupported random level count in save: " + std::to_string(data.totalLevels));
            }
        }
        if (data.modeId == "endless") {
            return std::make_unique<Game<EndlessLevelStrategy>>();
        }
        throw std::runtime_error("Unknown game mode in save: " + data.modeId);
    }

    void renderCurrentScreen() {
        const ControlHints hints = input_.buildControlHints();
        if (screen_ == AppScreen::InGame && activeGame_) {
            visualizer_.renderGame(window_.getRenderTarget(), activeGame_->buildRenderState(), hints);
            return;
        }

        MenuRenderState menu;
        menu.notification = menuNotification_;
        if (screen_ == AppScreen::MainMenu) {
            menu.title = "ROBOGAME - MAIN MENU";
            menu.options = {
                "1. New Game",
                "2. Load Game (" + savePath_.string() + ")",
                "3. Exit"
            };
            menu.footer = "Press " + hints.slotKeys + " to select | " + hints.cancelKey + " to exit.";
        } else if (screen_ == AppScreen::ModeSelect) {
            menu.title = "SELECT GAME MODE";
            menu.options = {
                "1. Fixed Levels (from " + levelsPath_.string() + ")",
                "2. Random Levels (" + std::to_string(DefaultRandomLevelCount) + " levels)",
                "3. Endless Mode"
            };
            menu.footer = "Choose mode (1-3) | " + hints.cancelKey + " - back.";
        } else if (screen_ == AppScreen::DifficultySelect) {
            menu.title = "SELECT DIFFICULTY";
            menu.options = {
                "1. Easy      - weaker enemies (0.85x), 0 random modifiers",
                "2. Normal    - stronger enemies (1.10x), 1 random modifier",
                "3. Hard      - tough enemies (1.35x), 2 random modifiers",
                "4. Nightmare - brutal enemies (1.65x), 3 random modifiers"
            };
            menu.footer = "Choose difficulty (1-4) | " + hints.cancelKey + " - back.";
        }
        visualizer_.renderMenu(window_.getRenderTarget(), menu);
    }

    WindowHost window_;
    CommandInputSystem input_;
    GameVisualizer<VisualStyle> visualizer_;
    std::unique_ptr<IGameSession> activeGame_;
    AppScreen screen_{AppScreen::MainMenu};
    SelectedGameMode pendingMode_{SelectedGameMode::Random};
    std::string menuNotification_;
    sf::Clock enemyStepClock_;
    std::filesystem::path levelsPath_;
    std::filesystem::path savePath_;
};
