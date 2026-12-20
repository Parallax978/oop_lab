#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include "ControlHints.h"
#include "GameCommand.h"
#include "InputKey.h"
#include "KeyConfig.h"

class CommandInputSystem {
public:
    explicit CommandInputSystem(const std::filesystem::path& configPath = "config/controls.txt");

    std::optional<GameCommand> translateKey(InputKey key) const;
    ControlHints buildControlHints() const;

    bool usedDefaultConfig() const;
    const std::string& getConfigWarning() const;

private:
    KeyBindings bindings_;
    bool usingDefaults_{false};
    std::string configWarning_;
};
