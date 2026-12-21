#include "SfmlKeyAdapter.h"

std::optional<InputKey> mapSfmlKey(const sf::Event::KeyPressed& event) {
    using Scan = sf::Keyboard::Scancode;
    switch (event.scancode) {
    case Scan::A: return InputKey::A;
    case Scan::B: return InputKey::B;
    case Scan::C: return InputKey::C;
    case Scan::D: return InputKey::D;
    case Scan::E: return InputKey::E;
    case Scan::F: return InputKey::F;
    case Scan::G: return InputKey::G;
    case Scan::H: return InputKey::H;
    case Scan::I: return InputKey::I;
    case Scan::J: return InputKey::J;
    case Scan::K: return InputKey::K;
    case Scan::L: return InputKey::L;
    case Scan::M: return InputKey::M;
    case Scan::N: return InputKey::N;
    case Scan::O: return InputKey::O;
    case Scan::P: return InputKey::P;
    case Scan::Q: return InputKey::Q;
    case Scan::R: return InputKey::R;
    case Scan::S: return InputKey::S;
    case Scan::T: return InputKey::T;
    case Scan::U: return InputKey::U;
    case Scan::V: return InputKey::V;
    case Scan::W: return InputKey::W;
    case Scan::X: return InputKey::X;
    case Scan::Y: return InputKey::Y;
    case Scan::Z: return InputKey::Z;
    default: break;
    }

    using Key = sf::Keyboard::Key;
    if (event.code >= Key::Num0 && event.code <= Key::Num9) {
        return static_cast<InputKey>(
            static_cast<int>(InputKey::Num0) +
            (static_cast<int>(event.code) - static_cast<int>(Key::Num0)));
    }
    if (event.code >= Key::Numpad0 && event.code <= Key::Numpad9) {
        return static_cast<InputKey>(
            static_cast<int>(InputKey::Num0) +
            (static_cast<int>(event.code) - static_cast<int>(Key::Numpad0)));
    }
    if (event.code >= Key::F1 && event.code <= Key::F12) {
        return static_cast<InputKey>(
            static_cast<int>(InputKey::F1) +
            (static_cast<int>(event.code) - static_cast<int>(Key::F1)));
    }

    switch (event.code) {
    case Key::Up:        return InputKey::Up;
    case Key::Down:      return InputKey::Down;
    case Key::Left:      return InputKey::Left;
    case Key::Right:     return InputKey::Right;
    case Key::Space:     return InputKey::Space;
    case Key::Enter:     return InputKey::Enter;
    case Key::Escape:    return InputKey::Escape;
    case Key::Tab:       return InputKey::Tab;
    case Key::Backspace: return InputKey::Backspace;
    default:             return std::nullopt;
    }
}
