#pragma once

#include <SFML/Graphics/RenderTarget.hpp>
#include <SFML/Graphics/RenderWindow.hpp>
#include <string>
#include <vector>
#include "InputKey.h"

class WindowHost {
public:
    explicit WindowHost(unsigned width = 1100, unsigned height = 760,
                        const std::string& title = "RoboGame");

    bool isOpen() const;
    void close();
    std::vector<InputKey> pollKeys();
    sf::RenderTarget& getRenderTarget();
    void display();

private:
    void resize(sf::Vector2u size);

    sf::RenderWindow window_;
};
