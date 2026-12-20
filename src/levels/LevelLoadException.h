#pragma once

#include <stdexcept>
#include <string>

class LevelLoadException : public std::runtime_error {
public:
    explicit LevelLoadException(const std::string& message)
        : std::runtime_error(message) {}
};
