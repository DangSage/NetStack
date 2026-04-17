/**
 * Copyright (c) 2021-2026 Sirvoid
 *
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#ifndef S_CONFIG_H
#define S_CONFIG_H

#include "raylib.h"
#include "raymath.h"

typedef enum {
    EXPANSION_AUTO,      // Automatically create chunks when building at edges
    EXPANSION_EXPLICIT   // Require chunk expander tool
} ChunkExpansionMode;

typedef struct {
    bool gravityEnabled;
    float gravityStrength;        // Default: -0.012
    float fallSpeedMax;           // Terminal velocity for falling blocks
    bool fluidSimulation;
    int fluidTickRate;            // Ticks between fluid updates
    bool explosionsEnabled;
    float explosionRadius;        // Default explosion radius
} PhysicsConfig;

typedef struct {
    Vector3 startChunkPosition;   // Default: (0,0,0)
    char startTemplate[32];       // "empty", "platform", "custom"
    ChunkExpansionMode expansionMode;
    int worldSizeLimit;           // Max chunks from origin (-1 = unlimited)
    bool saveChunksOnUnload;
    int seed;                     // World seed (0 = random)
} WorldConfig;

typedef struct {
    PhysicsConfig physics;
    WorldConfig world;
    int maxPlayers;
    int tickRate;                 // Server tick rate (default: 60)
} ServerConfig;

// Global server configuration
extern ServerConfig serverConfig;

// Initialize with default values
void Config_InitDefaults(void);

// Load configuration from Lua file
bool Config_LoadFromFile(const char* filename);

// Helper to convert string to expansion mode
ChunkExpansionMode Config_ParseExpansionMode(const char* str);

#endif
