#pragma once

#include <SFML/Window/Event.hpp>
#include <optional>
#include "InputKey.h"

std::optional<InputKey> mapSfmlKey(const sf::Event::KeyPressed& event);
