/**
 * Copyright (c) 2021-2026 Sirvoid
 *
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#ifndef S_EXPANSION_H
#define S_EXPANSION_H

#include "raylib.h"
#include "player.h"

// Check if a block position is at the edge of its chunk
bool Expansion_IsChunkEdge(Vector3 blockPosInChunk);

// Get the neighbor chunk position when building at an edge
Vector3 Expansion_GetNeighborChunkPos(Vector3 chunkPos, Vector3 blockPosInChunk);

// Called when a block is placed - handles automatic chunk expansion
void Expansion_OnBlockPlaced(Vector3 blockPos, int blockID, Player* player);

#endif
