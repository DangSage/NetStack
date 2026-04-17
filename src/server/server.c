/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define ENET_IMPLEMENTATION
#include "enet.h"
#include "raylib.h"
#include "server.h"
#include "networkhandler.h"
#include "../common/logger.h"


#define MAX_CLIENTS 64

// Debug logging flags (0 = off, 1 = on)
int Server_VerbosePacketLogging = 0;

// Thread-safe outgoing packet queue
pthread_mutex_t outgoing_mutex;
OutgoingPacket *outgoingQueueHead = NULL;
OutgoingPacket *outgoingQueueTail = NULL;
int outgoingQueueCount = 0;

static int serverPort = 25565;

void Server_SetPort(int port) {
    if (port > 0 && port <= 65535) {
        serverPort = port;
    }
}

void *Server_Init(void *state) {

    Logger_Log("[SERVER] Initializing ENet server...\n");
    enet_initialize();

    // Initialize outgoing packet queue mutex
    pthread_mutex_init(&outgoing_mutex, NULL);

    Server_Do((int*)state);

    // Cleanup mutex after server stops
    pthread_mutex_destroy(&outgoing_mutex);
    enet_deinitialize();

    return NULL;
}

void Server_Do(int *state) {
    printf("[SERVER] Server_Do called with state=%p\n", (void*)state);
    fflush(stdout);

    ENetAddress address = {0};
    address.host = ENET_HOST_ANY;
    address.port = serverPort;

    printf("[SERVER] Attempting to bind to port %d...\n", address.port);
    fflush(stdout);
    Logger_Log(TextFormat("[SERVER] Attempting to bind to port %d...\n", address.port));
    ENetHost * server = enet_host_create(&address, MAX_CLIENTS, 1, 0, 0);
    if (server == NULL) {
        printf("[SERVER] ERROR: Failed to create ENet server!\n");
        fflush(stdout);
        Logger_Log("[SERVER] ERROR: Failed to create ENet server!\n");
        Logger_Log("[SERVER] This usually means:\n");
        Logger_Log("[SERVER]   - Port 25565 is already in use\n");
        Logger_Log("[SERVER]   - Insufficient permissions\n");
        Logger_Log("[SERVER]   - System resource limits reached\n");
        return;
    }
    printf("[SERVER] ENet server listening on port %d (max %d clients)\n",
               address.port, MAX_CLIENTS);
    fflush(stdout);
    Logger_Log(TextFormat("[SERVER] ENet server listening on port %d (max %d clients)\n",
               address.port, MAX_CLIENTS));

    ENetEvent event;
    static int iter = 0;
    
    while (*state != -1) {
        iter++;
        if (Server_VerbosePacketLogging && (iter <= 20 || iter % 1000 == 0)) {
            LOG_DEBUG(NETWORK, "Loop iteration %d", iter);
        }
        while (enet_host_service(server, &event, 33) > 0) {
            if (Server_VerbosePacketLogging) {
                LOG_DEBUG(NETWORK, "Event type: %d", event.type);
            }
            switch (event.type) {
                case ENET_EVENT_TYPE_CONNECT:
                    LOG_INFO(NETWORK, "New ENet connection from %x:%u",
                             event.peer->address.host, event.peer->address.port);
                    event.peer->data = Network_InitPlayer(event.peer, false);
                    Network_Connect(event.peer->data);
                    break;

                case ENET_EVENT_TYPE_RECEIVE:
                     if (Server_VerbosePacketLogging) {
                         LOG_DEBUG(NETWORK, "Received packet: opcode=%d size=%zu bytes",
                                 ((unsigned char*)event.packet->data)[0], event.packet->dataLength);
                     }
                    Network_Receive(event.peer->data, (unsigned char*)event.packet->data, event.packet->dataLength);
                    enet_packet_destroy(event.packet);
                    break;

                case ENET_EVENT_TYPE_DISCONNECT:
                    Logger_Log("[SERVER] Client disconnected (normal disconnect)\n");
                    Network_Disconnect(event.peer->data);
                    break;

                case ENET_EVENT_TYPE_DISCONNECT_TIMEOUT:
                    Logger_Log("[SERVER] Client disconnected (timeout)\n");
                    Network_Disconnect(event.peer->data);
                    break;

                case ENET_EVENT_TYPE_NONE:
                    break;
            }
            enet_host_flush(server);
        }
        
        // Process outgoing packet queue (thread-safe)
        pthread_mutex_lock(&outgoing_mutex);
        while (outgoingQueueHead != NULL) {
            OutgoingPacket *op = outgoingQueueHead;
            outgoingQueueHead = op->next;
            outgoingQueueCount--;
            if (Server_VerbosePacketLogging) LOG_INFO(NETWORK, "Dequeued packet, remaining: %d", outgoingQueueCount);
            if (outgoingQueueHead == NULL) {
                outgoingQueueTail = NULL;
            }
            
            ENetPacket *epacket = enet_packet_create(op->packet, op->length, ENET_PACKET_FLAG_RELIABLE);
            enet_peer_send(op->peer, 0, epacket);
            MemFree(op->packet);
            MemFree(op);
        }
        if (outgoingQueueHead == NULL) {
            enet_host_flush(server);
        }
        pthread_mutex_unlock(&outgoing_mutex);
    }
    
    // Cleanup any remaining packets in the queue
    pthread_mutex_lock(&outgoing_mutex);
    while (outgoingQueueHead != NULL) {
        OutgoingPacket *op = outgoingQueueHead;
        outgoingQueueHead = op->next;
        outgoingQueueCount--;
        MemFree(op->packet);
        MemFree(op);
    }
    outgoingQueueTail = NULL;
    pthread_mutex_unlock(&outgoing_mutex);

    enet_host_destroy(server);
    enet_deinitialize();
}

void Server_Send(void *peer, unsigned char* packet, int length) {
    // Log packets to file (skip entity teleport - opcode 4, sent for position updates)
    if (Server_VerbosePacketLogging && packet[0] != 2) {
        LOG_DEBUG(NETWORK, "Sending packet: opcode=%d size=%d bytes", packet[0], length);
    }
    
    // Queue packet for thread-safe sending in server thread
    pthread_mutex_lock(&outgoing_mutex);
    
    OutgoingPacket *outgoing = MemAlloc(sizeof(OutgoingPacket));
    outgoing->peer = peer;
    outgoing->packet = MemAlloc(length);
    memcpy(outgoing->packet, packet, length);
    outgoing->length = length;
    outgoing->next = NULL;
    
    if (outgoingQueueTail == NULL) {
        outgoingQueueHead = outgoingQueueTail = outgoing;
    } else {
        outgoingQueueTail->next = outgoing;
        outgoingQueueTail = outgoing;
    }
    outgoingQueueCount++;
    if (Server_VerbosePacketLogging) LOG_INFO(NETWORK, "Queued packet, queue size: %d", outgoingQueueCount);
    
    pthread_mutex_unlock(&outgoing_mutex);
}
