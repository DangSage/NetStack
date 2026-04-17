/**
 * Copyright (c) 2021-2026 Sirvoid
 *
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#include "config.h"
#include "minilua.h"
#include "scripting/luaengine.h"
#include <stdio.h>
#include <string.h>
#include "../common/logger.h"

// Global server configuration instance
ServerConfig serverConfig;

void Config_InitDefaults(void) {
    // Physics defaults
    serverConfig.physics.gravityEnabled = true;
    serverConfig.physics.gravityStrength = -0.012f;
    serverConfig.physics.fallSpeedMax = 1.0f;
    serverConfig.physics.fluidSimulation = true;
    serverConfig.physics.fluidTickRate = 10;  // Every 10 ticks (6 times/sec at 60 TPS)
    serverConfig.physics.explosionsEnabled = true;
    serverConfig.physics.explosionRadius = 5.0f;

    // World defaults
    serverConfig.world.startChunkPosition = (Vector3){0, 1, 0}; // Chunk Y=4 corresponds to block Y=64-79 (surface level)
    strcpy(serverConfig.world.startTemplate, "platform");
    serverConfig.world.expansionMode = EXPANSION_AUTO;
    serverConfig.world.worldSizeLimit = 100;  // 100 chunks from origin
    serverConfig.world.saveChunksOnUnload = true;
    serverConfig.world.seed = 0;  // 0 = random seed

    // Server defaults
    serverConfig.maxPlayers = 32;
    serverConfig.tickRate = 60;
}

ChunkExpansionMode Config_ParseExpansionMode(const char* str) {
    if (strcmp(str, "explicit") == 0) {
        return EXPANSION_EXPLICIT;
    }
    return EXPANSION_AUTO;  // Default
}

bool Config_LoadFromFile(const char* filename) {
    extern lua_State *L;  // From luaengine.c

    if (L == NULL) {
        printf("[CONFIG] Error: Lua state not initialized\n");
        return false;
    }

    // Load and execute the config file
    int error = luaL_dofile(L, filename);
    if (error) {
        printf("[CONFIG] Error loading %s: %s\n", filename, lua_tostring(L, -1));
        lua_pop(L, 1);
        return false;
    }

    printf("[CONFIG] Loading configuration from %s\n", filename);

    // Get the global 'config' table
    if (Lua_GetGlobal("config") != LUA_TTABLE) {
        printf("[CONFIG] Warning: 'config' table not found, using defaults\n");
        return false;
    }

    // === Physics Configuration ===
    Lua_GetField("physics");
    if (lua_istable(L, -1)) {
        Lua_GetField("gravityEnabled");
        if (lua_isboolean(L, -1)) {
            serverConfig.physics.gravityEnabled = lua_toboolean(L, -1);
        }
        lua_pop(L, 1);

        Lua_GetField("gravityStrength");
        if (lua_isnumber(L, -1)) {
            serverConfig.physics.gravityStrength = Lua_GetNumber(-1);
        }
        lua_pop(L, 1);

        Lua_GetField("fallSpeedMax");
        if (lua_isnumber(L, -1)) {
            serverConfig.physics.fallSpeedMax = Lua_GetNumber(-1);
        }
        lua_pop(L, 1);

        Lua_GetField("fluidSimulation");
        if (lua_isboolean(L, -1)) {
            serverConfig.physics.fluidSimulation = lua_toboolean(L, -1);
        }
        lua_pop(L, 1);

        Lua_GetField("fluidTickRate");
        if (lua_isnumber(L, -1)) {
            serverConfig.physics.fluidTickRate = Lua_GetInt(-1);
        }
        lua_pop(L, 1);

        Lua_GetField("explosionsEnabled");
        if (lua_isboolean(L, -1)) {
            serverConfig.physics.explosionsEnabled = lua_toboolean(L, -1);
        }
        lua_pop(L, 1);

        Lua_GetField("explosionRadius");
        if (lua_isnumber(L, -1)) {
            serverConfig.physics.explosionRadius = Lua_GetNumber(-1);
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);  // Pop physics table

    // === World Configuration ===
    Lua_GetField("world");
    if (lua_istable(L, -1)) {
        // Force startChunkPosition to (0,4,0) for surface terrain regardless of config
        serverConfig.world.startChunkPosition = (Vector3){0, 4, 0};
        // Skip loading from config file (pop the startChunkPosition field if present)
        Lua_GetField("startChunkPosition");
        lua_pop(L, 1); // Pop whatever was there (nil or table)

        Lua_GetField("startTemplate");
        if (lua_isstring(L, -1)) {
            const char* template = Lua_GetString(-1);
            strncpy(serverConfig.world.startTemplate, template, sizeof(serverConfig.world.startTemplate) - 1);
        }
        lua_pop(L, 1);

        Lua_GetField("expansionMode");
        if (lua_isstring(L, -1)) {
            serverConfig.world.expansionMode = Config_ParseExpansionMode(Lua_GetString(-1));
        }
        lua_pop(L, 1);

        Lua_GetField("worldSizeLimit");
        if (lua_isnumber(L, -1)) {
            serverConfig.world.worldSizeLimit = Lua_GetInt(-1);
        }
        lua_pop(L, 1);

        Lua_GetField("saveChunksOnUnload");
        if (lua_isboolean(L, -1)) {
            serverConfig.world.saveChunksOnUnload = lua_toboolean(L, -1);
        }
        lua_pop(L, 1);

        Lua_GetField("seed");
        if (lua_isnumber(L, -1)) {
            serverConfig.world.seed = Lua_GetInt(-1);
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);  // Pop world table

    // === Server Configuration ===
    Lua_GetField("server");
    if (lua_istable(L, -1)) {
        Lua_GetField("maxPlayers");
        if (lua_isnumber(L, -1)) {
            serverConfig.maxPlayers = Lua_GetInt(-1);
        }
        lua_pop(L, 1);

        Lua_GetField("tickRate");
        if (lua_isnumber(L, -1)) {
            serverConfig.tickRate = Lua_GetInt(-1);
        }
        lua_pop(L, 1);
    }
    lua_pop(L, 1);  // Pop server table

    lua_pop(L, 1);  // Pop config table

    // Print loaded configuration
    printf("[CONFIG] Physics: gravity=%s (%.3f), fluids=%s, explosions=%s\n",
           serverConfig.physics.gravityEnabled ? "ON" : "OFF",
           serverConfig.physics.gravityStrength,
           serverConfig.physics.fluidSimulation ? "ON" : "OFF",
           serverConfig.physics.explosionsEnabled ? "ON" : "OFF");

    printf("[CONFIG] World: template=%s, expansion=%s, sizeLimit=%d, seed=%d\n",
           serverConfig.world.startTemplate,
           serverConfig.world.expansionMode == EXPANSION_AUTO ? "AUTO" : "EXPLICIT",
           serverConfig.world.worldSizeLimit,
           serverConfig.world.seed);

    printf("[CONFIG] Server: maxPlayers=%d, tickRate=%d\n",
           serverConfig.maxPlayers, serverConfig.tickRate);

    return true;
}
