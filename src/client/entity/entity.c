/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#include <stddef.h>
#include <math.h>
#include <stdbool.h>
#include "raylib.h"
#include "raymath.h"
#include "entity.h"

void Entity_Draw(Entity *entity) {
    EntityModel *model = &entity->model;
    
    if (entity->type == 0) {
        return;
    }
    
    if (model == NULL || model->parts == NULL || model->amountParts <= 0) {
        return;
    }
    
    for (int i = 0; i < model->amountParts; i++) {
        EntityModelPart *part = &model->parts[i];
        if (part == NULL) continue;
        
        if (part->mesh.vaoId == 0) {
            continue;
        }

        Vector3 partRotation = entity->rotation;
        if (part->type == PartType_Head) {
            partRotation = entity->headRotation;
        }

        Matrix drawMatrix = (Matrix) {1,0,0,0,
                                      0,1,0,0,
                                      0,0,1,0,
                                      0,0,0,1};

        drawMatrix = MatrixMultiply(drawMatrix, MatrixRotateXYZ(partRotation));

        drawMatrix.m12 += part->position.x / 16;
        drawMatrix.m13 += part->position.y / 16;
        drawMatrix.m14 += part->position.z / 16;

        drawMatrix = MatrixMultiply(drawMatrix, MatrixRotateXYZ(entity->rotation));

        drawMatrix.m12 += entity->position.x;
        drawMatrix.m13 += entity->position.y;
        drawMatrix.m14 += entity->position.z;
        
        DrawMesh(part->mesh, model->mat, drawMatrix);
    }
}

void Entity_Remove(Entity *entity) {
    if (entity->type == 0) return;
    entity->type = 0;
    entity->state = ENTITY_STATE_FREE;
}
