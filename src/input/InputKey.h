#pragma once

#include <cctype>
#include <optional>
#include <string>
#include <string_view>

enum class InputKey {
    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Num0, Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
    Up, Down, Left, Right,
    Space, Enter, Escape, Tab, Backspace,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12
};

inline std::optional<InputKey> parseInputKey(std::string_view token) {
    if (token.empty()) return std::nullopt;

    std::string upper;
    upper.reserve(token.size());
    for (unsigned char ch : token) {
        upper.push_back(static_cast<char>(std::toupper(ch)));
    }

    if (upper.size() == 1) {
        const char ch = upper[0];
        if (ch >= 'A' && ch <= 'Z') {
            return static_cast<InputKey>(static_cast<int>(InputKey::A) + (ch - 'A'));
        }
        if (ch >= '0' && ch <= '9') {
            return static_cast<InputKey>(static_cast<int>(InputKey::Num0) + (ch - '0'));
        }
        return std::nullopt;
    }

    if (upper.size() == 4 && upper.substr(0, 3) == "NUM" && upper[3] >= '0' && upper[3] <= '9') {
        return static_cast<InputKey>(static_cast<int>(InputKey::Num0) + (upper[3] - '0'));
    }

    if (upper == "UP")        return InputKey::Up;
    if (upper == "DOWN")      return InputKey::Down;
    if (upper == "LEFT")      return InputKey::Left;
    if (upper == "RIGHT")     return InputKey::Right;
    if (upper == "SPACE")     return InputKey::Space;
    if (upper == "ENTER" || upper == "RETURN") return InputKey::Enter;
    if (upper == "ESCAPE" || upper == "ESC")   return InputKey::Escape;
    if (upper == "TAB")       return InputKey::Tab;
    if (upper == "BACKSPACE") return InputKey::Backspace;

    if (upper == "F1")  return InputKey::F1;
    if (upper == "F2")  return InputKey::F2;
    if (upper == "F3")  return InputKey::F3;
    if (upper == "F4")  return InputKey::F4;
    if (upper == "F5")  return InputKey::F5;
    if (upper == "F6")  return InputKey::F6;
    if (upper == "F7")  return InputKey::F7;
    if (upper == "F8")  return InputKey::F8;
    if (upper == "F9")  return InputKey::F9;
    if (upper == "F10") return InputKey::F10;
    if (upper == "F11") return InputKey::F11;
    if (upper == "F12") return InputKey::F12;

    return std::nullopt;
}

inline std::string_view inputKeyToString(InputKey key) {
    switch (key) {
    case InputKey::A: return "A";
    case InputKey::B: return "B";
    case InputKey::C: return "C";
    case InputKey::D: return "D";
    case InputKey::E: return "E";
    case InputKey::F: return "F";
    case InputKey::G: return "G";
    case InputKey::H: return "H";
    case InputKey::I: return "I";
    case InputKey::J: return "J";
    case InputKey::K: return "K";
    case InputKey::L: return "L";
    case InputKey::M: return "M";
    case InputKey::N: return "N";
    case InputKey::O: return "O";
    case InputKey::P: return "P";
    case InputKey::Q: return "Q";
    case InputKey::R: return "R";
    case InputKey::S: return "S";
    case InputKey::T: return "T";
    case InputKey::U: return "U";
    case InputKey::V: return "V";
    case InputKey::W: return "W";
    case InputKey::X: return "X";
    case InputKey::Y: return "Y";
    case InputKey::Z: return "Z";
    case InputKey::Num0: return "0";
    case InputKey::Num1: return "1";
    case InputKey::Num2: return "2";
    case InputKey::Num3: return "3";
    case InputKey::Num4: return "4";
    case InputKey::Num5: return "5";
    case InputKey::Num6: return "6";
    case InputKey::Num7: return "7";
    case InputKey::Num8: return "8";
    case InputKey::Num9: return "9";
    case InputKey::Up: return "Up";
    case InputKey::Down: return "Down";
    case InputKey::Left: return "Left";
    case InputKey::Right: return "Right";
    case InputKey::Space: return "Space";
    case InputKey::Enter: return "Enter";
    case InputKey::Escape: return "Esc";
    case InputKey::Tab: return "Tab";
    case InputKey::Backspace: return "Backspace";
    case InputKey::F1: return "F1";
    case InputKey::F2: return "F2";
    case InputKey::F3: return "F3";
    case InputKey::F4: return "F4";
    case InputKey::F5: return "F5";
    case InputKey::F6: return "F6";
    case InputKey::F7: return "F7";
    case InputKey::F8: return "F8";
    case InputKey::F9: return "F9";
    case InputKey::F10: return "F10";
    case InputKey::F11: return "F11";
    case InputKey::F12: return "F12";
    }
    return "?";
}
