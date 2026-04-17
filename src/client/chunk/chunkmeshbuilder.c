/**
 * Asynchronous Chunk Mesh Builder - Implementation
 *
 * Copyright (c) 2024 NetStack Contributors
 * Licensed under the MIT License
 */

#include "chunkmeshbuilder.h"
#include "chunkmeshgeneration.h"
#include "raylib.h"
#include "stb_ds.h"
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MESH_BUILDER_THREADS 4
#define CHUNK_DATA_SIZE (16 * 16 * 16)  // CHUNK_SIZE

// Maximum vertices/triangles for a chunk mesh
#define MAX_CHUNK_VERTICES (2 * 6 * CHUNK_DATA_SIZE * 2)
#define MAX_CHUNK_TRIANGLES (2 * 6 * CHUNK_DATA_SIZE)

// Job structure for mesh building
typedef struct {
    Chunk *chunk;
    unsigned short blockData[CHUNK_DATA_SIZE];      // Copy of chunk data
    unsigned char lightData[CHUNK_DATA_SIZE];       // Copy of light data
    unsigned char sunlightData[CHUNK_DATA_SIZE];    // Copy of sunlight data
    Vector3 position;
    bool hasNeighbors[26];  // Track which neighbors exist

    // CPU-built mesh data (allocated per job, uploaded on main thread)
    unsigned char *vertices;
    unsigned short *indices;
    unsigned short *texcoords;
    unsigned char *colors;
    int vertexCount;
    int triangleCount;

    unsigned char *verticesT;
    unsigned short *indicesT;
    unsigned short *texcoordsT;
    unsigned char *colorsT;
    int vertexCountT;
    int triangleCountT;

    bool hasTransparency;
    bool onlyAir;
} MeshBuildJob;

// Global mesh builder state
typedef struct {
    // Thread pool
    pthread_t threads[MESH_BUILDER_THREADS];
    bool running;

    // Work queue (chunks needing meshes)
    MeshBuildJob **workQueue;
    pthread_mutex_t workMutex;
    pthread_cond_t workCond;

    // Ready queue (built meshes awaiting GPU upload)
    Chunk **readyQueue;
    pthread_mutex_t readyMutex;

    // Statistics
    int jobsQueued;
    int jobsCompleted;
} MeshBuilder;

static MeshBuilder g_meshBuilder = {0};

// Forward declarations
static void* MeshBuilder_WorkerThread(void *arg);
static MeshBuildJob* MeshBuilder_CreateJob(Chunk *chunk);
static void MeshBuilder_ProcessJob(MeshBuildJob *job);
static void MeshBuilder_FreeJob(MeshBuildJob *job);

// ============================================================
// PUBLIC API
// ============================================================

void MeshBuilder_Init(void) {
    printf("[MESHBUILDER] Initializing with %d worker threads...\n", MESH_BUILDER_THREADS);

    memset(&g_meshBuilder, 0, sizeof(MeshBuilder));

    // Initialize mutexes and condition variable
    pthread_mutex_init(&g_meshBuilder.workMutex, NULL);
    pthread_mutex_init(&g_meshBuilder.readyMutex, NULL);
    pthread_cond_init(&g_meshBuilder.workCond, NULL);

    // Initialize dynamic arrays
    g_meshBuilder.workQueue = NULL;
    g_meshBuilder.readyQueue = NULL;

    // Start worker threads
    g_meshBuilder.running = true;
    for (int i = 0; i < MESH_BUILDER_THREADS; i++) {
        int result = pthread_create(&g_meshBuilder.threads[i], NULL,
                                    MeshBuilder_WorkerThread, (void*)(intptr_t)i);
        if (result != 0) {
            fprintf(stderr, "[MESHBUILDER] ERROR: Failed to create worker thread %d\n", i);
        }
    }

    printf("[MESHBUILDER] Initialized successfully\n");
}

void MeshBuilder_Shutdown(void) {
    printf("[MESHBUILDER] Shutting down...\n");

    // Signal threads to stop
    g_meshBuilder.running = false;

    // Wake up all waiting threads
    pthread_cond_broadcast(&g_meshBuilder.workCond);

    // Wait for all threads to finish
    for (int i = 0; i < MESH_BUILDER_THREADS; i++) {
        pthread_join(g_meshBuilder.threads[i], NULL);
    }

    // Clean up remaining jobs
    pthread_mutex_lock(&g_meshBuilder.workMutex);
    for (int i = 0; i < arrlen(g_meshBuilder.workQueue); i++) {
        MeshBuilder_FreeJob(g_meshBuilder.workQueue[i]);
    }
    arrfree(g_meshBuilder.workQueue);
    pthread_mutex_unlock(&g_meshBuilder.workMutex);

    // Clean up ready queue
    pthread_mutex_lock(&g_meshBuilder.readyMutex);
    arrfree(g_meshBuilder.readyQueue);
    pthread_mutex_unlock(&g_meshBuilder.readyMutex);

    // Destroy synchronization primitives
    pthread_mutex_destroy(&g_meshBuilder.workMutex);
    pthread_mutex_destroy(&g_meshBuilder.readyMutex);
    pthread_cond_destroy(&g_meshBuilder.workCond);

    printf("[MESHBUILDER] Shutdown complete. Jobs processed: %d\n", g_meshBuilder.jobsCompleted);
}

void MeshBuilder_QueueChunk(Chunk *chunk, bool highPriority) {
    if (!chunk || chunk->onlyAir) {
        return;  // Don't queue empty chunks
    }

    // Create job with copy of chunk data
    MeshBuildJob *job = MeshBuilder_CreateJob(chunk);
    if (!job) {
        fprintf(stderr, "[MESHBUILDER] ERROR: Failed to create job for chunk\n");
        return;
    }

    // Add to work queue
    pthread_mutex_lock(&g_meshBuilder.workMutex);

    if (highPriority) {
        // Insert at front for immediate block updates
        arrins(g_meshBuilder.workQueue, 0, job);
    } else {
        // Append to back for background loading
        arrput(g_meshBuilder.workQueue, job);
    }

    g_meshBuilder.jobsQueued++;

    // Signal one worker thread
    pthread_cond_signal(&g_meshBuilder.workCond);

    pthread_mutex_unlock(&g_meshBuilder.workMutex);
}

bool MeshBuilder_HasReady(void) {
    pthread_mutex_lock(&g_meshBuilder.readyMutex);
    bool hasReady = arrlen(g_meshBuilder.readyQueue) > 0;
    pthread_mutex_unlock(&g_meshBuilder.readyMutex);
    return hasReady;
}

Chunk* MeshBuilder_PopReady(void) {
    Chunk *chunk = NULL;

    pthread_mutex_lock(&g_meshBuilder.readyMutex);

    if (arrlen(g_meshBuilder.readyQueue) > 0) {
        chunk = g_meshBuilder.readyQueue[0];
        arrdel(g_meshBuilder.readyQueue, 0);
    }

    pthread_mutex_unlock(&g_meshBuilder.readyMutex);

    return chunk;
}

int MeshBuilder_GetQueueSize(void) {
    pthread_mutex_lock(&g_meshBuilder.workMutex);
    int size = arrlen(g_meshBuilder.workQueue);
    pthread_mutex_unlock(&g_meshBuilder.workMutex);
    return size;
}

int MeshBuilder_GetReadySize(void) {
    pthread_mutex_lock(&g_meshBuilder.readyMutex);
    int size = arrlen(g_meshBuilder.readyQueue);
    pthread_mutex_unlock(&g_meshBuilder.readyMutex);
    return size;
}

bool MeshBuilder_IsBusy(void) {
    return MeshBuilder_GetQueueSize() > 0 || MeshBuilder_GetReadySize() > 0;
}

// ============================================================
// PRIVATE IMPLEMENTATION
// ============================================================

static void* MeshBuilder_WorkerThread(void *arg) {
    int threadId = (int)(intptr_t)arg;
    printf("[MESHBUILDER] Worker thread %d started\n", threadId);

    while (g_meshBuilder.running) {
        MeshBuildJob *job = NULL;

        // Get job from queue
        pthread_mutex_lock(&g_meshBuilder.workMutex);

        while (g_meshBuilder.running && arrlen(g_meshBuilder.workQueue) == 0) {
            // Wait for work
            pthread_cond_wait(&g_meshBuilder.workCond, &g_meshBuilder.workMutex);
        }

        // Check if we should exit
        if (!g_meshBuilder.running) {
            pthread_mutex_unlock(&g_meshBuilder.workMutex);
            break;
        }

        // Pop job from front of queue
        if (arrlen(g_meshBuilder.workQueue) > 0) {
            job = g_meshBuilder.workQueue[0];
            arrdel(g_meshBuilder.workQueue, 0);
        }

        pthread_mutex_unlock(&g_meshBuilder.workMutex);

        // Process job (CPU-only, no OpenGL)
        if (job) {
            MeshBuilder_ProcessJob(job);

            // Add chunk to ready queue
            pthread_mutex_lock(&g_meshBuilder.readyMutex);
            arrput(g_meshBuilder.readyQueue, job->chunk);
            pthread_mutex_unlock(&g_meshBuilder.readyMutex);

            // Free job data (but not chunk - main thread owns it)
            MeshBuilder_FreeJob(job);

            g_meshBuilder.jobsCompleted++;
        }
    }

    printf("[MESHBUILDER] Worker thread %d exiting\n", threadId);
    return NULL;
}

static MeshBuildJob* MeshBuilder_CreateJob(Chunk *chunk) {
    MeshBuildJob *job = (MeshBuildJob*)MemAlloc(sizeof(MeshBuildJob));
    if (!job) {
        return NULL;
    }

    // Store chunk pointer
    job->chunk = chunk;
    job->position = chunk->position;

    // Copy chunk data (so it doesn't change during mesh build)
    memcpy(job->blockData, chunk->data, sizeof(job->blockData));
    memcpy(job->lightData, chunk->lightData, sizeof(job->lightData));
    memcpy(job->sunlightData, chunk->sunlightData, sizeof(job->sunlightData));

    // Track which neighbors exist (for boundary checks)
    for (int i = 0; i < 26; i++) {
        job->hasNeighbors[i] = (chunk->neighbours[i] != NULL);
    }

    return job;
}

static void MeshBuilder_ProcessJob(MeshBuildJob *job) {
    // This runs on worker thread - NO OPENGL CALLS!
    // Build mesh data in CPU memory only

    // Temporarily restore data to chunk for mesh generation
    // (Chunk_BuildMesh reads from chunk->data)
    Chunk *chunk = job->chunk;

    unsigned short savedData[CHUNK_DATA_SIZE];
    unsigned char savedLight[CHUNK_DATA_SIZE];
    unsigned char savedSunlight[CHUNK_DATA_SIZE];

    // Save current chunk data
    memcpy(savedData, chunk->data, sizeof(savedData));
    memcpy(savedLight, chunk->lightData, sizeof(savedLight));
    memcpy(savedSunlight, chunk->sunlightData, sizeof(savedSunlight));

    // Temporarily use job's copied data
    memcpy(chunk->data, job->blockData, sizeof(job->blockData));
    memcpy(chunk->lightData, job->lightData, sizeof(job->lightData));
    memcpy(chunk->sunlightData, job->sunlightData, sizeof(job->sunlightData));

    // Build mesh (CPU only)
    Chunk_BuildMesh(chunk);

    // Restore current chunk data (in case it changed while we were building)
    memcpy(chunk->data, savedData, sizeof(savedData));
    memcpy(chunk->lightData, savedLight, sizeof(savedLight));
    memcpy(chunk->sunlightData, savedSunlight, sizeof(savedSunlight));

    // Mark chunk as having a built mesh ready for upload
    // (Main thread will upload to GPU)
}

static void MeshBuilder_FreeJob(MeshBuildJob *job) {
    if (job) {
        MemFree(job);
    }
}
