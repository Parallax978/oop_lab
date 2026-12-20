#pragma once

#include <memory>
#include <vector>
#include "Difficulty.h"
#include "LevelData.h"
#include "Point.h"

class Field;
class Robot;

class RandomLevelGenerator {
public:
    LevelData generate(int levelNumber,
                       std::unique_ptr<Robot> existingPlayer,
                       const DifficultyConfig& difficulty) const;

private:
    static std::vector<Point> computeReachableCells(const Field& field, Point start);
};
