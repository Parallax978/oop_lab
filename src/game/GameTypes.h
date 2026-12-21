#pragma once

enum class GameState {
    InProgress,
    PlayerWon,
    PlayerLost
};

enum class GamePhase {
    SelectingStartingAbility,
    PlayerTurn,
    TargetingAbility,
    InventoryOpen,
    RankUpSelection,
    EnemyTurn,
    Finished
};
