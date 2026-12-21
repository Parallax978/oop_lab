#include "WindowHost.h"

#include "SfmlKeyAdapter.h"

WindowHost::WindowHost(unsigned width, unsigned height, const std::string& title)
    : window_(sf::VideoMode({width, height}), title) {
    window_.setFramerateLimit(60);
    window_.setKeyRepeatEnabled(false);
    resize(window_.getSize());
}

bool WindowHost::isOpen() const {
    return window_.isOpen();
}

void WindowHost::close() {
    window_.close();
}

std::vector<InputKey> WindowHost::pollKeys() {
    std::vector<InputKey> keys;
    while (const auto event = window_.pollEvent()) {
        if (event->is<sf::Event::Closed>()) {
            window_.close();
            break;
        }
        if (const auto* resized = event->getIf<sf::Event::Resized>()) {
            resize(resized->size);
            continue;
        }
        if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
            if (auto mapped = mapSfmlKey(*key)) {
                keys.push_back(*mapped);
            }
        }
    }
    return keys;
}

sf::RenderTarget& WindowHost::getRenderTarget() {
    return window_;
}

void WindowHost::display() {
    window_.display();
}

void WindowHost::resize(sf::Vector2u size) {
    if (size.x == 0 || size.y == 0) return;
    sf::View view(sf::FloatRect({0.f, 0.f}, {1100.f, 760.f}));
    const float aspect = static_cast<float>(size.x) / static_cast<float>(size.y);
    const float desired = 1100.f / 760.f;
    if (aspect > desired) {
        const float width = desired / aspect;
        view.setViewport(sf::FloatRect({(1.f - width) / 2.f, 0.f}, {width, 1.f}));
    } else {
        const float height = aspect / desired;
        view.setViewport(sf::FloatRect({0.f, (1.f - height) / 2.f}, {1.f, height}));
    }
    window_.setView(view);
}
