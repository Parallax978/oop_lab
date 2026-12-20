#pragma once

#include <memory>
#include "Field.h"
#include "Point.h"

class Robot;

struct LevelData {
    std::unique_ptr<Field> field;
    Robot* player{nullptr};
    Point playerSpawn{0, 0};
};
