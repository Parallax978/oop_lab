#pragma once

#include <array>
#include <cctype>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

enum class CommandType {
    MoveUp,
    MoveDown,
    MoveLeft,
    MoveRight,
    EndTurn,
    ToggleStatusCells,
    OpenInventory,
    Confirm,
    Cancel,
    SaveGame,
    LoadGame,
    ExitToMenu,
    Select1,
    Select2,
    Select3,
    Select4,
    Select5,
    Select6
};

struct GameCommand {
    CommandType type{CommandType::Cancel};
    std::optional<std::size_t> slotIndex;
};

inline constexpr std::array<CommandType, 18> allCommandTypes() {
    return {
        CommandType::MoveUp,
        CommandType::MoveDown,
        CommandType::MoveLeft,
        CommandType::MoveRight,
        CommandType::EndTurn,
        CommandType::ToggleStatusCells,
        CommandType::OpenInventory,
        CommandType::Confirm,
        CommandType::Cancel,
        CommandType::SaveGame,
        CommandType::LoadGame,
        CommandType::ExitToMenu,
        CommandType::Select1,
        CommandType::Select2,
        CommandType::Select3,
        CommandType::Select4,
        CommandType::Select5,
        CommandType::Select6
    };
}

inline std::optional<std::size_t> commandSlotIndex(CommandType type) {
    switch (type) {
    case CommandType::Select1: return 0;
    case CommandType::Select2: return 1;
    case CommandType::Select3: return 2;
    case CommandType::Select4: return 3;
    case CommandType::Select5: return 4;
    case CommandType::Select6: return 5;
    default: return std::nullopt;
    }
}

inline std::string_view commandTypeToString(CommandType type) {
    switch (type) {
    case CommandType::MoveUp:            return "MOVE_UP";
    case CommandType::MoveDown:          return "MOVE_DOWN";
    case CommandType::MoveLeft:          return "MOVE_LEFT";
    case CommandType::MoveRight:         return "MOVE_RIGHT";
    case CommandType::EndTurn:           return "END_TURN";
    case CommandType::ToggleStatusCells: return "TOGGLE_STATUSES";
    case CommandType::OpenInventory:     return "OPEN_INVENTORY";
    case CommandType::Confirm:           return "CONFIRM";
    case CommandType::Cancel:            return "CANCEL";
    case CommandType::SaveGame:          return "SAVE_GAME";
    case CommandType::LoadGame:          return "LOAD_GAME";
    case CommandType::ExitToMenu:        return "EXIT_TO_MENU";
    case CommandType::Select1:           return "SELECT_1";
    case CommandType::Select2:           return "SELECT_2";
    case CommandType::Select3:           return "SELECT_3";
    case CommandType::Select4:           return "SELECT_4";
    case CommandType::Select5:           return "SELECT_5";
    case CommandType::Select6:           return "SELECT_6";
    }
    return "UNKNOWN";
}

inline std::optional<CommandType> parseCommandType(std::string_view token) {
    if (token.empty()) return std::nullopt;

    std::string upper;
    upper.reserve(token.size());
    for (unsigned char ch : token) {
        upper.push_back(static_cast<char>(std::toupper(ch)));
    }

    for (const CommandType cmd : allCommandTypes()) {
        if (upper == commandTypeToString(cmd)) return cmd;
    }
    return std::nullopt;
}
