/**
 * NetStack Game State Management
 *
 * Provides clear separation between menu, singleplayer, and multiplayer states
 *
 * Copyright (c) 2024 NetStack Contributors
 * Licensed under the MIT License
 */

#ifndef GAMESTATE_H
#define GAMESTATE_H

#include "raylib.h"

typedef enum {
    GAME_STATE_MENU = 0,        // In main menu
    GAME_STATE_CONNECTING,      // Connecting to server
    GAME_STATE_SANDBOX,         // In the physics sandbox (always multiplayer)
} GameState;

typedef struct {
    GameState currentState;
    GameState previousState;
} GameStateManager;

// Global game state instance
extern GameStateManager g_gameState;

// Initialize game state system
void GameState_Init(void);

// Set current game state
void GameState_Set(GameState newState);

// Get current game state
GameState GameState_Get(void);

// Get previous game state
GameState GameState_GetPrevious(void);

// Check if in sandbox (playing)
bool GameState_IsInSandbox(void);

// Check if networking is active
bool GameState_IsNetworkingActive(void);

// Get state name (for debugging)
const char* GameState_GetName(GameState state);

#endif // GAMESTATE_H
