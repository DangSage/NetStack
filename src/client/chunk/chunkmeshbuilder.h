/**
 * Asynchronous Chunk Mesh Builder
 *
 * Thread pool system for building chunk meshes in parallel without blocking
 * the main thread. Main thread only handles GPU upload.
 *
 * Copyright (c) 2024 NetStack Contributors
 * Licensed under the MIT License
 */

#ifndef CHUNKMESHBUILDER_H
#define CHUNKMESHBUILDER_H

#include <stdbool.h>
#include "chunk.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Initialize the mesh builder thread pool.
 * Must be called before any other MeshBuilder functions.
 * Creates worker threads that will process mesh building jobs.
 */
void MeshBuilder_Init(void);

/**
 * Shutdown the mesh builder and wait for all threads to finish.
 * Should be called before program exit.
 */
void MeshBuilder_Shutdown(void);

/**
 * Queue a chunk for asynchronous mesh rebuilding.
 *
 * @param chunk The chunk to rebuild
 * @param highPriority If true, places chunk at front of queue (for immediate block updates)
 *                     If false, places at back (for background loading)
 */
void MeshBuilder_QueueChunk(Chunk *chunk, bool highPriority);

/**
 * Check if there are any meshes ready for GPU upload.
 * Should be called from main thread.
 *
 * @return true if at least one mesh is ready for upload
 */
bool MeshBuilder_HasReady(void);

/**
 * Pop a chunk with a ready mesh from the ready queue.
 * The mesh has been built by a worker thread and is ready for GPU upload.
 * Must be called from main thread only (OpenGL context requirement).
 *
 * @return Pointer to chunk with ready mesh, or NULL if none available
 */
Chunk* MeshBuilder_PopReady(void);

/**
 * Get the current size of the work queue (for debugging/UI).
 *
 * @return Number of chunks waiting to be processed
 */
int MeshBuilder_GetQueueSize(void);

/**
 * Get the current size of the ready queue (for debugging/UI).
 *
 * @return Number of chunks with meshes ready for GPU upload
 */
int MeshBuilder_GetReadySize(void);

/**
 * Check if mesh builder is currently processing any chunks.
 * Useful for determining if all work is complete.
 *
 * @return true if workers are busy or queues have items
 */
bool MeshBuilder_IsBusy(void);

#ifdef __cplusplus
}
#endif

#endif // CHUNKMESHBUILDER_H
