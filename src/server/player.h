/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#ifndef S_PLAYER_H
#define S_PLAYER_H

#include "raylib.h"
#include "entity.h"

typedef struct Player {
    unsigned char id;
    void *peerPtr;
    char *name;
    int drawDistance;
    bool isWeb;
    bool disconnected;
    bool noclip;        // Admin: noclip mode
    Vector3 position;   // Cached position for easy access
} Player;

void Player_UpdatePositionRotation(Player* player, Vector3 position, Vector3 rotation);
void Player_Teleport(Player* player, Vector3 position, Vector3 rotation);
void Player_LoadChunks(Player* player);
bool Player_ValidatePosition(Vector3 position);

#endif