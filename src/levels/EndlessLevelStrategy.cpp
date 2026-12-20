#include "EndlessLevelStrategy.h"

#include <utility>
#include "LevelStrategyConcept.h"

static_assert(LevelStrategyConcept<EndlessLevelStrategy>);

std::string_view EndlessLevelStrategy::getModeId() const {
    return "endless";
}

std::string EndlessLevelStrategy::getDisplayName() const {
    return "Endless Mode";
}

std::optional<int> EndlessLevelStrategy::getTotalLevels() const {
    return std::nullopt;
}

bool EndlessLevelStrategy::hasNextLevel(int) const {
    return true;
}

LevelData EndlessLevelStrategy::buildLevel(int levelNumber,
                                           std::unique_ptr<Robot> existingPlayer,
                                           const DifficultyConfig& difficulty) const {
    return generator_.generate(levelNumber, std::move(existingPlayer), difficulty);
}
