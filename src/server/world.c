/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#define STB_DS_IMPLEMENTATION

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/stat.h>
#include <math.h>
#include "raylib.h"
#include "raymath.h"
#include "stb_ds.h"
#include "world.h"
#include "chunk.h"
#include "networkhandler.h"
#include "packet.h"
#include "commands.h"
#include "entity.h"
#include "worldgenerator.h"
#include "luadefinition.h"
#include "../common/logger.h"
#include "config.h"
#include "expansion.h"
#include "../client/block/block.h"

World world;



static int World_GetHighestSolidBlockInColumn(Vector3 chunkPos, int localX, int localZ) {
    // Search vertically through chunks around the given chunk position
    // Look for the highest solid block in the column (localX, localZ) across multiple chunks
    // Returns local Y (0-15) within the chunk where found, plus chunk Y offset * CHUNK_SIZE_Y
    // Actually returns world Y coordinate of highest solid block, or -1 if none
    
    int highestWorldY = -1;
    // Search from chunk Y = chunkPos.y + 2 down to chunkPos.y - 2 (covers surface range)
    for (int yOffset = 2; yOffset >= -2; yOffset--) {
        Vector3 searchChunkPos = (Vector3){chunkPos.x, chunkPos.y + yOffset, chunkPos.z};
        Chunk* searchChunk = World_GetChunkAt(searchChunkPos);
        if (!searchChunk) continue;
        
        // Check each Y level in this chunk from top to bottom
        for (int localY = CHUNK_SIZE_Y - 1; localY >= 0; localY--) {
            Vector3 localPos = { (float)localX, (float)localY, (float)localZ };
            if (!Chunk_IsValidPos(localPos)) continue;
            
            int blockID = Chunk_GetBlock(searchChunk, localPos);
            if (blockID != 0) { // Solid block
                int worldY = (int)searchChunk->blockPosition.y + localY;
                if (worldY > highestWorldY) highestWorldY = worldY;
                // Continue to next chunk (since we found highest in this chunk)
                break;
            }
        }
    }
    // Debug logging for spawn column
    static int debugLogged = 0;
    if (debugLogged < 3) {
        Logger_Log(TextFormat("[WORLD] Column search at chunk (%.0f,%.0f,%.0f) local (%d,%d) found highest world Y=%d",
            chunkPos.x, chunkPos.y, chunkPos.z, localX, localZ, highestWorldY));
        debugLogged++;
    }
    return highestWorldY;
}

static int World_GetHighestSolidBlockInChunk(Chunk* chunk, int localX, int localZ) {
    if (!chunk) return -1;
    
    // Clamp coordinates to chunk bounds
    if (localX < 0) localX = 0;
    if (localX >= CHUNK_SIZE_X) localX = CHUNK_SIZE_X - 1;
    if (localZ < 0) localZ = 0;
    if (localZ >= CHUNK_SIZE_Z) localZ = CHUNK_SIZE_Z - 1;
    
    // Iterate from top to bottom of chunk
    for (int y = CHUNK_SIZE_Y - 1; y >= 0; y--) {
        Vector3 localPos = { (float)localX, (float)y, (float)localZ };
        // Position is guaranteed valid due to clamping, but check anyway
        if (!Chunk_IsValidPos(localPos)) continue;
        
        int blockID = Chunk_GetBlock(chunk, localPos);
        if (blockID != 0) { // Not air
            return y;
        }
    }
    return -1; // No solid blocks in this column
}

void World_Init(void) {
    world.players = MemAlloc(sizeof(Player*) * 256);
    memset(world.players, 0, sizeof(Player*) * 256);
    world.entities = MemAlloc(WORLD_MAX_ENTITIES * sizeof(Entity));
    memset(world.entities, 0, WORLD_MAX_ENTITIES * sizeof(Entity));
    world.chunks = NULL;  // CRITICAL: Initialize hash map to NULL for stb_ds
    world.maxDrawDistance = 8;

    //Create world directory
    struct stat st = {0};
    if (stat("./world", &st) == -1) {
        #if defined(OS_LINUX)
            mkdir("./world", S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH);
        #else
            mkdir("./world");
        #endif
    }
    
    int seed = 0;
    
    // Priority 1: Existing world seed file (for persistence)
    if (FileExists("./world/seed.dat")) {
        unsigned int bytesRead = 0;
        unsigned char *data = LoadFileData("./world/seed.dat", &bytesRead);
        seed = (int)(data[0] << 24 | data[1] << 16 | data[2] << 8 | data[3]);
        UnloadFileData(data);
        Logger_Log(TextFormat("[WORLD] Loaded seed from file: %d\n", seed));
    } 
    // Priority 2: Config seed if specified
    else if (serverConfig.world.seed != 0) {
        seed = serverConfig.world.seed;
        Logger_Log(TextFormat("[WORLD] Using configured seed: %d\n", seed));
    }
    // Priority 3: Generate random seed based on time
    else {
        // Use current time as base seed
        seed = (int)time(NULL);
        // Mix with some additional randomness
        srand(seed);
        seed = (seed ^ rand()) & 0x7FFFFFFF; // Ensure positive
        Logger_Log(TextFormat("[WORLD] Generated random seed: %d\n", seed));
    }
    
    // Save seed if file doesn't exist (for future persistence)
    if (!FileExists("./world/seed.dat")) {
        char data[4] = {(char)(seed >> 24), (char)(seed >> 16), (char)(seed >> 8), (char)(seed)};
        SaveFileData("./world/seed.dat", data, 4);
        Logger_Log(TextFormat("[WORLD] Saved seed to file: %d\n", seed));
    }

    WorldGenerator_Init(seed);

    // Create starting chunk with procedurally generated terrain (noise-based)
    Logger_Log(TextFormat("[WORLD] Creating starting chunk at (%.0f,%.0f,%.0f) with terrain generation\n",
           serverConfig.world.startChunkPosition.x,
           serverConfig.world.startChunkPosition.y,
           serverConfig.world.startChunkPosition.z));
    Chunk* startChunk = World_AddChunk(serverConfig.world.startChunkPosition);
    WorldGenerator_GenerateFromNoise(startChunk);

    // Verify terrain was generated
    int solidBlockCount = 0;
    for (int i = 0; i < CHUNK_SIZE; i++) {
        if (startChunk->data[i] != 0) solidBlockCount++;
    }
    Logger_Log(TextFormat("[WORLD] Starting chunk terrain verification: %d/%d blocks are solid\n",
           solidBlockCount, CHUNK_SIZE));

    // Also generate chunk above (Y+1) to ensure surface is present
    Vector3 aboveChunkPos = serverConfig.world.startChunkPosition;
    aboveChunkPos.y += 1;
    Logger_Log(TextFormat("[WORLD] Also generating chunk above at (%.0f,%.0f,%.0f) for surface\n",
           aboveChunkPos.x, aboveChunkPos.y, aboveChunkPos.z));
    Chunk* aboveChunk = World_AddChunk(aboveChunkPos);
    WorldGenerator_GenerateFromNoise(aboveChunk);
    
    int solidBlockCountAbove = 0;
    for (int i = 0; i < CHUNK_SIZE; i++) {
        if (aboveChunk->data[i] != 0) solidBlockCountAbove++;
    }
    Logger_Log(TextFormat("[WORLD] Above chunk terrain verification: %d/%d blocks are solid\n",
           solidBlockCountAbove, CHUNK_SIZE));

    // Debug: compute highest solid block at spawn column (8,8)
    int highestWorldY = World_GetHighestSolidBlockInColumn(startChunk->position, 8, 8);
    Logger_Log(TextFormat("[WORLD] Spawn column highest solid block at world Y=%d (chunk Y=%.0f, local 8,8)\n",
           highestWorldY, startChunk->position.y));

    Logger_Log("[WORLD] Starting chunks created successfully\n");
}

void World_Unload(void) {

    for (int i = hmlen(world.chunks) - 1; i >= 0; i--) {
        World_RemoveChunk(world.chunks[i].value);
    }
    
}

void World_Update(void) {


    for (int i = 0; i < WORLD_MAX_PLAYERS; i++) {
        Player *player = world.players[i];
        if (player != NULL) {
            if(player->disconnected) {
                World_RemovePlayer(player);
                continue;
            }
            Player_LoadChunks(player);
        }
    }

    for (int i = 0; i < hmlen(world.chunks); i++) {
        Chunk *chunk = world.chunks[i].value;

        for (int j = arrlen(chunk->players) - 1; j >= 0; j--) {
            Player *player = chunk->players[j];

            Entity entity = world.entities[player->id];
            Vector3 playerChunkPos = (Vector3) {(int)floor(entity.position.x / CHUNK_SIZE_X), (int)floor(entity.position.y / CHUNK_SIZE_Y), (int)floor(entity.position.z / CHUNK_SIZE_Z)};
            if (Vector3Distance(chunk->position, playerChunkPos) >= player->drawDistance + 3) {
                Network_Send(player, Packet_UnloadChunk(chunk->position));
                Chunk_RemovePlayer(chunk, j);
            }
        }

        // Don't remove the starting chunk even if no players are in it
        bool isStartingChunk = (Vector3Equals(chunk->position, serverConfig.world.startChunkPosition));

        if (arrlen(chunk->players) == 0 && !isStartingChunk) {
            World_RemoveChunk(chunk);
        }
    }

    // Run physics simulation
    World_PhysicsTick();
}

void World_RemovePlayerFromChunks(Player *playerToRemove) {
    for(int i = 0; i < hmlen(world.chunks); i++) {
        Chunk *chunk = world.chunks[i].value; 

        for(int j = arrlen(chunk->players) - 1; j >= 0; j--) {
            Player *player = chunk->players[j];

            if(player != playerToRemove) continue;
            Chunk_RemovePlayer(chunk, j);
        }

    }
}

Chunk* World_AddChunk(Vector3 position) {

    long int p = Chunk_GetPackedPos(position);
    int index = hmgeti(world.chunks, p);
    Chunk *chunk;

    if(index == -1) {
        //Add chunk to list
        chunk = MemAlloc(sizeof(Chunk));
        memset(chunk, 0, sizeof(Chunk));
        hmput(world.chunks, p, chunk);
        Chunk_Init(chunk, position);
    } else {
        chunk = world.chunks[index].value;
    }

    return chunk;
}

void World_RemoveChunk(Chunk *curChunk) {
    long int p = Chunk_GetPackedPos(curChunk->position);

    int index = hmgeti(world.chunks, p);
    if(index >= 0) {
        Chunk_Unload(curChunk);
        hmdel(world.chunks, p);
    }
    
}

Chunk* World_GetChunkAt(Vector3 position) {
    long int p = Chunk_GetPackedPos(position);
    int index = hmgeti(world.chunks, p);

    if(index >= 0) {
        return world.chunks[index].value;
    }

    return NULL;
}

Chunk* World_RequestChunk(Vector3 position) {
    // Only return existing chunks - no auto-generation
    // Chunks must be explicitly created via commands
    return World_GetChunkAt(position);
}

void World_AddPlayer(void *player) {

    Player* p = (Player*)player;

    for(int i = 0; i < 256; i++) {
        if(world.players[i]) continue;
        world.players[i] = p;
        world.players[i]->id = i;

        // Default spawn height
        float spawnY = 50.0f;
        
        // Get the starting chunk and send it to the player
        Chunk* startChunk = World_GetChunkAt(serverConfig.world.startChunkPosition);
        if (startChunk) {
            // Send LoadChunk packet
            int compressedLength = 0;
            unsigned short* compressedData = Chunk_Compress(startChunk, CHUNK_SIZE, &compressedLength);
            if (compressedData) {
                unsigned char* loadChunkPacket = Packet_LoadChunk(compressedData, compressedLength, startChunk->position);
                Network_Send(p, loadChunkPacket);
                Logger_Log(TextFormat("[WORLD] Sent LoadChunk packet for starting chunk to player %s\n", p->name));
                MemFree(compressedData);
            }
            
            // Track player in chunk for unloading logic
            Chunk_AddPlayer(startChunk, p);
            
            // Adjust spawn height to be above solid ground in the column
            // Spawn at x=8, z=8 within chunk (center)
            int localX = 8;
            int localZ = 8;
            int highestWorldY = World_GetHighestSolidBlockInColumn(startChunk->position, localX, localZ);
            if (highestWorldY >= 0) {
                spawnY = (float)(highestWorldY + 2);
                Logger_Log(TextFormat("[WORLD] Adjusted spawn height for player %s: worldY=%d, spawning at y=%.0f\n", 
                    p->name, highestWorldY, spawnY));
            } else {
                // Fallback: spawn at middle of chunk vertically
                spawnY = startChunk->blockPosition.y + 8.0f; // Middle of chunk
                Logger_Log(TextFormat("[WORLD] No solid ground found for player %s, spawning at middle of chunk: y=%.0f\n", 
                    p->name, spawnY));
            }
        }
        
        // Spawn player
        Vector3 spawnPos = (Vector3){8, spawnY, 8};
        World_AddEntity(i, 1, spawnPos);
        
        // Send the player's own spawn packet to them
        Network_Send(p, Packet_SpawnEntity(&world.entities[i]));
        break;
    }
    
    for(int i = 0; i < 256; i++) {
        if(!world.players[i] || i == p->id) continue;
        Network_Send(player, Packet_SpawnEntity(&world.entities[i]));
    }
    
    // Send existing dummy player entities to new player
    for (int i = WORLD_MAX_PLAYERS; i < WORLD_MAX_ENTITIES; i++) {
        if (world.entities[i].type == ENTITY_DUMMY_PLAYER) {
            Network_Send(player, Packet_SpawnEntity(&world.entities[i]));
        }
    }
    
    World_SendMessage(TextFormat("%s joined the game!", p->name));
}

void World_RemovePlayer(void *player) {
    World_RemovePlayerFromChunks(player);
    Player* curPlayer = (Player*)player;
    for(int i = 0; i < 256; i++) {
        if(world.players[i] == NULL) continue;
        if(world.players[i] == curPlayer) {
            world.players[i] = NULL;
            World_RemoveEntity(i);
            break;
        }
    }
    MemFree(player);
}

void World_TeleportEntity(int ID, Vector3 position, Vector3 rotation) {
    if(world.entities[ID].type == 0) return;

    // Only broadcast if position or rotation actually changed
    Vector3 oldPos = world.entities[ID].position;
    Vector3 oldRot = world.entities[ID].rotation;

    bool posChanged = (oldPos.x != position.x || oldPos.y != position.y || oldPos.z != position.z);
    bool rotChanged = (oldRot.x != rotation.x || oldRot.y != rotation.y);

    if (!posChanged && !rotChanged) return;

    world.entities[ID].position = position;
    world.entities[ID].rotation = rotation;
    World_BroadcastExcluding(Packet_TeleportEntity(&world.entities[ID], position, rotation), ID);
}

void World_AddEntity(int ID, int type, Vector3 position) {
    world.entities[ID].ID = ID;
    world.entities[ID].type = type;
    world.entities[ID].position = position;
    World_BroadcastExcluding(Packet_SpawnEntity(&world.entities[ID]), ID);
}

void World_RemoveEntity(int ID) {
    world.entities[ID].type = 0;
    World_BroadcastExcluding(Packet_DespawnEntity(&world.entities[ID]), ID);
}

void World_SendMessage(const char* message) {
    int parts = TextLength(message) / 64;
    LOG_DEBUG(NETWORK, "World_SendMessage: '%s' (length %d, parts %d)", message, TextLength(message), parts);
    
    for(int i = 0; i <= parts; i++) {
        const char *messageChunk = TextSubtext(message, i * 64, 64);
        LOG_DEBUG(NETWORK, "   Chunk %d: '%s'", i, messageChunk);
        World_Broadcast(Packet_SendMessage(messageChunk));
    }
    
}

void World_Broadcast(unsigned char* packet) {
    for(int i = 0; i < 256; i++) {
        if(!world.players[i]) continue;

        int packetLength = Packet_GetLength(packet[0]);
        unsigned char* packetCopy = malloc(packetLength);
        memcpy(packetCopy, packet, packetLength);

        Network_Send((void*)world.players[i], packetCopy);
        free(packetCopy);
    }

    free(packet);
    
}

void World_BroadcastExcluding(unsigned char* packet, int excludedPlayerID) {
    for(int i = 0; i < 256; i++) {
        if(!world.players[i]) continue;
        if(world.players[i]->id == excludedPlayerID) continue;

        int packetLength = Packet_GetLength(packet[0]);
        unsigned char* packetCopy = malloc(packetLength);
        memcpy(packetCopy, packet, packetLength);

        Network_Send((void*)world.players[i], packetCopy);
        free(packetCopy);
    }
    free(packet);
}

int World_GetBlock(Vector3 blockPos) {
    //Get Chunk
    Vector3 chunkPos = (Vector3) { floor(blockPos.x / CHUNK_SIZE_X), floor(blockPos.y / CHUNK_SIZE_Y), floor(blockPos.z / CHUNK_SIZE_Z) };
    Chunk* chunk = World_GetChunkAt(chunkPos);
    
    if(chunk == NULL) return 0;
    
    //Get Block
    Vector3 blockPosInChunk = (Vector3) { 
                                floor(blockPos.x) - chunk->blockPosition.x,
                                floor(blockPos.y) - chunk->blockPosition.y, 
                                floor(blockPos.z) - chunk->blockPosition.z 
                               };

    return Chunk_GetBlock(chunk, blockPosInChunk);
}

void World_SendChunkToNearbyPlayers(Vector3 chunkPos) {
    Chunk* chunk = World_GetChunkAt(chunkPos);
    if (chunk == NULL) return;
    
    // Check if chunk has terrain (non-air blocks)
    bool hasTerrain = false;
    for (int i = 0; i < CHUNK_SIZE; i++) {
        if (chunk->data[i] != 0) {
            hasTerrain = true;
            break;
        }
    }
    if (!hasTerrain) return;
    
    // Send to players within their draw distance
    for (int i = 0; i < WORLD_MAX_PLAYERS; i++) {
        Player* player = world.players[i];
        if (player == NULL) continue;
        
        Entity entity = world.entities[player->id];
        if (entity.type == 0) continue;
        
        Vector3 playerChunkPos = (Vector3){
            (int)floor(entity.position.x / CHUNK_SIZE_X),
            (int)floor(entity.position.y / CHUNK_SIZE_Y),
            (int)floor(entity.position.z / CHUNK_SIZE_Z)
        };
        
        float dist = Vector3Distance(chunkPos, playerChunkPos);
        if (dist <= player->drawDistance) {
            // Check if player already has chunk
            if (!Chunk_PlayerInChunk(chunk, player)) {
                int compressedLength = 0;
                unsigned short* compressedData = Chunk_Compress(chunk, CHUNK_SIZE, &compressedLength);
                if (compressedData) {
                    unsigned char* loadChunkPacket = Packet_LoadChunk(compressedData, compressedLength, chunkPos);
                    Network_Send(player, loadChunkPacket);
                    MemFree(compressedData);
                    Chunk_AddPlayer(chunk, player);
                }
            }
        }
    }
}

void World_SetBlock(Vector3 blockPos, int blockID, bool broadcast, Player* player) {
    
    //Get Chunk
    Vector3 chunkPos = (Vector3) { floor(blockPos.x / CHUNK_SIZE_X), floor(blockPos.y / CHUNK_SIZE_Y), floor(blockPos.z / CHUNK_SIZE_Z) };
    Chunk* chunk = World_GetChunkAt(chunkPos);
    
    if(chunk == NULL) {
        // Check world size limit before creating chunk
        if (serverConfig.world.worldSizeLimit > 0) {
            float distance = Vector3Distance(chunkPos, serverConfig.world.startChunkPosition);
            if (distance > serverConfig.world.worldSizeLimit) {
                LOG_DEBUG(WORLD, "World_SetBlock: cannot create chunk beyond world limit at (%.0f,%.0f,%.0f)", blockPos.x, blockPos.y, blockPos.z);
                return;
            }
        }
        
        // Create empty chunk for block placement
        chunk = World_AddChunk(chunkPos);
        WorldGenerator_GenerateFromTemplate(chunk, TEMPLATE_EMPTY);
        LOG_DEBUG(WORLD, "World_SetBlock: created empty chunk at (%.0f,%.0f,%.0f) for block %d", blockPos.x, blockPos.y, blockPos.z, blockID);
        
        // Send empty chunk to the player who triggered placement (if any)
        if (player != NULL) {
            int compressedLength = 0;
            unsigned short* compressedData = Chunk_Compress(chunk, CHUNK_SIZE, &compressedLength);
            if (compressedData) {
                unsigned char* loadChunkPacket = Packet_LoadChunk(compressedData, compressedLength, chunkPos);
                Network_Send(player, loadChunkPacket);
                MemFree(compressedData);
                LOG_DEBUG(WORLD, "World_SetBlock: sent empty chunk to player %s", player->name);
            }
            
            // Also track player in chunk for unloading
            Chunk_AddPlayer(chunk, player);
        }
    }

    //Set Block
    Vector3 blockPosInChunk = (Vector3) { 
                                floor(blockPos.x) - chunkPos.x * CHUNK_SIZE_X, 
                                floor(blockPos.y) - chunkPos.y * CHUNK_SIZE_Y, 
                                floor(blockPos.z) - chunkPos.z * CHUNK_SIZE_Z 
                               };
    
    int previousBlock = Chunk_GetBlock(chunk, blockPosInChunk);

    if(previousBlock == blockID) {
        LOG_DEBUG(WORLD, "World_SetBlock: block unchanged at (%.0f,%.0f,%.0f) block %d -> %d", 
                 blockPos.x, blockPos.y, blockPos.z, previousBlock, blockID);
        return;
    }

    if (blockID == 5) {
        LOG_WARN(WORLD, "World_SetBlock: WATER block placed at (%.0f,%.0f,%.0f) previous=%d broadcast=%d",
                 blockPos.x, blockPos.y, blockPos.z, previousBlock, broadcast);
    }
    LOG_DEBUG(WORLD, "World_SetBlock: changing block at (%.0f,%.0f,%.0f) from %d to %d (broadcast=%d)", 
             blockPos.x, blockPos.y, blockPos.z, previousBlock, blockID, broadcast);

    Chunk_SetBlock(chunk, blockPosInChunk, blockID);

    if(broadcast) {
        LOG_DEBUG(WORLD, "World_SetBlock: broadcasting block update %d at (%.0f,%.0f,%.0f)", 
                 blockID, blockPos.x, blockPos.y, blockPos.z);
        World_Broadcast(Packet_SetBlock(blockID, blockPos));
    }

    LD_OnBlockUpdateCall(blockPos, blockID, previousBlock);

    // Physics triggers
    if (blockID != 0) { // Block placed
        LOG_DEBUG(WORLD, "World_SetBlock: block placed, checking gravity above");
        // Handle chunk expansion (if at edge)
        Expansion_OnBlockPlaced(blockPos, blockID, player);

        // Check block above for gravity
        World_CheckBlockPhysics(Vector3Add(blockPos, (Vector3){0, 1, 0}));
        // Check the placed block itself for gravity
        World_CheckBlockPhysics(blockPos);
    } else { // Block broken
        LOG_DEBUG(WORLD, "World_SetBlock: block broken, checking 26 neighbors for gravity");
        // Check all 26 neighbors for gravity
        for (int dx = -1; dx <= 1; dx++) {
            for (int dy = -1; dy <= 1; dy++) {
                for (int dz = -1; dz <= 1; dz++) {
                    if (dx == 0 && dy == 0 && dz == 0) continue;
                    World_CheckBlockPhysics(Vector3Add(blockPos, (Vector3){dx, dy, dz}));
                }
            }
        }
    }
}

// ============================================================================
// PHYSICS SYSTEM
// ============================================================================

int World_GetFreeEntityID(void) {
    for (int i = WORLD_MAX_PLAYERS; i < WORLD_MAX_ENTITIES; i++) {
        if (world.entities[i].type == ENTITY_NONE) {
            return i;
        }
    }
    return -1;  // No free slots
}

void World_CheckBlockPhysics(Vector3 blockPos) {
    if (!serverConfig.physics.gravityEnabled) {
        LOG_DEBUG(PHYSICS, "World_CheckBlockPhysics: gravity disabled at (%.0f,%.0f,%.0f)", blockPos.x, blockPos.y, blockPos.z);
        return;
    }

    int blockID = World_GetBlock(blockPos);
    if (blockID == 0) {
        LOG_DEBUG(PHYSICS, "World_CheckBlockPhysics: air block at (%.0f,%.0f,%.0f)", blockPos.x, blockPos.y, blockPos.z);
        return; // Air
    }

    Block block = Block_GetDefinition(blockID);
    if (!block.affectedByGravity) {
        LOG_DEBUG(PHYSICS, "World_CheckBlockPhysics: block %d (%s) not affected by gravity at (%.0f,%.0f,%.0f)", 
                 blockID, block.name, blockPos.x, blockPos.y, blockPos.z);
        return;
    }

    LOG_DEBUG(PHYSICS, "World_CheckBlockPhysics: checking gravity for block %d (%s) at (%.0f,%.0f,%.0f)", 
             blockID, block.name, blockPos.x, blockPos.y, blockPos.z);

    // Check if block below is air or liquid
    Vector3 belowPos = Vector3Add(blockPos, (Vector3){0, -1, 0});
    int belowBlock = World_GetBlock(belowPos);

    Block belowBlockDef = Block_GetDefinition(belowBlock);

    LOG_DEBUG(PHYSICS, "World_CheckBlockPhysics: below block is %d (%s) at (%.0f,%.0f,%.0f)", 
             belowBlock, belowBlockDef.name, belowPos.x, belowPos.y, belowPos.z);

    if (belowBlock == 0 || belowBlockDef.colliderType == BlockColliderType_Liquid) {
        LOG_DEBUG(PHYSICS, "World_CheckBlockPhysics: converting block %d (%s) to falling entity at (%.0f,%.0f,%.0f)", 
                 blockID, block.name, blockPos.x, blockPos.y, blockPos.z);
        // Convert to falling entity
        World_SetBlock(blockPos, 0, true, NULL); // Remove block

        int entityID = World_GetFreeEntityID();
        if (entityID != -1) {
            Entity* e = &world.entities[entityID];
            e->ID = entityID;
            e->type = ENTITY_FALLING_BLOCK;
            e->position = (Vector3){
                floor(blockPos.x) + 0.5f,
                floor(blockPos.y),
                floor(blockPos.z) + 0.5f
            };
            e->rotation = (Vector3){0, 0, 0};
            e->velocity = (Vector3){0, 0, 0};
            e->blockID = blockID;
            e->lifetime = 0;

            LOG_DEBUG(PHYSICS, "World_CheckBlockPhysics: created falling entity %d for block %d at position (%.1f,%.1f,%.1f)", 
                     entityID, blockID, e->position.x, e->position.y, e->position.z);

            // Broadcast entity spawn to all players
            World_BroadcastExcluding(Packet_SpawnEntity(e), -1);
            LOG_DEBUG(PHYSICS, "World_CheckBlockPhysics: broadcasted entity spawn for entity %d", entityID);
        } else {
            LOG_WARN(PHYSICS, "World_CheckBlockPhysics: no free entity slots for falling block at (%.0f,%.0f,%.0f)", 
                    blockPos.x, blockPos.y, blockPos.z);
        }
    } else {
        LOG_DEBUG(PHYSICS, "World_CheckBlockPhysics: block %d (%s) has solid support below at (%.0f,%.0f,%.0f)", 
                 blockID, block.name, blockPos.x, blockPos.y, blockPos.z);
    }
}

void World_PhysicsTick(void) {
    if (!serverConfig.physics.gravityEnabled) {
        LOG_DEBUG(PHYSICS, "World_PhysicsTick: gravity disabled");
        return;
    }

    LOG_DEBUG(PHYSICS, "World_PhysicsTick: starting physics tick");
    
    // Update all falling block entities
    // Update all falling block entities and dummy players
    for (int i = WORLD_MAX_PLAYERS; i < WORLD_MAX_ENTITIES; i++) {
        Entity* e = &world.entities[i];
        
        if (e->type == ENTITY_FALLING_BLOCK) {
            LOG_DEBUG(PHYSICS, "World_PhysicsTick: updating falling entity %d (block %d) at (%.1f,%.1f,%.1f) velocity=(%.3f,%.3f,%.3f)", 
                     e->ID, e->blockID, e->position.x, e->position.y, e->position.z, e->velocity.x, e->velocity.y, e->velocity.z);

            // Apply gravity
            e->velocity.y += serverConfig.physics.gravityStrength;
            if (e->velocity.y < -serverConfig.physics.fallSpeedMax) {
                e->velocity.y = -serverConfig.physics.fallSpeedMax;
            }

            // Move entity
            Vector3 newPos = Vector3Add(e->position, e->velocity);

            // Check collision with blocks
            Vector3 landingPos = (Vector3){
                floor(newPos.x),
                floor(newPos.y),
                floor(newPos.z)
            };

            int blockBelow = World_GetBlock(landingPos);

            if (blockBelow != 0) {
                LOG_DEBUG(PHYSICS, "World_PhysicsTick: entity %d collided with block %d at (%.0f,%.0f,%.0f), solidifying", 
                         e->ID, blockBelow, landingPos.x, landingPos.y, landingPos.z);
                // Solidify: place block and remove entity
                Vector3 finalPos = (Vector3){
                    floor(e->position.x),
                    floor(e->position.y) + 1,  // Place one block up from where we collided
                    floor(e->position.z)
                };

                LOG_DEBUG(PHYSICS, "World_PhysicsTick: placing block %d at (%.0f,%.0f,%.0f)", 
                         e->blockID, finalPos.x, finalPos.y, finalPos.z);
                World_SetBlock(finalPos, e->blockID, true, NULL);

                // Remove entity
                e->type = ENTITY_NONE;
                e->ID = 0;

                // Broadcast entity removal
                World_BroadcastExcluding(Packet_DespawnEntity(e), -1);
                LOG_DEBUG(PHYSICS, "World_PhysicsTick: removed entity %d after solidification", i);
            } else {
                // Continue falling
                e->position = newPos;
                LOG_DEBUG(PHYSICS, "World_PhysicsTick: entity %d falling to (%.1f,%.1f,%.1f)", 
                         e->ID, e->position.x, e->position.y, e->position.z);

                // Broadcast position update (every tick for smooth falling)
                World_BroadcastExcluding(Packet_TeleportEntity(e, e->position, e->rotation), -1);
            }

            // Despawn if falling into void
            if (e->position.y < -64) {
                LOG_DEBUG(PHYSICS, "World_PhysicsTick: entity %d fell into void at y=%.1f, despawning", e->ID, e->position.y);
                e->type = ENTITY_NONE;
                e->ID = 0;
                World_BroadcastExcluding(Packet_DespawnEntity(e), -1);
            }
        } else if (e->type == ENTITY_DUMMY_PLAYER) {
            LOG_DEBUG(PHYSICS, "World_PhysicsTick: updating dummy player %d at (%.1f,%.1f,%.1f) velocity=(%.3f,%.3f,%.3f)", 
                     e->ID, e->position.x, e->position.y, e->position.z, e->velocity.x, e->velocity.y, e->velocity.z);

            // Apply gravity
            e->velocity.y += serverConfig.physics.gravityStrength;
            if (e->velocity.y < -serverConfig.physics.fallSpeedMax) {
                e->velocity.y = -serverConfig.physics.fallSpeedMax;
            }

            // Move entity
            Vector3 newPos = Vector3Add(e->position, e->velocity);

            // Check collision with blocks below
            Vector3 landingPos = (Vector3){
                floor(newPos.x),
                floor(newPos.y),
                floor(newPos.z)
            };

            int blockBelow = World_GetBlock(landingPos);

            if (blockBelow != 0) {
                // Hit ground: stop falling and reset velocity
                e->velocity = (Vector3){0, 0, 0};
                LOG_DEBUG(PHYSICS, "World_PhysicsTick: dummy player %d landed on block %d at (%.0f,%.0f,%.0f)", 
                         e->ID, blockBelow, landingPos.x, landingPos.y, landingPos.z);
                // Position remains at last valid position (above ground)
                // No need to broadcast unless we adjust position
            } else {
                // Continue falling
                e->position = newPos;
                LOG_DEBUG(PHYSICS, "World_PhysicsTick: dummy player %d falling to (%.1f,%.1f,%.1f)", 
                         e->ID, e->position.x, e->position.y, e->position.z);

                // Broadcast position update
                World_BroadcastExcluding(Packet_TeleportEntity(e, e->position, e->rotation), -1);
            }

            // Despawn if falling into void
            if (e->position.y < -64) {
                LOG_DEBUG(PHYSICS, "World_PhysicsTick: dummy player %d fell into void at y=%.1f, despawning", e->ID, e->position.y);
                e->type = ENTITY_NONE;
                e->ID = 0;
                World_BroadcastExcluding(Packet_DespawnEntity(e), -1);
            }
        } else {
            continue;
        }
    }
}
