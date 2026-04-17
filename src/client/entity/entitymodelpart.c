/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#include <string.h>
#include "raylib.h"
#include "raymath.h"
#include "entitymodelpart.h"

int vCount = 0;
int tCount = 0;
int cCount = 0;

void EntityModelPart_GetFacesPosition(BoundingBox BB, Vector3 *facesPosition) {
    Vector3 nFacesPosition[36] = {
        {BB.min.x, BB.min.y, BB.min.z}, {BB.min.x, BB.max.y, BB.max.z},
        {BB.min.x, BB.max.y, BB.min.z}, {BB.min.x, BB.max.y, BB.max.z},
        {BB.min.x, BB.min.y, BB.min.z}, {BB.min.x, BB.min.y, BB.max.z},
        {BB.max.x, BB.min.y, BB.max.z}, {BB.max.x, BB.max.y, BB.min.z},
        {BB.max.x, BB.max.y, BB.max.z}, {BB.max.x, BB.max.y, BB.min.z}, 
        {BB.max.x, BB.min.y, BB.max.z}, {BB.max.x, BB.min.y, BB.min.z},
        {BB.min.x, BB.max.y, BB.max.z}, {BB.max.x, BB.max.y, BB.min.z},
        {BB.min.x, BB.max.y, BB.min.z}, {BB.max.x, BB.max.y, BB.min.z},
        {BB.min.x, BB.max.y, BB.max.z}, {BB.max.x, BB.max.y, BB.max.z},
        {BB.min.x, BB.min.y, BB.min.z}, {BB.max.x, BB.min.y, BB.max.z},
        {BB.min.x, BB.min.y, BB.max.z}, {BB.max.x, BB.min.y, BB.max.z},
        {BB.min.x, BB.min.y, BB.min.z}, {BB.max.x, BB.min.y, BB.min.z},
        {BB.min.x, BB.min.y, BB.max.z}, {BB.max.x, BB.max.y, BB.max.z},
        {BB.min.x, BB.max.y, BB.max.z}, {BB.max.x, BB.max.y, BB.max.z},
        {BB.min.x, BB.min.y, BB.max.z}, {BB.max.x, BB.min.y, BB.max.z},
        {BB.max.x, BB.min.y, BB.min.z}, {BB.min.x, BB.max.y, BB.min.z},
        {BB.max.x, BB.max.y, BB.min.z}, {BB.min.x, BB.max.y, BB.min.z},
        {BB.max.x, BB.min.y, BB.min.z}, {BB.min.x, BB.min.y, BB.min.z}
    };
    memcpy(facesPosition, nFacesPosition, 36 * sizeof(Vector3));
}

void EntityModelPart_AddFace(Mesh *mesh, int face, BoundingBox box, Rectangle uvs, Vector2 textureSize) {
    Vector3 facesPosition[36] = {0};
    EntityModelPart_GetFacesPosition(box, facesPosition);

    int texI = 0;
    unsigned char lightning = 255;

    switch (face) {
        case 0:
        case 1:
            lightning = 150;
            break;
        case 2:
            lightning = 255;
            break;
        case 3:
            lightning = 100;
            break;
        case 4:
        case 5:
            lightning = 200;
            break;
    }

    for (int i = 0; i < 6; i++) {
        int faceIndex = i + face * 6;
        
        if (vCount + 2 >= mesh->vertexCount * 3) {
            return;
        }
        
        mesh->vertices[vCount++] = facesPosition[faceIndex].x / 16;
        mesh->vertices[vCount++] = facesPosition[faceIndex].y / 16;
        mesh->vertices[vCount++] = facesPosition[faceIndex].z / 16;
        
        if (mesh->colors) {
            mesh->colors[cCount++] = lightning;
            mesh->colors[cCount++] = lightning;
            mesh->colors[cCount++] = lightning;
            mesh->colors[cCount++] = 255;
        } else {
            cCount += 4;
        }

        float minX = uvs.x;
        float minY = uvs.y;
        float maxX = uvs.x + uvs.width;
        float maxY = uvs.y + uvs.height;

        float texCoords[12] = {
            maxX, maxY,  minX, minY,  maxX, minY,
            minX, minY,  maxX, maxY,  minX, maxY
        };

        if (tCount + 2 > mesh->vertexCount * 2) {
            return;
        }
        
        mesh->texcoords[tCount++] = texCoords[texI++] / textureSize.x;
        mesh->texcoords[tCount++] = texCoords[texI++] / textureSize.y;
    }
}

int EntityModelPart_Build(EntityModelPart *part, BoundingBox box, Rectangle *uvs, Vector2 textureSize, Vector3 position) {
    Mesh *mesh = &part->mesh;

    memset(mesh, 0, sizeof(Mesh));

    int triangles = 12;

    mesh->vertexCount = triangles * 3;
    mesh->triangleCount = triangles;

    mesh->vertices = (float*)MemAlloc(mesh->vertexCount * sizeof(float) * 3);
    mesh->texcoords = (float*)MemAlloc(mesh->vertexCount * sizeof(float) * 2);
    mesh->colors = (unsigned char*)MemAlloc(mesh->vertexCount * 4);

    vCount = 0;
    tCount = 0;
    cCount = 0;
    for (int i = 0; i < 6; i++) {
        EntityModelPart_AddFace(mesh, i, box, uvs[i], textureSize);
    }

    UploadMesh(mesh, false);

    part->position = position;
    part->rotation = (Vector3) {0, 0, 0};
    return 0;
}
