/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#ifndef COMMON_BLOCK_DEF_H
#define COMMON_BLOCK_DEF_H

#include "raylib.h"

typedef enum BlockFace {
    BlockFace_Left,
    BlockFace_Right,
    BlockFace_Top,
    BlockFace_Bottom,
    BlockFace_Front,
    BlockFace_Back
} BlockFace;

typedef enum BlockModelType {
    BlockModelType_Gas,
    BlockModelType_Solid,
    BlockModelType_Sprite
} BlockModelType;

typedef enum BlockLightType {
    BlockLightType_None,
    BlockLightType_Emit
} BlockLightType;

typedef enum BlockRenderType {
    BlockRenderType_Opaque,
    BlockRenderType_Transparent,
    BlockRenderType_Translucent
} BlockRenderType;

typedef enum BlockColliderType {
    BlockColliderType_None,
    BlockColliderType_Solid,
    BlockColliderType_Liquid
} BlockColliderType;

typedef struct Block {
    char name[16];
    int textures[6];
    int modelType;
    int renderType;
    int colliderType;
    int lightType;
    Vector3 minBB;
    Vector3 maxBB;
    bool affectedByGravity;
} Block;

Block Block_GetDefinition(int ID);
void Block_BuildDefinition(void);
Block* Block_Define(int ID, char name[], int topTex, int bottomTex, int sideTex);
void Block_SetTexture(Block *block, BlockFace face, int texIndex);
int Block_GetTexture(Block *block, BlockFace face);
bool Block_IsFullSize(Block *block);

#endif
