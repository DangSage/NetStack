/**
 * Copyright (c) 2021-2022 Sirvoid
 *
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#ifndef S_ENTITY_H
#define S_ENTITY_H

#include "raylib.h"

// Entity types
typedef enum {
    ENTITY_NONE = 0,
    ENTITY_PLAYER = 1,
    ENTITY_FALLING_BLOCK = 2,
    ENTITY_FLUID_SOURCE = 3,
    ENTITY_DUMMY_PLAYER = 4
} EntityType;

typedef struct Entity{
    int ID;
    char type;
    Vector3 position;
    Vector3 rotation;
    Vector3 velocity;       // For physics simulation (falling blocks, projectiles)
    int blockID;            // For falling blocks - which block type
    float lifetime;         // For despawning entities after time
} Entity;

#endif