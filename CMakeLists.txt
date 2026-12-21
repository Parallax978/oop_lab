cmake_minimum_required(VERSION 3.28)
project(RoboGame CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

set(CORE_SOURCES
        src/abilities/AreaAttack.cpp
        src/abilities/RangedAttack.cpp
        src/abilities/Healing.cpp
        src/abilities/Teleportation.cpp
        src/statuses/Slowness.cpp
        src/statuses/Overload.cpp
        src/statuses/Burning.cpp
        src/statuses/Shield.cpp
        src/statuses/AttackBoost.cpp
        src/statuses/ItemPickupStatus.cpp
        src/core/Point.cpp
        src/core/Cell.cpp
        src/core/Field.cpp
        src/entities/Robot.cpp
        src/entities/RobotFactory.cpp
        src/inventory/Inventory.cpp
        src/inventory/HealthPack.cpp
        src/inventory/EnergyBattery.cpp
        src/inventory/AttackBooster.cpp
        src/game/Difficulty.cpp
        src/game/EnemyCreation.cpp
        src/levels/FixedLevelStrategy.cpp
        src/levels/RandomLevelGenerator.cpp
        src/levels/EndlessLevelStrategy.cpp
        src/input/KeyConfig.cpp
        src/input/CommandInputSystem.cpp
        src/persistence/SaveLoadSystem.cpp
)

add_library(RoboGameCore STATIC ${CORE_SOURCES})

target_include_directories(RoboGameCore PUBLIC
        src/inventory
        src/statuses
        src/abilities
        src/core
        src/entities
        src/game
        src/levels
        src/input
        src/persistence
)

include(FetchContent)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build dependencies as static libraries")
set(SFML_BUILD_AUDIO OFF CACHE BOOL "Build SFML audio" FORCE)
set(SFML_BUILD_NETWORK OFF CACHE BOOL "Build SFML networking" FORCE)
set(SFML_BUILD_EXAMPLES OFF CACHE BOOL "Build SFML examples" FORCE)
set(SFML_BUILD_TEST_SUITE OFF CACHE BOOL "Build SFML tests" FORCE)
FetchContent_Declare(SFML
    GIT_REPOSITORY https://github.com/SFML/SFML.git
    GIT_TAG 3.1.0
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(SFML)

add_executable(RoboGame
    src/main.cpp
    src/visualization/VisualConfig.cpp
    src/visualization/StandardVisualStyle.cpp
    src/visualization/ConfigurableVisualStyle.cpp
    src/app/WindowHost.cpp
    src/app/SfmlKeyAdapter.cpp
)
target_include_directories(RoboGame PRIVATE
    src/visualization
    src/app
)
target_link_libraries(RoboGame PRIVATE RoboGameCore SFML::Graphics)

add_custom_command(TARGET RoboGame POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/config $<TARGET_FILE_DIR:RoboGame>/config
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/data $<TARGET_FILE_DIR:RoboGame>/data
)

if (WIN32)
    set_target_properties(RoboGame PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_libraries(RoboGame PRIVATE SFML::Main)
endif()
