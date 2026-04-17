/**
 * Server Commands System
 * Handles admin permissions and chat-based commands
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "raylib.h"
#include "commands.h"
#include "player.h"
#include "world.h"
#include "packet.h"
#include "networkhandler.h"
#include "../common/logger.h"
#include "worldgenerator.h"
#include "config.h"
#include "config.h"

#define MAX_ADMINS 32

// Admin list
static char* adminList[MAX_ADMINS];
static int adminCount = 0;

void Commands_Init(void) {
    adminCount = 0;
    for (int i = 0; i < MAX_ADMINS; i++) {
        adminList[i] = NULL;
    }
    Logger_Log("[COMMANDS] Command system initialized\n");
}

void Commands_GrantAdmin(const char* playerName) {
    // Check if already admin
    if (Commands_IsAdmin(playerName)) {
        Logger_Log(TextFormat("[COMMANDS] %s is already an admin\n", playerName));
        return;
    }

    if (adminCount >= MAX_ADMINS) {
        Logger_Log("[COMMANDS] Admin list is full\n");
        return;
    }

    adminList[adminCount] = MemAlloc(strlen(playerName) + 1);
    strcpy(adminList[adminCount], playerName);
    adminCount++;

    Logger_Log(TextFormat("[COMMANDS] Granted admin to: %s\n", playerName));
}

void Commands_RevokeAdmin(const char* playerName) {
    for (int i = 0; i < adminCount; i++) {
        if (adminList[i] != NULL && strcmp(adminList[i], playerName) == 0) {
            MemFree(adminList[i]);
            // Shift remaining admins down
            for (int j = i; j < adminCount - 1; j++) {
                adminList[j] = adminList[j + 1];
}
// test
            adminList[adminCount - 1] = NULL;
            adminCount--;
            Logger_Log(TextFormat("[COMMANDS] Revoked admin from: %s\n", playerName));
            return;
        }
    }
}

int Commands_IsAdmin(const char* playerName) {
    // Automatically grant admin to player named "Sudo" for testing
    if (playerName != NULL && strcmp(playerName, "Sudo") == 0) {
        return 1;
    }
    
    for (int i = 0; i < adminCount; i++) {
        if (adminList[i] != NULL && strcmp(adminList[i], playerName) == 0) {
            return 1;
        }
    }
    return 0;
}

static void SendMessageToPlayer(Player* player, const char* message) {
    Network_Send(player, Packet_SendMessage(message));
}

void Commands_SendHelp(Player* player) {
    SendMessageToPlayer(player, "=== Available Commands ===");
    SendMessageToPlayer(player, "/help - Show this help");
    SendMessageToPlayer(player, "/noclip - Toggle noclip mode");
    SendMessageToPlayer(player, "/genchunk - Generate chunk at your position");
    SendMessageToPlayer(player, "/testwater [x y z] - Count water blocks in chunk");
    SendMessageToPlayer(player, "/tp <x> <y> <z> - Teleport to coordinates");
    SendMessageToPlayer(player, "/physics - Toggle physics simulation");
    SendMessageToPlayer(player, "/gravity - Toggle gravity");
    SendMessageToPlayer(player, "/spawn [x y z] - Spawn dummy player entity");
    SendMessageToPlayer(player, "/admin <player> - Grant admin (console only)");

}

static void Command_Noclip(Player* player) {
    player->noclip = !player->noclip;
    const char* status = player->noclip ? "enabled" : "disabled";
    SendMessageToPlayer(player, TextFormat("Noclip %s", status));
    Logger_Log(TextFormat("[COMMANDS] %s toggled noclip: %s\n", player->name, status));
}

static void Command_GenChunk(Player* player, const char* args) {
    Vector3 chunkPos;
    
    if (args != NULL && strlen(args) > 0) {
        // Parse chunk coordinates from arguments
        int x, y, z;
        int parsed = sscanf(args, "%d %d %d", &x, &y, &z);
        if (parsed == 3) {
            chunkPos = (Vector3){ (float)x, (float)y, (float)z };
        } else {
            SendMessageToPlayer(player, "Usage: /genchunk [x y z] - chunk coordinates (integers)");
            return;
        }
    } else {
        // Get chunk position from player position
        chunkPos = (Vector3) {
            floor(player->position.x / 16.0f),
            floor(player->position.y / 16.0f),
            floor(player->position.z / 16.0f)
        };
    }

    // Check if chunk already exists
    Chunk* existingChunk = World_GetChunkAt(chunkPos);
    if (existingChunk != NULL) {
        // Chunk exists - regenerate with noise-based terrain
        WorldGenerator_GenerateFromNoise(existingChunk);
        World_SendChunkToNearbyPlayers(chunkPos);
        SendMessageToPlayer(player, TextFormat("Regenerated terrain in chunk at (%.0f,%.0f,%.0f)", chunkPos.x, chunkPos.y, chunkPos.z));
        Logger_Log(TextFormat("[COMMANDS] %s regenerated terrain in chunk at (%.0f,%.0f,%.0f)\n",
                              player->name, chunkPos.x, chunkPos.y, chunkPos.z));
    } else {
        // Create new chunk with noise-based terrain
        Chunk* newChunk = World_AddChunk(chunkPos);
        WorldGenerator_GenerateFromNoise(newChunk);
        World_SendChunkToNearbyPlayers(chunkPos);
        SendMessageToPlayer(player, TextFormat("Generated terrain chunk at (%.0f,%.0f,%.0f)", chunkPos.x, chunkPos.y, chunkPos.z));
        Logger_Log(TextFormat("[COMMANDS] %s generated terrain chunk at (%.0f,%.0f,%.0f)\n",
                              player->name, chunkPos.x, chunkPos.y, chunkPos.z));
    }
}

static void Command_TestWater(Player* player, const char* args) {
    Vector3 chunkPos;
    
    if (args != NULL && strlen(args) > 0) {
        int x, y, z;
        int parsed = sscanf(args, "%d %d %d", &x, &y, &z);
        if (parsed == 3) {
            chunkPos = (Vector3){ (float)x, (float)y, (float)z };
        } else {
            SendMessageToPlayer(player, "Usage: /testwater [x y z] - chunk coordinates (integers)");
            return;
        }
    } else {
        // Get chunk position from player position
        chunkPos = (Vector3) {
            floor(player->position.x / 16.0f),
            floor(player->position.y / 16.0f),
            floor(player->position.z / 16.0f)
        };
    }
    
    Chunk* chunk = World_GetChunkAt(chunkPos);
    if (chunk == NULL) {
        SendMessageToPlayer(player, TextFormat("Chunk at (%.0f,%.0f,%.0f) does not exist", chunkPos.x, chunkPos.y, chunkPos.z));
        return;
    }
    
    int waterCount = 0;
    for (int i = 0; i < CHUNK_SIZE; i++) {
        if (chunk->data[i] == 5) {
            Vector3 localPos = Chunk_IndexToPos(i);
            Vector3 worldPos = Vector3Add(localPos, chunk->blockPosition);
            Logger_Log(TextFormat("[TESTWATER] Water block at (%.0f,%.0f,%.0f) index %d", 
                worldPos.x, worldPos.y, worldPos.z, i));
            waterCount++;
        }
    }
    SendMessageToPlayer(player, TextFormat("Found %d water blocks in chunk (%.0f,%.0f,%.0f)", 
        waterCount, chunkPos.x, chunkPos.y, chunkPos.z));
    Logger_Log(TextFormat("[COMMANDS] %s tested water in chunk at (%.0f,%.0f,%.0f): %d water blocks\n",
        player->name, chunkPos.x, chunkPos.y, chunkPos.z, waterCount));
}

static void Command_Teleport(Player* player, const char* args) {
    float x, y, z;
    int parsed = sscanf(args, "%f %f %f", &x, &y, &z);

    if (parsed != 3) {
        SendMessageToPlayer(player, "Usage: /tp <x> <y> <z>");
        return;
    }

    Vector3 newPos = (Vector3) { x, y, z };
    Player_Teleport(player, newPos, world.entities[player->id].rotation);
    SendMessageToPlayer(player, TextFormat("Teleported to (%.1f, %.1f, %.1f)", x, y, z));
    Logger_Log(TextFormat("[COMMANDS] %s teleported to (%.1f,%.1f,%.1f)\n", player->name, x, y, z));
}

static void Command_Physics(Player* player) {
    serverConfig.physics.gravityEnabled = !serverConfig.physics.gravityEnabled;
    serverConfig.physics.fluidSimulation = !serverConfig.physics.fluidSimulation;
    serverConfig.physics.explosionsEnabled = !serverConfig.physics.explosionsEnabled;

    const char* status = serverConfig.physics.gravityEnabled ? "enabled" : "disabled";
    World_SendMessage(TextFormat("Physics %s by %s", status, player->name));
    Logger_Log(TextFormat("[COMMANDS] %s toggled physics: %s\n", player->name, status));
}

static void Command_Gravity(Player* player) {
    serverConfig.physics.gravityEnabled = !serverConfig.physics.gravityEnabled;
    const char* status = serverConfig.physics.gravityEnabled ? "enabled" : "disabled";
    World_SendMessage(TextFormat("Gravity %s by %s", status, player->name));
    Logger_Log(TextFormat("[COMMANDS] %s toggled gravity: %s\n", player->name, status));
}
static void Command_Spawn(Player* player, const char* args) {
    Vector3 spawnPos;
    
    if (args != NULL && strlen(args) > 0) {
        // Parse coordinates from arguments
        float x, y, z;
        int parsed = sscanf(args, "%f %f %f", &x, &y, &z);
        if (parsed == 3) {
            spawnPos = (Vector3){ x, y, z };
        } else {
            SendMessageToPlayer(player, "Usage: /spawn [x y z] - spawn dummy player at coordinates (defaults to your position)");
            return;
        }
    } else {
        // Default: spawn at player's position
        spawnPos = player->position;
    }
    
    // Find free entity ID (starting from WORLD_MAX_PLAYERS)
    int entityID = World_GetFreeEntityID();
    if (entityID == -1) {
        SendMessageToPlayer(player, "No free entity slots available");
        Logger_Log(TextFormat("[COMMANDS] %s tried to spawn dummy but no free entity slots\n", player->name));
        return;
    }
    
    // Create dummy player entity
    World_AddEntity(entityID, ENTITY_DUMMY_PLAYER, spawnPos);
    
    // Initialize velocity to zero (gravity will apply in physics tick)
    world.entities[entityID].velocity = (Vector3){0, 0, 0};
    world.entities[entityID].rotation = (Vector3){0, 0, 0};
    world.entities[entityID].lifetime = 0;
    
    SendMessageToPlayer(player, TextFormat("Spawned dummy player at (%.1f, %.1f, %.1f) with ID %d", 
                                          spawnPos.x, spawnPos.y, spawnPos.z, entityID));
    Logger_Log(TextFormat("[COMMANDS] %s spawned dummy player at (%.1f,%.1f,%.1f) ID %d\n", 
                          player->name, spawnPos.x, spawnPos.y, spawnPos.z, entityID));
}

int Commands_Process(Player* player, const char* message) {
    // Check if message starts with /
    if (message[0] != '/') {
        return 0; // Not a command
    }

    // Check admin permissions
    if (!Commands_IsAdmin(player->name)) {
        SendMessageToPlayer(player, "You don't have permission to use commands");
        Logger_Log(TextFormat("[COMMANDS] %s tried to use command without permission: %s\n",
                              player->name, message));
        return 1;
    }

    // Parse command and arguments
    char command[64] = {0};
    const char* args = NULL;

    // Find first space to separate command from args
    const char* spacePos = strchr(message + 1, ' ');
    if (spacePos != NULL) {
        int cmdLen = spacePos - (message + 1);
        if (cmdLen >= 64) cmdLen = 63;
        memcpy(command, message + 1, cmdLen);
        command[cmdLen] = 0;
        args = spacePos + 1;
    } else {
        strncpy(command, message + 1, 63);
    }

    // Process commands
    if (strcmp(command, "help") == 0) {
        Commands_SendHelp(player);
    }
    else if (strcmp(command, "noclip") == 0) {
        Command_Noclip(player);
    }
    else if (strcmp(command, "genchunk") == 0) {
        Command_GenChunk(player, args);
    }
    else if (strcmp(command, "testwater") == 0) {
        Command_TestWater(player, args);
    }
    else if (strcmp(command, "tp") == 0) {
        if (args != NULL) {
            Command_Teleport(player, args);
        } else {
            SendMessageToPlayer(player, "Usage: /tp <x> <y> <z>");
        }
    }
    else if (strcmp(command, "physics") == 0) {
        Command_Physics(player);
    }
    else if (strcmp(command, "gravity") == 0) {
        Command_Gravity(player);
    }
    else if (strcmp(command, "spawn") == 0) {
        Command_Spawn(player, args);
    }

    else {
        SendMessageToPlayer(player, TextFormat("Unknown command: /%s", command));
        SendMessageToPlayer(player, "Type /help for available commands");
    }

    return 1; // Was a command
}
