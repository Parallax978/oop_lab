#pragma once

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include "GameCommand.h"
#include "InputKey.h"

class KeyBindings {
public:
    static KeyBindings createDefault();

    bool hasCommand(CommandType command) const;
    bool hasKey(InputKey key) const;
    bool bind(CommandType command, InputKey key);

    std::optional<CommandType> findCommand(InputKey key) const;
    InputKey findKey(CommandType command) const;
    std::size_t size() const;

private:
    std::unordered_map<InputKey, CommandType> keyToCommand_;
    std::unordered_map<CommandType, InputKey> commandToKey_;
};

struct KeyConfigLoadResult {
    KeyBindings bindings;
    bool usedDefaults{false};
    std::string warningMessage;
};

class KeyConfigLoader {
public:
    static KeyConfigLoadResult loadFromFile(const std::filesystem::path& path);
};
