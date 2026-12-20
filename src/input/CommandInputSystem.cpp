#include "CommandInputSystem.h"

#include <array>
#include <utility>

CommandInputSystem::CommandInputSystem(const std::filesystem::path& configPath) {
    KeyConfigLoadResult result = KeyConfigLoader::loadFromFile(configPath);
    bindings_ = std::move(result.bindings);
    usingDefaults_ = result.usedDefaults;
    configWarning_ = std::move(result.warningMessage);
}

std::optional<GameCommand> CommandInputSystem::translateKey(InputKey key) const {
    const auto cmd = bindings_.findCommand(key);
    if (!cmd.has_value()) return std::nullopt;
    return GameCommand{*cmd, commandSlotIndex(*cmd)};
}

ControlHints CommandInputSystem::buildControlHints() const {
    auto keyStr = [this](CommandType cmd) {
        return std::string(inputKeyToString(bindings_.findKey(cmd)));
    };

    ControlHints hints;
    hints.moveKeys = keyStr(CommandType::MoveUp) + "/" +
                     keyStr(CommandType::MoveLeft) + "/" +
                     keyStr(CommandType::MoveDown) + "/" +
                     keyStr(CommandType::MoveRight);
    hints.endTurnKey = keyStr(CommandType::EndTurn);
    hints.toggleStatusKey = keyStr(CommandType::ToggleStatusCells);
    hints.inventoryKey = keyStr(CommandType::OpenInventory);
    hints.confirmKey = keyStr(CommandType::Confirm);
    hints.cancelKey = keyStr(CommandType::Cancel);
    hints.saveKey = keyStr(CommandType::SaveGame);
    hints.loadKey = keyStr(CommandType::LoadGame);
    hints.menuKey = keyStr(CommandType::ExitToMenu);

    constexpr std::array<CommandType, 6> slots = {
        CommandType::Select1, CommandType::Select2, CommandType::Select3,
        CommandType::Select4, CommandType::Select5, CommandType::Select6
    };
    const bool standardDigits =
        bindings_.findKey(CommandType::Select1) == InputKey::Num1 &&
        bindings_.findKey(CommandType::Select2) == InputKey::Num2 &&
        bindings_.findKey(CommandType::Select3) == InputKey::Num3 &&
        bindings_.findKey(CommandType::Select4) == InputKey::Num4 &&
        bindings_.findKey(CommandType::Select5) == InputKey::Num5 &&
        bindings_.findKey(CommandType::Select6) == InputKey::Num6;

    if (standardDigits) {
        hints.slotKeys = "1-6";
    } else {
        hints.slotKeys.clear();
        for (const CommandType slot : slots) {
            if (!hints.slotKeys.empty()) hints.slotKeys += "/";
            hints.slotKeys += keyStr(slot);
        }
    }
    return hints;
}

bool CommandInputSystem::usedDefaultConfig() const {
    return usingDefaults_;
}

const std::string& CommandInputSystem::getConfigWarning() const {
    return configWarning_;
}
