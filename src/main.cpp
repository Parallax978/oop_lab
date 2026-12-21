#include <exception>
#include <iostream>
#include "Application.h"
#include "ConfigurableVisualStyle.h"
#include "StandardVisualStyle.h"

// Visual style selection via template parameter:
//   StandardVisualStyle     - built-in graphical rendering
//   ConfigurableVisualStyle - symbols and RGB colors loaded from config/visual.txt
using SelectedVisualStyle = ConfigurableVisualStyle;

int main() {
    try {
        Application<SelectedVisualStyle> app(
            "config/controls.txt",
            "config/visual.txt",
            "data/levels.txt",
            "saves/save1.txt");
        app.run();
    } catch (const std::exception& error) {
        std::cerr << "Cannot start RoboGame: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
