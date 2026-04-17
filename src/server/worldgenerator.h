/**
 * Copyright (c) 2021-2026 Sirvoid
 *
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#ifndef S_WORLDGEN_H
#define S_WORLDGEN_H

#include "raylib.h"
#include "chunk.h"

// Chunk templates
typedef enum {
    TEMPLATE_EMPTY,           // All air
    TEMPLATE_FLAT_PLATFORM,   // Bottom layer stone, rest air
    TEMPLATE_GENERATED,       // Procedurally generated terrain
    TEMPLATE_CUSTOM           // Load from file (future)
} ChunkTemplate;

// Initialize world generator (legacy, now does nothing)
void WorldGenerator_Init(int worldSeed);

// Get template from name string
ChunkTemplate WorldGenerator_GetTemplateFromName(const char* name);

// Generate chunk from template
void WorldGenerator_GenerateFromTemplate(Chunk* chunk, ChunkTemplate template);

// Generate chunk using Perlin noise
void WorldGenerator_GenerateFromNoise(Chunk* chunk);

// Legacy function - now just calls template generator
int WorldGenerator_Generate(Chunk *chunk, Vector3 blockPos, int index);

#endif