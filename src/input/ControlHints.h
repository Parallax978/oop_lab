#pragma once

#include <string>

struct ControlHints {
    std::string moveKeys{"W/A/S/D"};
    std::string endTurnKey{"Space"};
    std::string toggleStatusKey{"Q"};
    std::string inventoryKey{"I"};
    std::string confirmKey{"Enter"};
    std::string cancelKey{"Esc"};
    std::string saveKey{"F5"};
    std::string loadKey{"F9"};
    std::string menuKey{"M"};
    std::string slotKeys{"1-6"};
};
