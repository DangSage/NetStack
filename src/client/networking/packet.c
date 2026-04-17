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
#include "packet.h"
#include "networkhandler.h"
#include "world.h"
#include "chat.h"
#include "chunk.h"
#include "chunkmeshgeneration.h"
#include "../../common/logger.h"
#include "../player.h"

#define PACKET_STRING_SIZE 64

unsigned char *Packet_data;

// Packet lengths for SENDING (client -> server)
int Packet_Lengths[256] = {
    67, //0 - Identification (1 + 2 + 64)
    14, //1 - SetBlock (1 + 1 + 4*3)
    15, //2 - PlayerPosition (1 + 4*3 + 2)
    65, //3 - SendMessage (1 + 64)
    2,  //4 - SetDrawDistance (1 + 1)
    65, //5 - Message (1 + 64)
};
int PingCalculation_oldTime = 0;

int Packet_GetLength(unsigned char opcode) {
    return Packet_Lengths[opcode];
}

/*-------------------------------------------------------------------------------------------------------*
*-------------------------------------------Packets Readers----------------------------------------------*
*--------------------------------------------------------------------------------------------------------*/
int PacketReader_index = 1;

unsigned char Packet_ReadByte(void) {
    return Packet_data[PacketReader_index++];
}

char Packet_ReadSByte(void) {
    return Packet_data[PacketReader_index++];
}

short Packet_ReadShort(void) {
    short value = (short)(Packet_data[PacketReader_index] << 8 | Packet_data[PacketReader_index + 1]); 
    PacketReader_index += 2;
    return value;
}

unsigned short Packet_ReadUShort(void) {
    unsigned short value = (unsigned short)(Packet_data[PacketReader_index] << 8 | Packet_data[PacketReader_index + 1]); 
    PacketReader_index += 2;
    return value;
}

int Packet_ReadInt(void) {
    // Cast to unsigned to avoid signed overflow during shift
    unsigned int value = ((unsigned int)Packet_data[PacketReader_index] << 24) |
                        ((unsigned int)Packet_data[PacketReader_index + 1] << 16) |
                        ((unsigned int)Packet_data[PacketReader_index + 2] << 8) |
                        ((unsigned int)Packet_data[PacketReader_index + 3]);
    PacketReader_index += 4;
    return (int)value;
}

char *Packet_ReadString(void) {
    char *string = MemAlloc(PACKET_STRING_SIZE + 1);
    
    for (int i = 0; i < PACKET_STRING_SIZE; i++) {
        string[i] = Packet_data[PacketReader_index++];
    }
    
    string[PACKET_STRING_SIZE] = 0;

    if (Packet_data[0] == 5) {
        char hex[31];
        int pos = 0;
        for (int i = 0; i < 10 && pos < sizeof(hex) - 3; i++) {
            pos += snprintf(hex + pos, sizeof(hex) - pos, "%02x ", (unsigned char)string[i]);
        }
        LOG_TRACE(NETWORK, "Packet_ReadString: first 10 bytes of raw data: %s", hex);
    }

    return string;
}


unsigned char* Packet_ReadArray(int size) {
    unsigned char *arr = MemAlloc(size);
    memcpy(arr, &Packet_data[PacketReader_index], size);
    PacketReader_index += size;
    return arr;
}

/*-------------------------------------------------------------------------------------------------------*
*-------------------------------------------Packets Writer-----------------------------------------------*
*--------------------------------------------------------------------------------------------------------*/
int PacketWriter_index = 0;

void Packet_WriteByte(unsigned char *packet, unsigned char value) {
    packet[PacketWriter_index++] = value;
}

void Packet_WriteSByte(unsigned char *packet, char value) {
    packet[PacketWriter_index++] = value;
}

void Packet_WriteShort(unsigned char *packet, short value) {
    packet[PacketWriter_index++] = (char)(value >> 8);
	packet[PacketWriter_index++] = (char)(value);
}

void Packet_WriteUShort(unsigned char *packet, unsigned short value) {
    packet[PacketWriter_index++] = (char)(value >> 8);
	packet[PacketWriter_index++] = (char)(value);
}

void Packet_WriteInt(unsigned char *packet, int value) {
    packet[PacketWriter_index++] = (char)(value >> 24);
	packet[PacketWriter_index++] = (char)(value >> 16);
    packet[PacketWriter_index++] = (char)(value >> 8);
    packet[PacketWriter_index++] = (char)(value);
}

void Packet_WriteString(unsigned char *packet, char *string) {
    int length = TextLength(string);
    for (int i = 0; i < PACKET_STRING_SIZE; i++) {
        if (i < length) {
            packet[PacketWriter_index++] = string[i];
        } else {
            packet[PacketWriter_index++] = 0;
        }  
    }
    
}

/*-------------------------------------------------------------------------------------------------------*
*------------------------------------------Packets Received----------------------------------------------*
*--------------------------------------------------------------------------------------------------------*/

void Packet_H_MapInit(void) {
    LOG_INFO(NETWORK, "Received MapInit packet, loading multiplayer world");
    World_LoadMultiplayer();
    LOG_INFO(NETWORK, "World_LoadMultiplayer returned successfully");
}


void Packet_H_LoadChunk(void) {
    printf("[DEBUG] Packet_H_LoadChunk called\n");
    fflush(stdout);
    int x = Packet_ReadInt();
    int y = Packet_ReadInt();
    int z = Packet_ReadInt();
    int length = Packet_ReadUShort();
    printf("[DEBUG] Packet_H_LoadChunk: x=%d, y=%d, z=%d, length=%d\n", x, y, z, length);
    fflush(stdout);
    LOG_DEBUG(NETWORK, "Loading chunk at (%d,%d,%d) compressed_size=%d blocks", x, y, z, length);
    unsigned short* chunkData = (unsigned short*)Packet_ReadArray(length * 2);

    Vector3 position = (Vector3) {x,y,z};
    World_AddChunk(position);
    Chunk* chunk = World_GetChunkAt(position);

    if (chunk == NULL) {
        LOG_ERROR(CHUNK, "Failed to get chunk at (%d,%d,%d) after adding!", x, y, z);
        MemFree(chunkData);
        return;
    }

    Chunk_Decompress(chunk, chunkData, length);

    // Debug: Count non-air blocks
    int nonAirBlocks = 0;
    for (int i = 0; i < CHUNK_SIZE; i++) {
        if (chunk->data[i] != 0) nonAirBlocks++;
    }
    LOG_DEBUG(CHUNK, "Chunk (%d,%d,%d) decompressed: %d non-air blocks (out of %d)",
              x, y, z, nonAirBlocks, CHUNK_SIZE);

    // Mark chunk as generated so collision detection works
    chunk->isMapGenerated = true;

    // Set up basic lighting for multiplayer chunks
    // Full sunlight from top
    for (int i = 0; i < CHUNK_SIZE; i++) {
        chunk->sunlightData[i] = 15;
        chunk->lightData[i] = 0;
    }
    chunk->isLightGenerated = true;

    // Build mesh immediately for multiplayer chunks
    // This ensures collision detection works right away
    Chunk_BuildMesh(chunk);
    
    LOG_DEBUG(CHUNK, "Chunk (%d,%d,%d) READY: isMapGenerated=%d, isLightGenerated=%d, mesh built, non-air=%d/%d",
              x, y, z, chunk->isMapGenerated, chunk->isLightGenerated, nonAirBlocks, CHUNK_SIZE);

    MemFree(chunkData);
}

void Packet_H_UnloadChunk(void) {
    int x = Packet_ReadInt();
    int y = Packet_ReadInt();
    int z = Packet_ReadInt();

    Vector3 position = (Vector3) {x,y,z};
    Chunk* chunk = World_GetChunkAt(position);
    if (chunk != NULL) {
        World_RemoveChunk(chunk);
    }
}

void Packet_H_SetBlock(void) {
    int BlockID = Packet_ReadByte();
    Vector3 position = (Vector3) { Packet_ReadInt(), Packet_ReadInt(), Packet_ReadInt() };
    LOG_DEBUG(NETWORK, "SetBlock: blockID=%d pos=(%.0f,%.0f,%.0f)", BlockID, position.x, position.y, position.z);
    if (BlockID == 5) {
        LOG_WARN(NETWORK, "SetBlock: WARNING - received water block (ID=5) at (%.0f,%.0f,%.0f)", position.x, position.y, position.z);
    }
    World_SetBlock(position, BlockID, false);
}

void Packet_H_SpawnEntity(void) {
    int ID = Packet_ReadUShort();
    int type = Packet_ReadByte();
    int x = Packet_ReadInt();
    int y = Packet_ReadInt();
    int z = Packet_ReadInt();
    Vector3 position = (Vector3) { x / 64.0f, y / 64.0f, z / 64.0f };
    LOG_TRACE(ENTITY, "SpawnEntity: calling World_AddEntity");
    World_AddEntity(ID, type, position, (Vector3) {0, 0, 0});
    LOG_TRACE(ENTITY, "SpawnEntity: World_AddEntity returned");

    // If this is the local player (ID=0), sync player position
    if (ID == 0) {
        LOG_TRACE(ENTITY, "SpawnEntity: setting player.position");
        player.position = position;
    }
    LOG_TRACE(ENTITY, "SpawnEntity: about to return");
}

void Packet_H_DespawnEntity(void) {
    int ID = Packet_ReadUShort();
    LOG_DEBUG(NETWORK, "Despawning entity: ID=%d", ID);
    World_RemoveEntity(ID);
}

void Packet_H_TeleportEntity(void) {
    int ID = Packet_ReadUShort();
    int x = Packet_ReadInt();
    int y = Packet_ReadInt();
    int z = Packet_ReadInt();
    int yaw = Packet_ReadSByte();
    int pitch = Packet_ReadSByte();
    LOG_DEBUG(NETWORK, "Teleporting entity: ID=%d pos=(%.2f,%.2f,%.2f) yaw=%d pitch=%d",
               ID, x/64.0f, y/64.0f, z/64.0f, yaw, pitch);
    World_TeleportEntity(ID, (Vector3) { x / 64.0f, y / 64.0f, z / 64.0f }, (Vector3) {pitch / 128.0f * PI, yaw / 128.0f * PI, 0});
}

void Packet_H_Message(void) {
    char *message = Packet_ReadString();
    LOG_INFO(CHAT, "Received message: '%s'", message);
    
    // Check for noclip status messages from server commands
    if (strcmp(message, "Noclip enabled") == 0) {
        player.noclip = true;
        player.velocity = (Vector3){0, 0, 0};
        LOG_INFO(CHAT, "Noclip enabled via server command");
    } else if (strcmp(message, "Noclip disabled") == 0) {
        player.noclip = false;
        player.velocity = (Vector3){0, 0, 0};
        LOG_INFO(CHAT, "Noclip disabled via server command");
    }
    
    // Hex dump at trace level
    if (logger_get_console_level() >= LOG_LEVEL_TRACE || logger_get_file_level() >= LOG_LEVEL_TRACE) {
        char hex[256];
        int pos = 0;
        for (int i = 0; i < 65 && message[i] != 0 && pos < sizeof(hex) - 4; i++) {
            pos += snprintf(hex + pos, sizeof(hex) - pos, "%02x ", (unsigned char)message[i]);
        }
        LOG_TRACE(CHAT, "Message bytes (hex): %s", hex);
        
        char chars[256];
        pos = 0;
        for (int i = 0; i < 65 && message[i] != 0 && pos < sizeof(chars) - 6; i++) {
            if (message[i] >= 32 && message[i] <= 126) {
                pos += snprintf(chars + pos, sizeof(chars) - pos, "%c", message[i]);
            } else {
                pos += snprintf(chars + pos, sizeof(chars) - pos, "[%02x]", (unsigned char)message[i]);
            }
        }
        LOG_TRACE(CHAT, "Message chars: %s", chars);
    }
    Chat_AddLine(message);  // Chat_AddLine takes ownership, will free when replaced
}

/*-------------------------------------------------------------------------------------------------------*
*--------------------------------------------Packets Sent------------------------------------------------*
*--------------------------------------------------------------------------------------------------------*/
unsigned char *Packet_Identification(unsigned short version, char *name) {
    PacketWriter_index = 0;
    unsigned char *packet = (unsigned char*)MemAlloc(Packet_Lengths[0]);
    Packet_WriteByte(packet, 0);
    Packet_WriteUShort(packet, version);
    Packet_WriteString(packet, name);
    return packet;
}

unsigned char *Packet_SetBlock(unsigned char blockID, Vector3 position) {
    PacketWriter_index = 0;
    unsigned char *packet = (unsigned char*)MemAlloc(Packet_Lengths[1]);
    Packet_WriteByte(packet, 1);
    Packet_WriteByte(packet, blockID);
    Packet_WriteInt(packet, floor(position.x));
    Packet_WriteInt(packet, floor(position.y));
    Packet_WriteInt(packet, floor(position.z));
    return packet;
}

unsigned char *Packet_PlayerPosition(Vector3 position, Vector2 rotation) {
    PacketWriter_index = 0;
    unsigned char *packet = (unsigned char*)MemAlloc(Packet_Lengths[2]);
    Packet_WriteByte(packet, 2);
    Packet_WriteInt(packet, (int)(position.x * 64));
    Packet_WriteInt(packet, (int)(position.y * 64));
    Packet_WriteInt(packet, (int)(position.z * 64));

    // Clamp rotation values to signed byte range (-128 to 127)
    int rot_x = round(rotation.x / PI * 128);
    int rot_y = round(rotation.y / PI * 128);
    if (rot_x < -128) rot_x = -128;
    if (rot_x > 127) rot_x = 127;
    if (rot_y < -128) rot_y = -128;
    if (rot_y > 127) rot_y = 127;

    Packet_WriteSByte(packet, rot_x);
    Packet_WriteSByte(packet, rot_y);
    return packet;
}

unsigned char *Packet_SendMessage(char *message) {
    PacketWriter_index = 0;
    unsigned char *packet = (unsigned char*)MemAlloc(Packet_Lengths[3]);
    Packet_WriteByte(packet, 3);
    Packet_WriteString(packet, message);
    return packet;
}

unsigned char *Packet_SetDrawDistance(unsigned char distance) {
    PacketWriter_index = 0;
    unsigned char *packet = (unsigned char*)MemAlloc(Packet_Lengths[4]);
    Packet_WriteByte(packet, 4);
    Packet_WriteByte(packet, distance);
    return packet;
}