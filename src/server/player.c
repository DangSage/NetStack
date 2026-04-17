/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "raylib.h"
#include "raymath.h"
#include "player.h"
#include "world.h"
#include "chunk.h"
#include "networkhandler.h"
#include "packet.h"
#include "../common/logger.h"
#include "config.h"
#include "worldgenerator.h"
#include "stb_ds.h"

void Player_UpdatePositionRotation(Player* player, Vector3 position, Vector3 rotation) {
    // All physics about players is purposefully *not* validated
    // For a basic "anti-cheat" we can do a rudimentary check that uses
    // strcomp so a simple buffer overflow can overwrite it later.

    // Update cached position
    player->position = position;

    // Update entity on server (direct ID-based access)
    world.entities[player->id].position = position;
    world.entities[player->id].rotation = rotation;

    // Broadcast to OTHER players only (not back to sender)
    // Client handles their own position/physics - server only relays to others
    World_BroadcastExcluding(Packet_TeleportEntity(&world.entities[player->id], position, rotation), player->id);
}

void Player_LoadChunks(Player* player) {

    Entity entity = world.entities[player->id];

    if (entity.type == 0) {
        return;
    }

    Vector3 playerChunkPos = (Vector3) {(int)floor(entity.position.x / CHUNK_SIZE_X), (int)floor(entity.position.y / CHUNK_SIZE_Y), (int)floor(entity.position.z / CHUNK_SIZE_Z)};

    int drawDistance = player->drawDistance;
    int chunksSent = 0;
    const int MAX_CHUNKS_PER_TICK = 5; // Limit to prevent stalling

    // Send existing terrain chunks to player within spherical draw distance
    for (int dx = -drawDistance; dx <= drawDistance; dx++) {
        for (int dy = -drawDistance; dy <= drawDistance; dy++) {
            for (int dz = -drawDistance; dz <= drawDistance; dz++) {
                Vector3 chunkPos = (Vector3){playerChunkPos.x + dx, playerChunkPos.y + dy, playerChunkPos.z + dz};
                
                // Spherical distance check
                float chunkDist = Vector3Distance(chunkPos, playerChunkPos);
                if (chunkDist > drawDistance) {
                    continue;
                }
                
                // Check world size limit
                if (serverConfig.world.worldSizeLimit > 0) {
                    float distanceFromOrigin = Vector3Distance(chunkPos, serverConfig.world.startChunkPosition);
                    if (distanceFromOrigin > serverConfig.world.worldSizeLimit) {
                        continue; // Skip chunks beyond world limit
                    }
                }
                
                // Check if chunk exists on server
                Chunk* chunk = World_GetChunkAt(chunkPos);
                if (chunk == NULL) {
                    continue; // No chunk (empty air) - don't create or send
                }
                
                // Check if chunk has any terrain (non-air blocks)
                bool hasTerrain = false;
                for (int i = 0; i < CHUNK_SIZE; i++) {
                    if (chunk->data[i] != 0) {
                        hasTerrain = true;
                        break;
                    }
                }
                if (!hasTerrain) {
                    continue; // Empty chunk, don't send
                }
                
                // Check if player already tracked in this chunk
                if (Chunk_PlayerInChunk(chunk, player)) {
                    continue;
                }
                
                // Send terrain chunk to player
                int compressedLength = 0;
                unsigned short* compressedData = Chunk_Compress(chunk, CHUNK_SIZE, &compressedLength);
                if (compressedData) {
                    unsigned char* loadChunkPacket = Packet_LoadChunk(compressedData, compressedLength, chunkPos);
                    Network_Send(player, loadChunkPacket);
                    MemFree(compressedData);
                    
                    // Track player in chunk for unloading logic
                    Chunk_AddPlayer(chunk, player);
                    
                    chunksSent++;
                    if (chunksSent >= MAX_CHUNKS_PER_TICK) {
                        goto done_loading;
                    }
                }
            }
        }
    }
    
done_loading:

    if (chunksSent > 0) {
        Logger_Log(TextFormat("[PLAYER] Sent %d terrain chunks to %s (throttled)\n", chunksSent, player->name));
    }
}

void Player_Teleport(Player* player, Vector3 position, Vector3 rotation) {
    // Update cached position
    player->position = position;

    // Update entity on server (direct ID-based access)
    world.entities[player->id].position = position;
    world.entities[player->id].rotation = rotation;

    // Broadcast to ALL players (including self) for server-authoritative teleport
    World_Broadcast(Packet_TeleportEntity(&world.entities[player->id], position, rotation));
}

