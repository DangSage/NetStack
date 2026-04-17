/**
 * Server Commands System
 * Handles admin permissions and chat-based commands
 */

#ifndef S_COMMANDS_H
#define S_COMMANDS_H

#include "player.h"

// Initialize command system
void Commands_Init(void);

// Process a message as a potential command
// Returns 1 if it was a command, 0 if it's a normal message
int Commands_Process(Player* player, const char* message);

// Admin management
void Commands_GrantAdmin(const char* playerName);
void Commands_RevokeAdmin(const char* playerName);
int Commands_IsAdmin(const char* playerName);

// List available commands to a player
void Commands_SendHelp(Player* player);

#endif
