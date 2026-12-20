#include "KeyConfig.h"

#include <fstream>
#include <string_view>

namespace {
std::string trim(std::string_view text) {
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos) return {};
    const auto last = text.find_last_not_of(" \t\r\n");
    return std::string(text.substr(first, last - first + 1));
}

KeyConfigLoadResult makeDefaultFallback(const std::string& reason) {
    return KeyConfigLoadResult{
        KeyBindings::createDefault(),
        true,
        reason + " Default controls applied."
    };
}
}

KeyBindings KeyBindings::createDefault() {
    KeyBindings bindings;
    bindings.bind(CommandType::MoveUp,            InputKey::W);
    bindings.bind(CommandType::MoveDown,          InputKey::S);
    bindings.bind(CommandType::MoveLeft,          InputKey::A);
    bindings.bind(CommandType::MoveRight,         InputKey::D);
    bindings.bind(CommandType::EndTurn,           InputKey::Space);
    bindings.bind(CommandType::ToggleStatusCells, InputKey::Q);
    bindings.bind(CommandType::OpenInventory,     InputKey::I);
    bindings.bind(CommandType::Confirm,           InputKey::Enter);
    bindings.bind(CommandType::Cancel,            InputKey::Escape);
    bindings.bind(CommandType::SaveGame,          InputKey::F5);
    bindings.bind(CommandType::LoadGame,          InputKey::F9);
    bindings.bind(CommandType::ExitToMenu,        InputKey::M);
    bindings.bind(CommandType::Select1,           InputKey::Num1);
    bindings.bind(CommandType::Select2,           InputKey::Num2);
    bindings.bind(CommandType::Select3,           InputKey::Num3);
    bindings.bind(CommandType::Select4,           InputKey::Num4);
    bindings.bind(CommandType::Select5,           InputKey::Num5);
    bindings.bind(CommandType::Select6,           InputKey::Num6);
    return bindings;
}

bool KeyBindings::hasCommand(CommandType command) const {
    return commandToKey_.find(command) != commandToKey_.end();
}

bool KeyBindings::hasKey(InputKey key) const {
    return keyToCommand_.find(key) != keyToCommand_.end();
}

bool KeyBindings::bind(CommandType command, InputKey key) {
    if (hasCommand(command) || hasKey(key)) return false;
    commandToKey_.emplace(command, key);
    keyToCommand_.emplace(key, command);
    return true;
}

std::optional<CommandType> KeyBindings::findCommand(InputKey key) const {
    const auto it = keyToCommand_.find(key);
    if (it == keyToCommand_.end()) return std::nullopt;
    return it->second;
}

InputKey KeyBindings::findKey(CommandType command) const {
    const auto it = commandToKey_.find(command);
    if (it != commandToKey_.end()) return it->second;
    return InputKey::Escape;
}

std::size_t KeyBindings::size() const {
    return commandToKey_.size();
}

KeyConfigLoadResult KeyConfigLoader::loadFromFile(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input.is_open()) {
        return makeDefaultFallback("Cannot open controls config '" + path.string() + "'.");
    }

    KeyBindings parsed;
    std::string rawLine;
    int lineNumber = 0;

    while (std::getline(input, rawLine)) {
        ++lineNumber;
        const std::string line = trim(rawLine);
        if (line.empty() || line[0] == '#') continue;

        const auto eqPos = line.find('=');
        if (eqPos == std::string::npos) {
            return makeDefaultFallback(
                "Invalid controls config syntax on line " + std::to_string(lineNumber) + ".");
        }

        const std::string cmdToken = trim(std::string_view(line).substr(0, eqPos));
        const std::string keyToken = trim(std::string_view(line).substr(eqPos + 1));
        if (cmdToken.empty() || keyToken.empty()) {
            return makeDefaultFallback(
                "Empty command or key on line " + std::to_string(lineNumber) + ".");
        }

        const auto command = parseCommandType(cmdToken);
        if (!command.has_value()) {
            return makeDefaultFallback(
                "Unknown command '" + cmdToken + "' on line " + std::to_string(lineNumber) + ".");
        }

        const auto key = parseInputKey(keyToken);
        if (!key.has_value()) {
            return makeDefaultFallback(
                "Unknown key '" + keyToken + "' on line " + std::to_string(lineNumber) + ".");
        }

        if (parsed.hasCommand(*command)) {
            return makeDefaultFallback(
                "Command '" + std::string(commandTypeToString(*command)) +
                "' is assigned multiple keys (line " + std::to_string(lineNumber) + ").");
        }

        if (parsed.hasKey(*key)) {
            return makeDefaultFallback(
                "Key '" + std::string(inputKeyToString(*key)) +
                "' is assigned to multiple commands (line " + std::to_string(lineNumber) + ").");
        }

        parsed.bind(*command, *key);
    }

    if (parsed.size() != allCommandTypes().size()) {
        std::string missing;
        for (const CommandType cmd : allCommandTypes()) {
            if (!parsed.hasCommand(cmd)) {
                if (!missing.empty()) missing += ", ";
                missing += commandTypeToString(cmd);
            }
        }
        return makeDefaultFallback("Controls config is missing commands: " + missing + ".");
    }

    return KeyConfigLoadResult{std::move(parsed), false, {}};
}
