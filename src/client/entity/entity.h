/**
 * Copyright (c) 2021-2022 Sirvoid
 *
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#ifndef G_ENTITY_H
#define G_ENTITY_H

#include "raylib.h"
#include "entitymodel.h"
#include <pthread.h>

extern pthread_mutex_t worldMutex;

// Entity types (must match server/src/entity.h)
typedef enum {
    ENTITY_NONE = 0,
    ENTITY_PLAYER = 1,
    ENTITY_FALLING_BLOCK = 2,
    ENTITY_FLUID_SOURCE = 3,
    ENTITY_DUMMY_PLAYER = 4
} EntityType;

typedef enum {
    ENTITY_STATE_FREE,      // Slot available
    ENTITY_STATE_ACTIVE     // Fully initialized, ready to render
} EntityState;

typedef struct Entity{
    char type;
    EntityState state;
    Vector3 position;
    Vector3 rotation;       // Body rotation (yaw around Y axis)
    Vector3 headRotation;   // Head rotation (pitch/yaw for looking)
    EntityModel model;
} Entity;

void Entity_Draw(Entity *entity);
void Entity_Remove(Entity *entity);

#endif