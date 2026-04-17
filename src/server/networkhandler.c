/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include "stb_ds.h"
#include "raylib.h"
#include "player.h"
#include "networkhandler.h"
#include "packet.h"
#include "server.h"
#include "serverwss.h"
#include "world.h"
#include "../common/logger.h"

PacketDefinition packets[256];
int packetsNb = 0;
pthread_mutex_t network_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t snetwork_mutex = PTHREAD_MUTEX_INITIALIZER;
IncomingPacket *incomingPackets = NULL;

void Network_Init(void) {
    pthread_mutex_init(&network_mutex, NULL);
    pthread_mutex_init(&snetwork_mutex, NULL);
    packets[packetsNb++] = (PacketDefinition) {&Packet_H_Identification};
    packets[packetsNb++] = (PacketDefinition) {&Packet_H_SetBlock};
    packets[packetsNb++] = (PacketDefinition) {&Packet_H_PlayerPosition};
    packets[packetsNb++] = (PacketDefinition) {&Packet_H_Message};
    packets[packetsNb++] = (PacketDefinition) {&Packet_H_SetDrawDistance};
    packets[8] = (PacketDefinition) {&Packet_H_GenerateChunk};
}

void* Network_InitPlayer(void* peerPtr, bool isWeb) {
    Player *player = MemAlloc(sizeof(Player));
    memset(player, 0, sizeof(Player));
    player->peerPtr = peerPtr;
    player->drawDistance = 3;
    player->isWeb = isWeb;
    player->disconnected = false;
    return (void*)player;
}

void Network_Connect(void *playerPtr) {
}

void Network_Disconnect(void *playerPtr) {
    Player *player = (Player*)playerPtr;

    Logger_Log(TextFormat("%s disconnected.\n", player->name ? player->name : "Unknown"));
    player->disconnected = true;
}

void Network_ReadIncomingPackets(void) {
    while (true) {
        IncomingPacket packet;

        // Lock while checking and removing from queue
        pthread_mutex_lock(&network_mutex);
        int queue_size = arrlen(incomingPackets);
        if (queue_size == 0) {
            pthread_mutex_unlock(&network_mutex);
            return;
        }

        // Copy packet data and remove from queue while locked
        packet = incomingPackets[0];
        arrdel(incomingPackets, 0);
        pthread_mutex_unlock(&network_mutex);

        printf("[NETWORK] Processing packet opcode=%d queue_size_before=%d\n", packet.data[0], queue_size);
        fflush(stdout);
        LOG_DEBUG(NETWORK, "Processing packet opcode=%d queue_size_before=%d", packet.data[0], queue_size);
        // Process packet outside the lock (safe - we own this data now)
        Packet_player = (Player*)packet.playerPtr;
        Packet_data = packet.data;
        PacketReader_index = 1;
        if (Packet_data[0] < packetsNb) {
            (*packets[Packet_data[0]].handler)();
        }
        free(packet.data);
    }
}

void Network_Receive(void *playerPtr, unsigned char* data, int dataLength) {
    pthread_mutex_lock(&network_mutex);

    IncomingPacket packet;
    packet.data = malloc(dataLength);
    memcpy(packet.data, data, dataLength);
    packet.playerPtr = playerPtr;
    arrput(incomingPackets, packet);
    int queue_size = arrlen(incomingPackets);
    printf("[NETWORK] Queued packet opcode=%d size=%d queue_size=%d\n", data[0], dataLength, queue_size);
    fflush(stdout);
    LOG_DEBUG(NETWORK, "Queued packet opcode=%d size=%d queue_size=%d", data[0], dataLength, queue_size);

    pthread_mutex_unlock(&network_mutex);
}

void Network_Send(void *playerPtr, unsigned char* packet) {
    Player *player = (Player*)playerPtr;
    int packetLength = Packet_GetLength(packet[0]);
    if (packetLength == 0) packetLength = Packet_LastDynamicLength;

    if(player->isWeb == false) {
        Server_Send(player->peerPtr, packet, packetLength);
    } else {
        #if defined(SERVER_WEB_SUPPORT)
        ServerWSS_Send(player->peerPtr, packet, packetLength);
        #endif
    }

}

