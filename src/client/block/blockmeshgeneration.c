/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "raylib.h"
#include "rlgl.h"
#include "raymath.h"
#include "block.h"
#include "chunkmesh.h"
#include "blockmeshgeneration.h"

int BFH_verticesI[] = {0, 0};
int BFH_texI[] = {0, 0};
int BFH_colorsI[] = {0, 0};
int BFH_indicesI[] = {0, 0};



Vector3 BlockMesh_GetDirection(BlockFace face) {
    switch (face) {
        case BlockFace_Left:
            return (Vector3){ -1, 0, 0 };
        case BlockFace_Right:
            return (Vector3){ 1, 0, 0 };
        case BlockFace_Bottom:
            return (Vector3){ 0, -1, 0 };
        case BlockFace_Top:
            return (Vector3){ 0, 1, 0 };
        case BlockFace_Back:
            return (Vector3){ 0, 0, -1 };
        case BlockFace_Front:
            return (Vector3){ 0, 0, 1 };
    }
    return (Vector3){ 0, 0, 0 };
}

void BlockMesh_ResetIndexes(void) {
    BFH_verticesI[0] = 0;
    BFH_texI[0] = 0;
    BFH_colorsI[0] = 0;
    BFH_indicesI[0] = 0;
    
    BFH_verticesI[1] = 0;
    BFH_texI[1] = 0;
    BFH_colorsI[1] = 0;
    BFH_indicesI[1] = 0;
}

#if defined(__clang__) || defined(__GNUC__)
__attribute__((no_sanitize("undefined")))
#endif
void BlockMesh_AddFace(unsigned char *vertices, unsigned short *indices, unsigned short *texcoords, unsigned char *colors, BlockFace face, Vector3 pos, Block b, int translucent, int light, int sunlight) {

    Vector3 *facesPosition;

    Vector3 facesPositionBlock[24] = {
        //left
        (Vector3) {b.minBB.x, b.minBB.y, b.minBB.z}, (Vector3) {b.minBB.x, b.maxBB.y, b.maxBB.z},
        (Vector3) {b.minBB.x, b.maxBB.y, b.minBB.z}, (Vector3) {b.minBB.x, b.minBB.y, b.maxBB.z},
        //right
        (Vector3) {b.maxBB.x, b.minBB.y, b.maxBB.z}, (Vector3) {b.maxBB.x, b.maxBB.y, b.minBB.z},
        (Vector3) {b.maxBB.x, b.maxBB.y, b.maxBB.z}, (Vector3) {b.maxBB.x, b.minBB.y, b.minBB.z},
        //top
        (Vector3) {b.minBB.x, b.maxBB.y, b.maxBB.z}, (Vector3) {b.maxBB.x, b.maxBB.y, b.minBB.z},
        (Vector3) {b.minBB.x, b.maxBB.y, b.minBB.z}, (Vector3) {b.maxBB.x, b.maxBB.y, b.maxBB.z},
        //bottom
        (Vector3) {b.minBB.x, b.minBB.y, b.minBB.z}, (Vector3) {b.maxBB.x, b.minBB.y, b.maxBB.z},
        (Vector3) {b.minBB.x, b.minBB.y, b.maxBB.z}, (Vector3) {b.maxBB.x, b.minBB.y, b.minBB.z},
        //front
        (Vector3) {b.minBB.x, b.minBB.y, b.maxBB.z}, (Vector3) {b.maxBB.x, b.maxBB.y, b.maxBB.z},
        (Vector3) {b.minBB.x, b.maxBB.y, b.maxBB.z}, (Vector3) {b.maxBB.x, b.minBB.y, b.maxBB.z},
        //back
        (Vector3) {b.maxBB.x, b.minBB.y, b.minBB.z}, (Vector3) {b.minBB.x, b.maxBB.y, b.minBB.z},
        (Vector3) {b.maxBB.x, b.maxBB.y, b.minBB.z}, (Vector3) {b.minBB.x, b.minBB.y, b.minBB.z}
    };

    Vector3 facesPositionSprite[16] = {
        //left
        (Vector3) {0, 0, 0}, (Vector3) {16, 16, 16},
        (Vector3) {0, 16, 0}, (Vector3) {16, 0, 16},
        //right
        (Vector3) {16, 0, 16}, (Vector3) {0, 16, 0},
        (Vector3) {16, 16, 16}, (Vector3) {0, 0, 0},
        //front
        (Vector3) {0, 0, 16}, (Vector3) {16, 16, 0},
        (Vector3) {0, 16, 16}, (Vector3) {16, 0, 0},
        //back
        (Vector3) {16, 0, 0}, (Vector3) {0, 16, 16},
        (Vector3) {16, 16, 0}, (Vector3) {0, 0, 16}
    };


    if (b.modelType == BlockModelType_Sprite) {
        facesPosition = facesPositionSprite;
    } else {
        facesPosition = facesPositionBlock;
    }

    int texID = b.textures[(int)face];
    
    int textureX = texID % 16 * 16;
    int textureY = texID / 16 * 16;
    
    int faceX4 = ((int)face * 4);
    
    int verticeIndexD3 =  BFH_verticesI[translucent] / 3;

    indices[BFH_indicesI[translucent]++] = verticeIndexD3;
    indices[BFH_indicesI[translucent]++] = verticeIndexD3 + 1;
    indices[BFH_indicesI[translucent]++] = verticeIndexD3 + 2;
    indices[BFH_indicesI[translucent]++] = verticeIndexD3 + 1;
    indices[BFH_indicesI[translucent]++] = verticeIndexD3;
    indices[BFH_indicesI[translucent]++] = verticeIndexD3 + 3;

    for (int i = 0; i < 4; i++) {
        int faceIndex = i + faceX4;
        
        vertices[BFH_verticesI[translucent]++] =  (unsigned char)((facesPosition[faceIndex].x / 16 + pos.x) * 15);
        vertices[BFH_verticesI[translucent]++] =  (unsigned char)((facesPosition[faceIndex].y / 16 + pos.y) * 15);
        vertices[BFH_verticesI[translucent]++] =  (unsigned char)((facesPosition[faceIndex].z / 16 + pos.z) * 15);
        
        if (b.modelType != BlockModelType_Sprite) {
            switch (face) {
                case BlockFace_Bottom:
                    colors[BFH_colorsI[translucent]++] = ((int)fmax(0, (light - 8) << 4)) | (int)fmax(0, sunlight - 8);
                    break;
                case BlockFace_Left:
                case BlockFace_Right:
                    colors[BFH_colorsI[translucent]++] = ((int)fmax(0, (light - 5) << 4)) | (int)fmax(0, sunlight - 5);
                    break;
                case BlockFace_Front:
                case BlockFace_Back:
                    colors[BFH_colorsI[translucent]++] = ((int)fmax(0, (light - 3) << 4)) | (int)fmax(0, sunlight - 3);
                    break;
                default:
                    colors[BFH_colorsI[translucent]++] = (light << 4) | sunlight;
                    break;
            }
        } else {
            colors[BFH_colorsI[translucent]++] = (light << 4) | sunlight;
        }
        
    }

    int iMaxX = textureX + 16;
    int iMaxY = textureY + 16;
    int iMinX = textureX;
    int iMinY = textureY;

    if (b.modelType != BlockModelType_Sprite) {
        if (face == BlockFace_Front || face == BlockFace_Back) {
            iMaxY -= 16 - b.maxBB.y;
            iMinY += b.minBB.y;
            iMaxX -= 16 - b.maxBB.x;
            iMinX += b.minBB.x;
        } else if (face == BlockFace_Left || face == BlockFace_Right) {
            iMaxX -= 16 - b.maxBB.z;
            iMinX += b.minBB.z;
            iMaxY -= 16 - b.maxBB.y;
            iMinY += b.minBB.y;
        } else {
            iMaxX -= 16 - b.maxBB.x;
            iMinX += b.minBB.x;
            iMaxY -= 16 - b.maxBB.z;
            iMinY += b.minBB.z;
        }
    }

    texcoords[BFH_texI[translucent]++] = iMinX;
    texcoords[BFH_texI[translucent]++] = iMaxY;

    texcoords[BFH_texI[translucent]++] = iMaxX;
    texcoords[BFH_texI[translucent]++] = iMinY;

    texcoords[BFH_texI[translucent]++] = iMinX;
    texcoords[BFH_texI[translucent]++] = iMinY;

    texcoords[BFH_texI[translucent]++] = iMaxX;
    texcoords[BFH_texI[translucent]++] = iMaxY;
}

// Add a greedy-meshed face (variable width x height quad)
void BlockMesh_AddGreedyQuad(
    unsigned char *vertices, unsigned short *indices, unsigned short *texcoords, unsigned char *colors,
    BlockFace face, Vector3 pos, Block b, int translucent,
    int light, int sunlight, int width, int height
) {
    Vector3 faceDir = BlockMesh_GetDirection(face);
    int texID = b.textures[(int)face];
    int textureX = texID % 16 * 16;
    int textureY = texID / 16 * 16;

    // Calculate quad corners based on face direction
    // Match the original BlockMesh_AddFace vertex order exactly
    Vector3 v0, v1, v2, v3;

    switch (face) {
        case BlockFace_Left:   // X- (YZ plane)
            // Original: {0, 0, 0}, {0, 16, 16}, {0, 16, 0}, {0, 16, 16}
            v0 = (Vector3){pos.x, pos.y, pos.z};
            v1 = (Vector3){pos.x, pos.y + width, pos.z + height};
            v2 = (Vector3){pos.x, pos.y + width, pos.z};
            v3 = (Vector3){pos.x, pos.y, pos.z + height};
            break;
        case BlockFace_Right:  // X+ (YZ plane)
            // Original: {16, 0, 16}, {16, 16, 0}, {16, 16, 16}, {16, 0, 0}
            v0 = (Vector3){pos.x + 1, pos.y, pos.z + height};
            v1 = (Vector3){pos.x + 1, pos.y + width, pos.z};
            v2 = (Vector3){pos.x + 1, pos.y + width, pos.z + height};
            v3 = (Vector3){pos.x + 1, pos.y, pos.z};
            break;
        case BlockFace_Top:    // Y+ (XZ plane)
            // Original: {0, 16, 16}, {16, 16, 0}, {0, 16, 0}, {16, 16, 16}
            v0 = (Vector3){pos.x, pos.y + 1, pos.z + width};
            v1 = (Vector3){pos.x + height, pos.y + 1, pos.z};
            v2 = (Vector3){pos.x, pos.y + 1, pos.z};
            v3 = (Vector3){pos.x + height, pos.y + 1, pos.z + width};
            break;
        case BlockFace_Bottom: // Y- (XZ plane)
            // Original: {0, 0, 0}, {16, 0, 16}, {0, 0, 16}, {16, 0, 0}
            v0 = (Vector3){pos.x, pos.y, pos.z};
            v1 = (Vector3){pos.x + height, pos.y, pos.z + width};
            v2 = (Vector3){pos.x, pos.y, pos.z + width};
            v3 = (Vector3){pos.x + height, pos.y, pos.z};
            break;
        case BlockFace_Front:  // Z+ (XY plane)
            // Original: {0, 0, 16}, {16, 16, 16}, {0, 16, 16}, {16, 0, 16}
            v0 = (Vector3){pos.x, pos.y, pos.z + 1};
            v1 = (Vector3){pos.x + width, pos.y + height, pos.z + 1};
            v2 = (Vector3){pos.x, pos.y + height, pos.z + 1};
            v3 = (Vector3){pos.x + width, pos.y, pos.z + 1};
            break;
        case BlockFace_Back:   // Z- (XY plane)
            // Original: {16, 0, 0}, {0, 16, 0}, {16, 16, 0}, {0, 0, 0}
            v0 = (Vector3){pos.x + width, pos.y, pos.z};
            v1 = (Vector3){pos.x, pos.y + height, pos.z};
            v2 = (Vector3){pos.x + width, pos.y + height, pos.z};
            v3 = (Vector3){pos.x, pos.y, pos.z};
            break;
    }

    // Add indices
    int verticeIndexD3 = BFH_verticesI[translucent] / 3;
    indices[BFH_indicesI[translucent]++] = verticeIndexD3;
    indices[BFH_indicesI[translucent]++] = verticeIndexD3 + 1;
    indices[BFH_indicesI[translucent]++] = verticeIndexD3 + 2;
    indices[BFH_indicesI[translucent]++] = verticeIndexD3 + 1;
    indices[BFH_indicesI[translucent]++] = verticeIndexD3;
    indices[BFH_indicesI[translucent]++] = verticeIndexD3 + 3;

    // Calculate lighting color based on face direction
    unsigned char lightColor;
    switch (face) {
        case BlockFace_Bottom:
            lightColor = (((int)fmax(0, light - 8)) << 4) | (int)fmax(0, sunlight - 8);
            break;
        case BlockFace_Left:
        case BlockFace_Right:
            lightColor = (((int)fmax(0, light - 5)) << 4) | (int)fmax(0, sunlight - 5);
            break;
        case BlockFace_Front:
        case BlockFace_Back:
            lightColor = (((int)fmax(0, light - 3)) << 4) | (int)fmax(0, sunlight - 3);
            break;
        default: // Top
            lightColor = (light << 4) | sunlight;
            break;
    }

    // Add vertices (4 corners)
    Vector3 verts[4] = {v0, v1, v2, v3};
    for (int i = 0; i < 4; i++) {
        // Clamp to valid range before multiplication to avoid overflow
        float x = fmin(16.0f, fmax(0.0f, verts[i].x));
        float y = fmin(16.0f, fmax(0.0f, verts[i].y));
        float z = fmin(16.0f, fmax(0.0f, verts[i].z));

        vertices[BFH_verticesI[translucent]++] = (unsigned char)(x * 15);
        vertices[BFH_verticesI[translucent]++] = (unsigned char)(y * 15);
        vertices[BFH_verticesI[translucent]++] = (unsigned char)(z * 15);
        colors[BFH_colorsI[translucent]++] = lightColor;
    }

    // Add texture coordinates - stretch texture across merged quad (no tiling for now)
    int iMaxX = textureX + 16;
    int iMaxY = textureY + 16;
    int iMinX = textureX;
    int iMinY = textureY;

    texcoords[BFH_texI[translucent]++] = iMinX;
    texcoords[BFH_texI[translucent]++] = iMaxY;
    texcoords[BFH_texI[translucent]++] = iMaxX;
    texcoords[BFH_texI[translucent]++] = iMinY;
    texcoords[BFH_texI[translucent]++] = iMinX;
    texcoords[BFH_texI[translucent]++] = iMinY;
    texcoords[BFH_texI[translucent]++] = iMaxX;
    texcoords[BFH_texI[translucent]++] = iMaxY;
}

