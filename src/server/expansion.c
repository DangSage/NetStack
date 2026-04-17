/**
 * Copyright (c) 2021-2026 Sirvoid
 *
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#include <stdio.h>
#include <math.h>
#include "expansion.h"
#include "world.h"
#include "chunk.h"
#include "config.h"
#include "worldgenerator.h"
#include "networkhandler.h"
#include "packet.h"

bool Expansion_IsChunkEdge(Vector3 blockPosInChunk) {
    return blockPosInChunk.x == 0 || blockPosInChunk.x == CHUNK_SIZE_X - 1 ||
           blockPosInChunk.y == 0 || blockPosInChunk.y == CHUNK_SIZE_Y - 1 ||
           blockPosInChunk.z == 0 || blockPosInChunk.z == CHUNK_SIZE_Z - 1;
}

Vector3 Expansion_GetNeighborChunkPos(Vector3 chunkPos, Vector3 blockPosInChunk) {
    Vector3 neighborPos = chunkPos;

    // Check each face and adjust neighbor position
    if (blockPosInChunk.x == 0) neighborPos.x -= 1;
    if (blockPosInChunk.x == CHUNK_SIZE_X - 1) neighborPos.x += 1;
    if (blockPosInChunk.y == 0) neighborPos.y -= 1;
    if (blockPosInChunk.y == CHUNK_SIZE_Y - 1) neighborPos.y += 1;
    if (blockPosInChunk.z == 0) neighborPos.z -= 1;
    if (blockPosInChunk.z == CHUNK_SIZE_Z - 1) neighborPos.z += 1;

    return neighborPos;
}

void Expansion_OnBlockPlaced(Vector3 blockPos, int blockID, Player* player) {

    // Calculate chunk position
    Vector3 chunkPos = (Vector3){
        floor(blockPos.x / CHUNK_SIZE_X),
        floor(blockPos.y / CHUNK_SIZE_Y),
        floor(blockPos.z / CHUNK_SIZE_Z)
    };

    // Calculate block position within chunk
    Vector3 blockPosInChunk = (Vector3){
        (int)floor(blockPos.x) - (int)(chunkPos.x * CHUNK_SIZE_X),
        (int)floor(blockPos.y) - (int)(chunkPos.y * CHUNK_SIZE_Y),
        (int)floor(blockPos.z) - (int)(chunkPos.z * CHUNK_SIZE_Z)
    };

    // Ensure positions are within bounds
    if (blockPosInChunk.x < 0) blockPosInChunk.x += CHUNK_SIZE_X;
    if (blockPosInChunk.y < 0) blockPosInChunk.y += CHUNK_SIZE_Y;
    if (blockPosInChunk.z < 0) blockPosInChunk.z += CHUNK_SIZE_Z;

    // Check if we're placing at a chunk edge
    if (!Expansion_IsChunkEdge(blockPosInChunk)) {
        return; // Not at edge, no expansion needed
    }

    // Get potential neighbor chunk position
    Vector3 newChunkPos = Expansion_GetNeighborChunkPos(chunkPos, blockPosInChunk);

    // Check if neighbor chunk already exists
    if (World_GetChunkAt(newChunkPos) != NULL) {
        return; // Chunk already exists
    }

    // Check world size limit
    if (serverConfig.world.worldSizeLimit > 0) {
        float distance = Vector3Distance(newChunkPos, serverConfig.world.startChunkPosition);
        if (distance > serverConfig.world.worldSizeLimit) {
            // Send message to player (if provided)
            if (player != NULL) {
                char msg[128];
                snprintf(msg, sizeof(msg), "Cannot expand beyond world limit (%d chunks from origin)",
                         serverConfig.world.worldSizeLimit);
                Network_Send(player, Packet_SendMessage(msg));
            }
            return;
        }
    }

    // Create new chunk
    Chunk* newChunk = World_AddChunk(newChunkPos);
    WorldGenerator_GenerateFromTemplate(newChunk, TEMPLATE_EMPTY);

    // Broadcast message about expansion
    char msg[128];
    snprintf(msg, sizeof(msg), "World expanded: new chunk at (%.0f, %.0f, %.0f)",
             newChunkPos.x, newChunkPos.y, newChunkPos.z);
    World_SendMessage(msg);
}
