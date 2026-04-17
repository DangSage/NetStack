/**
 * Copyright (c) 2021-2026 Sirvoid
 *
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#define FNL_IMPL

#include <stdio.h>
#include <string.h>
#include <math.h>
#include "raylib.h"
#include "FastNoiseLite.h"
#include "worldgenerator.h"
#include "world.h"
#include "chunk.h"
#include "config.h"
#include "../common/logger.h"

#define SEA_LEVEL 0
#define BASE_SURFACE 64.0f
#define SURFACE_VARIATION 32.0f

static fnl_state heightNoise;
static fnl_state noise;
static fnl_state noiseCave;
static fnl_state offsetNoise;

static int genWorldSeed = 0;

#if defined(__clang__) || defined(__GNUC__)
__attribute__((no_sanitize("undefined")))
#endif
static int randFromPos(Vector3 pos, int seed) {
    return (((int)((pos.x) * 1135 + (pos.y) * 1307 + (pos.z) * 1479) % 2048) + seed * 1024 + genWorldSeed * 1024);
}

static Vector3 makeBranch(Chunk *chunk, Vector3 position, float thickness, float upwardness, float length, int seedValue) {
    
    int randN = randFromPos(position, 10 + seedValue);
    float angle = (randN % 360) * (PI / 180.0f);
    
    float dirX = cosf(angle) / upwardness;
    float dirZ = sinf(angle) / upwardness;
    
    int steps = length * 4;
    
    for(int i = 0; i < steps; i++) {
        for(int x = -thickness; x < thickness; x++) {
            for(int y = -thickness; y < thickness; y++) {
                for(int z = -thickness; z < thickness; z++) {

                    float distance = sqrt(pow(x, 2) + pow(y, 2) + pow(z, 2));
                    if(distance >= (thickness / (2 + (i / (steps / 1.5f))))) continue;

                    Vector3 v = (Vector3) { position.x + x, position.y + y, position.z + z};

                    if (v.y >= 0 && v.y < CHUNK_SIZE_Y * 16) {
                        Vector3 chunkPos = (Vector3) {
                            floor(v.x / CHUNK_SIZE_X),
                            floor(v.y / CHUNK_SIZE_Y),
                            floor(v.z / CHUNK_SIZE_Z)
                        };
                        Chunk* targetChunk = World_GetChunkAt(chunkPos);
                        if (targetChunk) {
                            Vector3 blockPosInChunk = (Vector3) {
                                (int)fmodf(v.x, CHUNK_SIZE_X),
                                (int)fmodf(v.y, CHUNK_SIZE_Y),
                                (int)fmodf(v.z, CHUNK_SIZE_Z)
                            };
                            if (blockPosInChunk.x < 0) blockPosInChunk.x += CHUNK_SIZE_X;
                            if (blockPosInChunk.y < 0) blockPosInChunk.y += CHUNK_SIZE_Y;
                            if (blockPosInChunk.z < 0) blockPosInChunk.z += CHUNK_SIZE_Z;
                            int idx = blockPosInChunk.z * CHUNK_SIZE_XZ + blockPosInChunk.y * CHUNK_SIZE_X + blockPosInChunk.x;
                            if (idx >= 0 && idx < CHUNK_SIZE) {
                                targetChunk->data[idx] = 10;
                            }
                        }
                    }
                }
            }
        }
        
        position.x += dirX;
        position.z += dirZ;
        position.y += 0.25f;
    }
    
    return position;
}

static void makeLeaves(Chunk *chunk, Vector3 position, float thickness) {
    for(int x = -thickness; x < thickness; x++) {
        for(int y = -thickness; y < thickness; y++) {
            for(int z = -thickness; z < thickness; z++) {

                float distance = sqrt(pow(x, 2) + pow(y, 2) + pow(z, 2));
                if(distance >= (thickness / 2)) continue;

                Vector3 v = (Vector3) { position.x + x, position.y + y, position.z + z};

                if (v.y >= 0 && v.y < CHUNK_SIZE_Y * 16) {
                    Vector3 chunkPos = (Vector3) {
                        floor(v.x / CHUNK_SIZE_X),
                        floor(v.y / CHUNK_SIZE_Y),
                        floor(v.z / CHUNK_SIZE_Z)
                    };
                    Chunk* targetChunk = World_GetChunkAt(chunkPos);
                    if (targetChunk) {
                        Vector3 blockPosInChunk = (Vector3) {
                            (int)fmodf(v.x, CHUNK_SIZE_X),
                            (int)fmodf(v.y, CHUNK_SIZE_Y),
                            (int)fmodf(v.z, CHUNK_SIZE_Z)
                        };
                        if (blockPosInChunk.x < 0) blockPosInChunk.x += CHUNK_SIZE_X;
                        if (blockPosInChunk.y < 0) blockPosInChunk.y += CHUNK_SIZE_Y;
                        if (blockPosInChunk.z < 0) blockPosInChunk.z += CHUNK_SIZE_Z;
                        int idx = blockPosInChunk.z * CHUNK_SIZE_XZ + blockPosInChunk.y * CHUNK_SIZE_X + blockPosInChunk.x;
                        if (idx >= 0 && idx < CHUNK_SIZE) {
                            targetChunk->data[idx] = 11;
                        }
                    }
                }
            }
        }
    }
}

static void makeTree(Chunk *chunk, Vector3 pos) {
    Vector3 top = makeBranch(chunk, pos, 5, 16, 8 + (randFromPos(pos, 1) % 3), 10);
    
    for(int i = 0; i < 4 + randFromPos(pos, 2) % 2; i++) {
        Vector3 top2 = makeBranch(chunk, top, 3, 4, 5 + (randFromPos(pos, 3 * i) % 2), i);
        makeLeaves(chunk, top2, 9 + (randFromPos(pos, 4 * i) % 3));
    }
}

static int getHeightMapPoint(Vector3 pos) {
    // Infinite terrain across all Y levels
    // Surface height varies with X,Z using 2D noise
    
    float biomeElevation = (fnlGetNoise2D(&heightNoise, pos.x * 0.05f, pos.z * 0.05f) + 1.0f) * 0.5f;
    float surfaceY = BASE_SURFACE + biomeElevation * SURFACE_VARIATION; 
    
    // Add some noise variation to surface height
    float ns = fnlGetNoise3D(&noise, pos.x * 0.1f, 0, pos.z * 0.1f) * 4.0f;
    surfaceY += ns;

    // static int debugCount = 0;
    // if (debugCount < 10 && pos.y >= 64 && pos.y <= 79) {
    //     Logger_Log(TextFormat("[HEIGHTMAP] pos=(%.0f,%.0f,%.0f) surfaceY=%.2f biomeElevation=%.3f ns=%.3f result=%s",
    //         pos.x, pos.y, pos.z, surfaceY, biomeElevation, ns,
    //         pos.y < surfaceY ? (pos.y < surfaceY - 1 ? "stone" : "surface") : "air"));
    //     debugCount++;
    // }

    if (pos.y < surfaceY) {
        // Below surface - check for caves
        float nsCave = fnlGetNoise3D(&noiseCave, pos.x * 1.5f, pos.y * 1.5f, pos.z * 1.5f);
        float nsCave2 = fnlGetNoise3D(&noiseCave, pos.x * 1.5f, (pos.y + 2048) * 1.5f, pos.z * 1.5f);

        if (nsCave * nsCave2 > 0.6f) {
            return 2; // Cave air
        }
        return 1; // Stone
    } else {
        return 0; // Air (above surface)
    }
}

static bool checkForGrass(int index, float* heightMap, Chunk* chunk) {
    int blockID = heightMap[index];
    if(blockID == 1) {
        Vector3 pos = Chunk_IndexToPos(index);
        pos = Vector3Add(pos, chunk->blockPosition);
        pos = (Vector3) {pos.x, pos.y + 1, pos.z};
        if(getHeightMapPoint(pos) == 0) {
            return true;
        }
    }
    return false;
}

void WorldGenerator_Init(int worldSeed) {
    genWorldSeed = worldSeed;

    heightNoise = fnlCreateState();
    heightNoise.seed = worldSeed;
    heightNoise.noise_type = FNL_NOISE_OPENSIMPLEX2S;
    heightNoise.fractal_type = FNL_FRACTAL_FBM;
    heightNoise.octaves = 1;
    heightNoise.lacunarity = 1.0f;
    heightNoise.gain = 0.75f;

    noise = fnlCreateState();
    noise.seed = worldSeed;
    noise.noise_type = FNL_NOISE_OPENSIMPLEX2S;
    noise.fractal_type = FNL_FRACTAL_FBM;
    noise.octaves = 3;
    noise.lacunarity = 1.0f;
    noise.gain = 0.75f;

    noiseCave = fnlCreateState();
    noiseCave.seed = worldSeed;
    noiseCave.noise_type = FNL_NOISE_OPENSIMPLEX2S;
    noiseCave.fractal_type = FNL_FRACTAL_RIDGED;
    noiseCave.octaves = 1;
    noiseCave.lacunarity = 2.0f;
    noiseCave.gain = 1.0f;

    offsetNoise = fnlCreateState();
    offsetNoise.seed = worldSeed;
    offsetNoise.noise_type = FNL_NOISE_OPENSIMPLEX2S;
    offsetNoise.fractal_type = FNL_FRACTAL_FBM;
    offsetNoise.octaves = 2;
    offsetNoise.lacunarity = 2.0f;
    offsetNoise.gain = 1.0f;

    Logger_Log(TextFormat("[WORLDGEN] Initialized Perlin noise terrain generation (seed: %d)\n", worldSeed));
}

ChunkTemplate WorldGenerator_GetTemplateFromName(const char* name) {
    if (strcmp(name, "empty") == 0) {
        return TEMPLATE_EMPTY;
    } else if (strcmp(name, "platform") == 0) {
        return TEMPLATE_FLAT_PLATFORM;
    } else if (strcmp(name, "generated") == 0) {
        return TEMPLATE_GENERATED;
    } else if (strcmp(name, "custom") == 0) {
        return TEMPLATE_CUSTOM;
    }

    return TEMPLATE_GENERATED;
}

void WorldGenerator_GenerateFromTemplate(Chunk* chunk, ChunkTemplate template) {
    switch (template) {
        case TEMPLATE_EMPTY:
            memset(chunk->data, 0, CHUNK_SIZE * sizeof(unsigned short));
            break;

        case TEMPLATE_FLAT_PLATFORM:
            for (int i = 0; i < CHUNK_SIZE; i++) {
                Vector3 pos = Chunk_IndexToPos(i);

                if (chunk->position.y == 0 && pos.y == 0) {
                    chunk->data[i] = 1;
                } else {
                    chunk->data[i] = 0;
                }
            }
            break;

        case TEMPLATE_GENERATED:
            WorldGenerator_GenerateFromNoise(chunk);
            break;

        case TEMPLATE_CUSTOM:
            Logger_Log("[WORLDGEN] CUSTOM template not yet implemented, using EMPTY\n");
            memset(chunk->data, 0, CHUNK_SIZE * sizeof(unsigned short));
            break;
    }
}

void WorldGenerator_GenerateFromNoise(Chunk *chunk) {
    int one_up = CHUNK_SIZE_XZ;

    static float heightMap[CHUNK_SIZE];

    for (int i = 0; i < CHUNK_SIZE; i++) {
        Vector3 localPos = Chunk_IndexToPos(i);
        Vector3 pos = Vector3Add(localPos, chunk->blockPosition);
        heightMap[i] = getHeightMapPoint(pos);

        int blockID = 0;
        if(heightMap[i] == 1) blockID = 1;
        // heightMap[i] == 2 is cave air, blockID stays 0
        // heightMap[i] == 0 is air above surface, blockID stays 0

        if(heightMap[i] == 1 && checkForGrass(i, heightMap, chunk)) {
            if(pos.y > 2) { // Grass above beach level (2 blocks above sea level)
                blockID = 3;
                if(i - one_up > 0) {
                    chunk->data[i - one_up] = 2;
                }
            } else {
                blockID = 6; // Sand near sea level
            }
        }

        // Water generation - re-enabled for debugging water bug
        if (blockID == 0 && pos.y <= 0) {
            blockID = 5;
            // Log first few water placements for debugging
            static int waterCount = 0;
            if (waterCount < 10) {
                Logger_Log(TextFormat("[WORLDGEN] Placed water at (%d,%d,%d) heightMap=%d (type %s)", 
                    (int)pos.x, (int)pos.y, (int)pos.z, (int)heightMap[i],
                    (int)heightMap[i] == 0 ? "air above" : (int)heightMap[i] == 2 ? "cave air" : "stone"));
                waterCount++;
            }
        } 

        if(chunk->data[i] == 0) chunk->data[i] = blockID;
    }

    for (int i = CHUNK_SIZE - 1; i >= 0; i--) {
        if(chunk->data[i] == 3 && i + one_up < CHUNK_SIZE) {
            Vector3 localPos = Chunk_IndexToPos(i);
            Vector3 pos = Vector3Add(localPos, chunk->blockPosition);
            int randN = randFromPos(pos, 6);
            if(randN % 128 == 0) {
                chunk->data[i + one_up] = 12;
            } else if(randN % 128 == 1) {
                chunk->data[i + one_up] = 13;
            }
        }
    }

    for (int i = CHUNK_SIZE - 1; i >= 0; i--) {
        Vector3 localPos = Chunk_IndexToPos(i);
        Vector3 pos = Vector3Add(localPos, chunk->blockPosition);
        if(chunk->data[i] == 3 && pos.y >= 3 && (chunk->position.x != 0 || chunk->position.z != 0)) {
            if(checkForGrass(i, heightMap, chunk)) {
                int randN = randFromPos(pos, 5);
                if(randN % 512 == 0) {
                    makeTree(chunk, pos);
                }
            }
        }
    }
}

int WorldGenerator_Generate(Chunk *chunk, Vector3 pos, int index) {
    return 0;
}
