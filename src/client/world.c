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
#include <pthread.h>
#include <time.h>
#include <sys/stat.h>
#include "raylib.h"
#include "stb_ds.h"
#include "rlgl.h"
#include "raymath.h"
#include "world.h"
#include "worldgenerator.h"
#include "player.h"
#include "chunkmeshgeneration.h"
#include "screens.h"
#include "networkhandler.h"
#include "packet.h"
#include "entity.h"
#include "entitymodel.h"
#include "gamestate.h"

#if defined(PLATFORM_WEB)
    #include <emscripten/emscripten.h>
#endif

// Simple chunk tracking for debugging double-free issues
static pthread_mutex_t chunkTrackMutex = PTHREAD_MUTEX_INITIALIZER;

World world;
bool g_testMode = false;
void (*World_loadingCallback)(void) = NULL;

// Global test mode statistics
TestModeStats g_testStats = {0};

// Thread synchronization for world operations
pthread_mutex_t worldMutex = PTHREAD_MUTEX_INITIALIZER;
static bool worldUnloaded = false;

// Simple chunk tracking functions
static void TrackChunkAlloc(void* chunkPtr, Vector3 position, const char* file, int line) {
    printf("[CHUNK_TRACK] ALLOC: Chunk %p at (%d,%d,%d) from %s:%d\n",
           chunkPtr, (int)position.x, (int)position.y, (int)position.z,
           file, line);
}

static void TrackChunkFree(void* chunkPtr, const char* file, int line) {
    printf("[CHUNK_TRACK] FREE: Chunk %p from %s:%d\n", chunkPtr, file, line);
}

static void DumpChunkTracking(void) {
    printf("\n=== CHUNK TRACKING DUMP ===\n");
    printf("Simple tracking - no detailed info\n");
    printf("=== END DUMP ===\n\n");
}

void World_Init(void) {
    // Reset unloading flag
    worldUnloaded = false;
    
    world.mat = LoadMaterialDefault();
    world.loadChunks = false;
    world.drawDistance = 8;
    world.time = 0;

    world.chunks = NULL;  // CRITICAL: Initialize hash map to NULL for stb_ds

    world.entities = MemAlloc(WORLD_MAX_ENTITIES * sizeof(Entity));
    memset(world.entities, 0, WORLD_MAX_ENTITIES * sizeof(Entity));
    for (int i = 0; i < WORLD_MAX_ENTITIES; i++) world.entities[i].type = 0; //type 0 = none

    int seed = rand();

    //Create world directory
    struct stat st = {0};
    if (stat("./world", &st) == -1) {
        #if defined(PLATFORM_WEB) || defined(OS_LINUX)
            mkdir("./world", S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH);
        #else
            mkdir("./world");
        #endif
    }
    
    if (FileExists("./world/seed.dat")) {
        unsigned int bytesRead = 0;
        unsigned char *data = LoadFileData("./world/seed.dat", &bytesRead);
        seed = (int)(data[0] << 24 | data[1] << 16 | data[2] << 8 | data[3]); 
        UnloadFileData(data);
    } else {
        char data[4] = {(char)(seed >> 24), (char)(seed >> 16), (char)(seed >> 8), (char)(seed)};
        SaveFileData("./world/seed.dat", data, 4);
    }

    Chunk_MeshGenerationInit();
    WorldGenerator_Init(seed);
}

void World_LoadMultiplayer(void) {
    Screen_Switch(SCREEN_GAME);
    world.loadChunks = true;
}

void World_LoadSingleplayer(void) {
    // Singleplayer mode disabled - use "Host LAN Server" instead
    // This ensures consistent server-authoritative world generation
    return;
}

clock_t updateClock;
void World_Update(void) { 
    
    clock_t newClock = clock();
    float time_spent = (float)(newClock - updateClock) / CLOCKS_PER_SEC;
    updateClock = newClock;

    world.time += time_spent;
    if (world.time >= WORLD_DAY_LENGTH_SECONDS) world.time = 0;

    for(int i = 0; i < 4; i++) World_ReadChunksQueues();
    
}

void World_ReadChunksQueues(void) {

        if (world.loadChunks == true) {

            int index = World_GetClosestChunkIndex(world.generateChunksQueue, Player_GetChunkPosition());

            if (index != -1) {
                Chunk *chunk = world.generateChunksQueue[index];

                if(!chunk->isBuilt) {
                    for (int i = 0; i < 6; i++) {
                        if (chunk->neighbours[i] == NULL) continue;
                        World_QueueChunk(chunk->neighbours[i], false);
                    }
                }

                Chunk_Generate(chunk);
                Chunk_BuildMesh(chunk);

                arrdel(world.generateChunksQueue, index);

                chunk->isGenerating = false;
            }
            
        }  
}

void World_QueueChunk(Chunk *chunk, bool immediate) {

    if (chunk->isGenerating == false) {
        if(!immediate) {
            arrput(world.generateChunksQueue, chunk);
        } else {
            arrins(world.generateChunksQueue, 0, chunk);
        }
    }
    chunk->isGenerating = true;
    
}


Chunk* World_GetChunkAt(Vector3 position) {
    long int p = Chunk_GetPackedPos(position);
    int index = hmgeti(world.chunks, p);
    if (index >= 0) {
        return world.chunks[index].value;
    }
    
    return NULL;
}

int World_GetClosestChunkIndex(Chunk* *array, Vector3 pos) {
    int arrLength = arrlen(array);
    if (arrLength > 0) {
        Chunk* queuedChunk = array[0];
        int index = 0;
        for (int i = 0; i < arrLength; i++) {
            if (Vector3Distance(array[i]->position, pos) < Vector3Distance(queuedChunk->position, pos)) {
                queuedChunk = array[i];
                index = i;
            }
        }
        return index;
    }

    return -1;
}

void World_AddChunk(Vector3 position) {
    printf("[THREAD:%lu] World_AddChunk attempting to lock mutex\n", pthread_self());
    pthread_mutex_lock(&worldMutex);
    printf("[THREAD:%lu] World_AddChunk mutex locked\n", pthread_self());
    
    // Check if world is already unloading
    if (worldUnloaded) {
        printf("[THREAD:%lu] World_AddChunk skipped - world is unloading\n", pthread_self());
        pthread_mutex_unlock(&worldMutex);
        printf("[THREAD:%lu] World_AddChunk mutex unlocked (skip)\n", pthread_self());
        return;
    }

    long int p = Chunk_GetPackedPos(position);
    int index = hmgeti(world.chunks, p);
    if (index == -1) {
        //Add chunk to list
        Chunk *newChunk = MemAlloc(sizeof(Chunk));
        memset(newChunk, 0, sizeof(Chunk));
        hmput(world.chunks, p, newChunk);

        // Track chunk allocation
        TrackChunkAlloc(newChunk, position, __FILE__, __LINE__);

        Chunk_Init(newChunk, position);

        // Only queue for generation if we're not connected to a server
        // Multiplayer chunks come pre-generated from the server
        if (!Network_connectedToServer) {
            World_QueueChunk(newChunk, false);
        }
        
    }
    
    pthread_mutex_unlock(&worldMutex);
    printf("[THREAD:%lu] World_AddChunk mutex unlocked\n", pthread_self());
}

void World_RemoveChunk(Chunk *curChunk) {
    printf("[THREAD:%lu] World_RemoveChunk called for chunk at (%d,%d,%d)\n", 
           pthread_self(), (int)curChunk->position.x, (int)curChunk->position.y, (int)curChunk->position.z);
    
    if (!curChunk) {
        printf("[THREAD:%lu] [WARNING] World_RemoveChunk called with NULL chunk\n", pthread_self());
        return;
    }
    
    printf("[THREAD:%lu] World_RemoveChunk attempting to lock mutex\n", pthread_self());
    pthread_mutex_lock(&worldMutex);
    printf("[THREAD:%lu] World_RemoveChunk mutex locked\n", pthread_self());
    
    World_RemoveChunk_Internal(curChunk, true); // true = caller holds mutex
    
    pthread_mutex_unlock(&worldMutex);
    printf("[THREAD:%lu] World_RemoveChunk mutex unlocked\n", pthread_self());
}

// Internal version that assumes caller already holds the mutex if lockMutex is false
void World_RemoveChunk_Internal(Chunk *curChunk, bool lockMutex) {
    if (!curChunk) {
        printf("[THREAD:%lu] [WARNING] World_RemoveChunk_Internal called with NULL chunk\n", pthread_self());
        return;
    }
    
    // Check if chunk is still in the hash map
    long int p = Chunk_GetPackedPos(curChunk->position);
    int index = hmgeti(world.chunks, p);
    if (index == -1) {
        // Chunk already removed from hash map
        printf("[THREAD:%lu] World_RemoveChunk_Internal: chunk already removed from hash map at (%d,%d,%d)\n", 
               pthread_self(), (int)curChunk->position.x, (int)curChunk->position.y, (int)curChunk->position.z);
        return;
    }
    
    // Remove from generation queue if present
    if(curChunk->isGenerating == true) {
        for(int i = 0; i < arrlen(world.generateChunksQueue); i++) {
            if(world.generateChunksQueue[i] == curChunk) {
                arrdel(world.generateChunksQueue, i);
                break; // Only one entry per chunk
            }
        }
    }
    
    // Remove from hash map first
    printf("[THREAD:%lu] World_RemoveChunk_Internal removing chunk from hash map\n", pthread_self());
    hmdel(world.chunks, p);
    
    // Then unload the chunk (this frees memory)
    printf("[THREAD:%lu] World_RemoveChunk_Internal calling Chunk_Unload\n", pthread_self());
    
    // Track chunk free before unloading
    TrackChunkFree(curChunk, __FILE__, __LINE__);
    
    Chunk_Unload(curChunk);
    
    printf("[THREAD:%lu] World_RemoveChunk_Internal completed for chunk at (%d,%d,%d)\n",
           pthread_self(), (int)curChunk->position.x, (int)curChunk->position.y, (int)curChunk->position.z);
}

void World_LoadChunks(void) {
    // Client-side chunk generation disabled
    // Clients only receive and render chunks sent by the server
    return;
}

void World_Reload(void) {
    if (!Network_connectedToServer) World_Unload();
    world.loadChunks = true;
}

void World_Unload(void) {
    printf("[THREAD:%lu] World_Unload attempting to lock mutex\n", pthread_self());
    pthread_mutex_lock(&worldMutex);
    printf("[THREAD:%lu] World_Unload mutex locked\n", pthread_self());
    
    if (worldUnloaded) {
        printf("[THREAD:%lu] World_Unload already called, skipping\n", pthread_self());
        pthread_mutex_unlock(&worldMutex);
        printf("[THREAD:%lu] World_Unload mutex unlocked (skip)\n", pthread_self());
        return;
    }
    worldUnloaded = true;
    
    printf("[THREAD:%lu] World_Unload starting\n", pthread_self());
    world.loadChunks = false;

    // Disable noclip when leaving test mode
    player.noclip = false;

    // Clear generation queue first
    arrfree(world.generateChunksQueue);
    world.generateChunksQueue = NULL;

    // Unload all chunks - use internal version since we already hold mutex
    // Iterate backwards since hmdel swaps with last element
    while (hmlen(world.chunks) > 0) {
        // Always remove the last element to avoid index issues
        int lastIndex = hmlen(world.chunks) - 1;
        Chunk* chunkToRemove = world.chunks[lastIndex].value;
        World_RemoveChunk_Internal(chunkToRemove, false); // false = caller already holds mutex
    }

    // Clean up entities
    for(int i = 0; i < WORLD_MAX_ENTITIES; i++) {
        World_RemoveEntity(i);
    }

    world.chunks = NULL;
    
    printf("[THREAD:%lu] World_Unload completed\n", pthread_self());
    pthread_mutex_unlock(&worldMutex);
    printf("[THREAD:%lu] World_Unload mutex unlocked\n", pthread_self());

    // Dump chunk tracking information
    DumpChunkTracking();

    // Return to menu state when unloading world
    if (!Network_connectedToServer) {
        GameState_Set(GAME_STATE_MENU);
    }
}

void World_ApplyTexture(Texture2D texture) {
    SetMaterialTexture(&world.mat, MATERIAL_MAP_DIFFUSE, texture);
}

void World_ApplyShader(Shader shader) {
    world.mat.shader = shader;
}

void World_Draw(Vector3 camPosition) {
    ChunkMesh_PrepareDrawing(world.mat);

    int amountChunks = hmlen(world.chunks);

    if (amountChunks == 0) {
        return;
    }

    if (g_testMode) {
        g_testStats.totalVertices = 0;
        g_testStats.totalFaces = 0;
        g_testStats.visibleChunks = 0;
        g_testStats.totalChunks = amountChunks;
    }

    float frustumAngle = DEG2RAD * player.camera.fovy + 0.3f;
    Vector3 dirVec = Player_GetForwardVector();

    Vector3 chunkLocalCenter = (Vector3){CHUNK_SIZE_X / 2, CHUNK_SIZE_Y / 2, CHUNK_SIZE_Z / 2};

    //Create the sorted chunk list
    struct { Chunk *chunk; float dist; } sortedChunks[amountChunks];

    int sortedLength = 0;
    int opaqueChunks = 0;
    int transparentChunks = 0;
    for (int i=0; i < hmlen(world.chunks); i++) {
        Chunk *chunk = world.chunks[i].value;

        if (chunk->onlyAir) continue;

        // Count stats for test mode
        if (g_testMode) {
            g_testStats.totalVertices += chunk->mesh.vertexCount;
            g_testStats.totalVertices += chunk->meshTransparent.vertexCount;
            g_testStats.totalFaces += chunk->mesh.triangleCount;
            g_testStats.totalFaces += chunk->meshTransparent.triangleCount;
            g_testStats.visibleChunks++;
        }

        if (chunk->hasTransparency) {
            transparentChunks++;
            Vector3 centerChunk = Vector3Add(chunk->blockPosition, chunkLocalCenter);
            float distFromCam = Vector3Distance(centerChunk, camPosition);

            //Don't draw chunks behind the player
            Vector3 toChunkVec = Vector3Normalize(Vector3Subtract(centerChunk, camPosition));
        
            if (distFromCam > CHUNK_SIZE_X && Vector3Distance(toChunkVec, dirVec) > frustumAngle) {
                continue;
            }

            sortedChunks[sortedLength].dist = distFromCam;
            sortedChunks[sortedLength].chunk = chunk;
            sortedLength++;
        } else {
            opaqueChunks++;
            Matrix matrix = (Matrix) { 1, 0, 0, chunk->blockPosition.x,
                0, 1, 0, chunk->blockPosition.y,
                0, 0, 1, chunk->blockPosition.z,
                0, 0, 0, 1 };
        
            ChunkMesh_Draw(&chunk->mesh, world.mat, matrix);
        }
    }
    
    //Sort chunks back to front
    for (int i = 1; i < sortedLength; i++) {
        int j = i;
        while (j > 0 && sortedChunks[j-1].dist <= sortedChunks[j].dist) {
            struct { Chunk *chunk; float dist; } tempC;
            tempC.chunk = sortedChunks[j].chunk;
            tempC.dist = sortedChunks[j].dist;

            sortedChunks[j] = sortedChunks[j - 1];
            sortedChunks[j - 1].chunk = tempC.chunk;
            sortedChunks[j - 1].dist = tempC.dist;
            j = j - 1;
        }
    }
    
    ChunkMesh_PrepareDrawing(world.mat);

    //Draw sorted chunks
    for (int i = 0; i < sortedLength; i++) {
        Chunk *chunk = sortedChunks[i].chunk;

        Matrix matrix = (Matrix) { 1, 0, 0, chunk->blockPosition.x,
                                   0, 1, 0, chunk->blockPosition.y,
                                   0, 0, 1, chunk->blockPosition.z,
                                   0, 0, 0, 1 };
        
        ChunkMesh_Draw(&chunk->mesh, world.mat, matrix);
        rlDisableBackfaceCulling();
        ChunkMesh_Draw(&chunk->meshTransparent, world.mat, matrix);
        rlEnableBackfaceCulling();
    }

    ChunkMesh_FinishDrawing();

    //Draw entities (skip local player at index 0)
    pthread_mutex_lock(&worldMutex);
    for (int i = 0; i < WORLD_MAX_ENTITIES; i++) {
        if (world.entities[i].type == 0) {
            if (world.entities[i].model.parts != NULL) {
                EntityModel_Free(&world.entities[i].model);
            }
            continue;
        }
        
        // Only draw entities that are fully initialized
        if (world.entities[i].state != ENTITY_STATE_ACTIVE) {
            continue;
        }
        
        // Skip local player entity (ID 0) - camera is inside the model
        if (i == 0 && world.entities[i].type == ENTITY_PLAYER) continue;
        
        Entity_Draw(&world.entities[i]);
    }
    pthread_mutex_unlock(&worldMutex);
}

int World_GetBlock(Vector3 blockPos) {
    
    //Get Chunk
    Vector3 chunkPos = (Vector3) { floor(blockPos.x / CHUNK_SIZE_X), floor(blockPos.y / CHUNK_SIZE_Y), floor(blockPos.z / CHUNK_SIZE_Z) };
    Chunk* chunk = World_GetChunkAt(chunkPos);
    
    if (chunk == NULL) return 0;
    
    //Get Block
    Vector3 blockPosInChunk = (Vector3) { 
                                floor(blockPos.x) - chunk->blockPosition.x,
                                floor(blockPos.y) - chunk->blockPosition.y, 
                                floor(blockPos.z) - chunk->blockPosition.z 
                               };

    return Chunk_GetBlock(chunk, blockPosInChunk);
}

void World_FastBlock(Vector3 blockPos, int blockID) {
    //Get Chunk
    Vector3 chunkPos = (Vector3) { floor(blockPos.x / CHUNK_SIZE_X), floor(blockPos.y / CHUNK_SIZE_Y), floor(blockPos.z / CHUNK_SIZE_Z) };
    Chunk* chunk = World_GetChunkAt(chunkPos);
    
    if (chunk == NULL) return;

    //Set Block
    Vector3 blockPosInChunk = (Vector3) { 
                                floor(blockPos.x) - chunkPos.x * CHUNK_SIZE_X, 
                                floor(blockPos.y) - chunkPos.y * CHUNK_SIZE_Y, 
                                floor(blockPos.z) - chunkPos.z * CHUNK_SIZE_Z 
                               };
    
    if (Chunk_IsValidPos(blockPosInChunk)) {
        int index = Chunk_PosToIndex(blockPosInChunk);

        chunk->data[index] = blockID;
    }
}

void World_SetBlock(Vector3 blockPos, int blockID, bool immediate) {
    
    // Debug logging for water bug investigation
    printf("[CLIENT] World_SetBlock: blockID=%d at (%.0f,%.0f,%.0f)\n", blockID, blockPos.x, blockPos.y, blockPos.z);
    
    //Get Chunk
    Vector3 chunkPos = (Vector3) { floor(blockPos.x / CHUNK_SIZE_X), floor(blockPos.y / CHUNK_SIZE_Y), floor(blockPos.z / CHUNK_SIZE_Z) };
    Chunk* chunk = World_GetChunkAt(chunkPos);
    
    if (chunk == NULL) return;
    if (chunk->isLightGenerated == false) return;

    //Set Block
    Vector3 blockPosInChunk = (Vector3) { 
                                floor(blockPos.x) - chunkPos.x * CHUNK_SIZE_X, 
                                floor(blockPos.y) - chunkPos.y * CHUNK_SIZE_Y, 
                                floor(blockPos.z) - chunkPos.z * CHUNK_SIZE_Z 
                               };
    
    int previousBlock = Chunk_GetBlock(chunk, blockPosInChunk);
    printf("[CLIENT] World_SetBlock: previous block %d -> %d\n", previousBlock, blockID);
    
    // Debug: check neighboring blocks for water
    for (int dx = -1; dx <= 1; dx++) {
        for (int dy = -1; dy <= 1; dy++) {
            for (int dz = -1; dz <= 1; dz++) {
                if (dx == 0 && dy == 0 && dz == 0) continue;
                Vector3 neighborPos = Vector3Add(blockPosInChunk, (Vector3){dx, dy, dz});
                // Ensure neighbor is within chunk bounds (simple check)
                if (neighborPos.x >= 0 && neighborPos.x < CHUNK_SIZE_X &&
                    neighborPos.y >= 0 && neighborPos.y < CHUNK_SIZE_Y &&
                    neighborPos.z >= 0 && neighborPos.z < CHUNK_SIZE_Z) {
                    int neighborBlock = Chunk_GetBlock(chunk, neighborPos);
                    if (neighborBlock == 5) {
                        printf("[CLIENT] Water neighbor at relative (%d,%d,%d) absolute (%.0f,%.0f,%.0f)\n",
                               dx, dy, dz, blockPos.x + dx, blockPos.y + dy, blockPos.z + dz);
                    }
                }
            }
        }
    }
    
    Chunk_SetBlock(chunk, blockPosInChunk, blockID);

    if (blockID == 0) {
        World_QueueChunk(chunk, immediate);
        for (int i = 0; i < 26; i++) {
            if (chunk->neighbours[i] == NULL) continue;
            World_QueueChunk(chunk->neighbours[i], immediate);
        }
    } else {
        for (int i = 0; i < 26; i++) {
            if (chunk->neighbours[i] == NULL) continue;
            World_QueueChunk(chunk->neighbours[i], immediate);
        }
        World_QueueChunk(chunk, immediate); 
    }

}

float World_GetSunlightStrength(void) {
    return fmax(abs((int)(world.time - WORLD_DAY_LENGTH_SECONDS / 2.0f)) / (WORLD_DAY_LENGTH_SECONDS / 2.0f), 2/16.0f);
}

/*-------------------------------------------------------------------------------------------------------*
*-------------------------------------------World Entities-----------------------------------------------*
*--------------------------------------------------------------------------------------------------------*/

void World_TeleportEntity(int ID, Vector3 position, Vector3 rotation) {
    pthread_mutex_lock(&worldMutex);
    
    Entity *entity = &world.entities[ID];
    entity->position = position;

    // rotation.x = pitch (head), rotation.y = yaw (body/head), rotation.z = unused
    entity->rotation = (Vector3){ 0, rotation.y, 0 };  // Body only rotates on Y axis
    entity->headRotation = (Vector3){ rotation.x, 0, 0 };  // Head only rotates on X axis (pitch)

    // Sync local player position and reset velocity for server-authoritative teleport
    if (ID == 0) {
        player.position = position;
        player.velocity = (Vector3){0, 0, 0};
    }
    
    pthread_mutex_unlock(&worldMutex);
}

void World_AddEntity(int ID, int type, Vector3 position, Vector3 rotation) {
    if (ID < 0 || ID >= WORLD_MAX_ENTITIES) {
        return;
    }
    
    pthread_mutex_lock(&worldMutex);
    
    if (world.entities[ID].model.parts != NULL) {
        EntityModel_Free(&world.entities[ID].model);
    }
    
    world.entities[ID].state = ENTITY_STATE_FREE;
    
    if (entityModels[0].amountBoxes <= 0) {
        pthread_mutex_unlock(&worldMutex);
        return;
    }
    
    world.entities[ID].type = type;
    world.entities[ID].position = position;
    world.entities[ID].rotation = rotation;
    world.entities[ID].headRotation = (Vector3){0, 0, 0};
    
    EntityModel_Build(&world.entities[ID].model, entityModels[0]);
    
    world.entities[ID].state = ENTITY_STATE_ACTIVE;
    pthread_mutex_unlock(&worldMutex);
    
    // Sync local player position if this is the local player entity
    if (ID == 0 && type == ENTITY_PLAYER) {
        player.position = position;
        player.velocity = (Vector3){0, 0, 0};
    }
}

void World_RemoveEntity(int ID) {
    if (ID < 0 || ID >= WORLD_MAX_ENTITIES) {
        return;
    }
    Entity_Remove(&world.entities[ID]);
}

// Generate test chunk with simple predictable geometry
static void World_GenerateTestChunk(Chunk *chunk) {
    printf("[TEST MODE] Generating test chunk at (%d, %d, %d) with custom geometry...\n",
           (int)chunk->position.x, (int)chunk->position.y, (int)chunk->position.z);

    // Fill chunk with a simple pattern for testing
    // Bottom half: stone, top half: air with grass on top
    for (int y = 0; y < CHUNK_SIZE_Y; y++) {
        for (int x = 0; x < CHUNK_SIZE_X; x++) {
            for (int z = 0; z < CHUNK_SIZE_Z; z++) {
                int index = Chunk_PosToIndex((Vector3){x, y, z});

                if (y < 6) {
                    // Bottom layer: stone
                    chunk->data[index] = 1; // Stone
                } else if (y == 6) {
                    // Surface: grass
                    chunk->data[index] = 3; // Grass
                } else {
                    // Above: air
                    chunk->data[index] = 0; // Air
                }
            }
        }
    }

    // Mark as generated
    chunk->isMapGenerated = true;

    // Do basic lighting - full sunlight from top
    for (int i = 0; i < CHUNK_SIZE; i++) {
        chunk->sunlightData[i] = 15;
        chunk->lightData[i] = 0;
    }
    chunk->isLightGenerated = true;

    printf("[TEST MODE] Test chunk generated with simple terrain (stone base + grass top)\n");
}

void World_LoadTestMode(void) {
    if (hmlen(world.chunks) != 0) return;

    // Position player to view the test chunk
    // Chunk (0, 0, 0) contains blocks from (0, 0, 0) to (15, 15, 15)
    // Position player at center looking at the chunk
    player.position = (Vector3) { 8, 10, 25 };
    player.noclip = true;  // Enable noclip for test mode
    Network_connectedToServer = false;
    GameState_Set(GAME_STATE_SANDBOX); // Legacy function - use sandbox mode
    Screen_Switch(SCREEN_GAME);
    world.loadChunks = false; // Don't auto-load chunks in test mode!

    printf("[TEST MODE] Generating single isolated test chunk...\n");

    // Create ONLY the single test chunk at origin with NO neighbors
    World_AddChunk((Vector3){0, 0, 0});

    // Get the chunk and generate it with test data
    Chunk* testChunk = World_GetChunkAt((Vector3){0, 0, 0});
    if (testChunk) {
        World_GenerateTestChunk(testChunk);
    }

    // Queue and build the chunk mesh
    World_QueueChunk(testChunk, true);

    while(arrlen(world.generateChunksQueue) != 0) {
        World_ReadChunksQueues();
        if (World_loadingCallback) {
            World_loadingCallback();
        }
    }

    printf("[TEST MODE] Test world ready!\n");
    printf("[TEST MODE] Test chunk (0,0,0) info:\n");
    printf("  - Block range: (0-15, 0-15, 0-15)\n");
    printf("  - Opaque mesh vertices: %d\n", testChunk->mesh.vertexCount);
    printf("  - Opaque mesh triangles: %d\n", testChunk->mesh.triangleCount);
    printf("  - Transparent mesh vertices: %d\n", testChunk->meshTransparent.vertexCount);
    printf("  - Transparent mesh triangles: %d\n", testChunk->meshTransparent.triangleCount);

    printf("[TEST MODE] Controls:\n");
    printf("  - WASD: Move horizontally\n");
    printf("  - Space/Ctrl: Move up/down\n");
    printf("  - Shift: Fly faster\n");
    printf("  - Arrow keys: Fine movement\n");
    printf("  - R: Regenerate chunks\n");
    printf("  - F3: Toggle debug stats\n");
}

void World_RegenerateTestChunks(void) {
    // Queue all existing chunks for rebuild
    for (int i = 0; i < hmlen(world.chunks); i++) {
        Chunk *chunk = world.chunks[i].value;
        World_QueueChunk(chunk, false);
    }

    // Build all chunks immediately
    while(arrlen(world.generateChunksQueue) != 0) {
        World_ReadChunksQueues();
        if (World_loadingCallback) {
            World_loadingCallback();
        }
    }
}
