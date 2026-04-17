/**
 * NetStack Game State Management - Implementation
 *
 * Copyright (c) 2024 NetStack Contributors
 * Licensed under the MIT License
 */

#include "gamestate.h"
#include <stdio.h>

// Global game state instance
GameStateManager g_gameState = {
    .currentState = GAME_STATE_MENU,
    .previousState = GAME_STATE_MENU,
};

void GameState_Init(void) {
    g_gameState.currentState = GAME_STATE_MENU;
    g_gameState.previousState = GAME_STATE_MENU;
    printf("[GAMESTATE] Initialized to MENU state\n");
}

void GameState_Set(GameState newState) {
    if (g_gameState.currentState != newState) {
        g_gameState.previousState = g_gameState.currentState;
        g_gameState.currentState = newState;

        printf("[GAMESTATE] State change: %s -> %s\n",
               GameState_GetName(g_gameState.previousState),
               GameState_GetName(newState));
    }
}

GameState GameState_Get(void) {
    return g_gameState.currentState;
}

GameState GameState_GetPrevious(void) {
    return g_gameState.previousState;
}

bool GameState_IsInSandbox(void) {
    return g_gameState.currentState == GAME_STATE_SANDBOX;
}

bool GameState_IsNetworkingActive(void) {
    // Networking is active in sandbox and while connecting
    return g_gameState.currentState == GAME_STATE_SANDBOX ||
           g_gameState.currentState == GAME_STATE_CONNECTING;
}

const char* GameState_GetName(GameState state) {
    switch (state) {
        case GAME_STATE_MENU:        return "MENU";
        case GAME_STATE_CONNECTING:  return "CONNECTING";
        case GAME_STATE_SANDBOX:     return "SANDBOX";
        default:                     return "UNKNOWN";
    }
}
