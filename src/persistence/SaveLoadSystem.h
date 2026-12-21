#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include "GameSaveData.h"

struct SaveResult {
    bool success{false};
    std::string errorMessage;
};

struct LoadResult {
    bool success{false};
    std::optional<GameSaveData> data;
    std::string errorMessage;
};

class SaveLoadSystem {
public:
    static SaveResult save(const GameSaveData& data, const std::filesystem::path& path);
    static LoadResult load(const std::filesystem::path& path);
    static std::optional<std::string> validate(const GameSaveData& data);
};
