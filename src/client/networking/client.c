/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#if !defined(PLATFORM_WEB)

#define ENET_IMPLEMENTATION

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include "enet.h"
#include "client.h"
#include "networkhandler.h"
#include "../../common/logger.h"

#define CLIENT_TIMEOUT 5000

static ENetPeer* peer = NULL;
static pthread_mutex_t peer_mutex = PTHREAD_MUTEX_INITIALIZER;

void *Client_Init(void *state) {

    LOG_INFO(NETWORK, "Initializing network client...");
    enet_initialize();

    Network_Internal_Client_Send = &Client_Send;
    Client_Do((int*)state);

    enet_deinitialize();

    return NULL;
}

void Client_Do(int *state) {

    ENetHost* client = { 0 };
    client = enet_host_create(NULL, 1, 1, 0, 0);
    if (client == NULL) {
        Network_LastError = NETWORK_ERROR_CONNECTION_FAILED;
        LOG_ERROR(NETWORK, "Couldn't create client. %s",
               Network_GetErrorString(Network_LastError));
        return;
    }
    LOG_DEBUG(NETWORK, "Client host created successfully");

    ENetAddress address = { 0 };
    ENetEvent event = { 0 };

    enet_address_set_host(&address, Network_ip);
    address.port = Network_port;

    LOG_INFO(NETWORK, "Attempting connection to %s:%d (timeout: %dms)...",
           Network_ip, Network_port, CLIENT_TIMEOUT);

    pthread_mutex_lock(&peer_mutex);
    peer = enet_host_connect(client, &address, 1, 0);
    pthread_mutex_unlock(&peer_mutex);

    if (peer == NULL) {
        Network_LastError = NETWORK_ERROR_NULL_PEER;
        LOG_ERROR(NETWORK, "Failed to create peer. %s",
               Network_GetErrorString(Network_LastError));
        enet_host_destroy(client);
        char errorMsg[256];
        snprintf(errorMsg, sizeof(errorMsg), "Failed to create peer - %s", Network_GetErrorString(Network_LastError));
        Network_Disconnect(errorMsg);
        return;
    }

    LOG_DEBUG(NETWORK, "ENet peer created, waiting for connection...");

    Network_Init();

    if (enet_host_service(client, &event, CLIENT_TIMEOUT) > 0 &&
        event.type == ENET_EVENT_TYPE_CONNECT) {
        Network_LastError = NETWORK_ERROR_NONE;
        Network_Connect();
        LOG_INFO(NETWORK, "Connection succeeded to %s:%d", Network_ip, Network_port);
    } else {
        Network_LastError = NETWORK_ERROR_CONNECTION_TIMEOUT;
        pthread_mutex_lock(&peer_mutex);
        enet_peer_reset(peer);
        peer = NULL;
        pthread_mutex_unlock(&peer_mutex);
        enet_host_destroy(client);
        LOG_ERROR(NETWORK, "Connection failed to %s:%d - %s",
               Network_ip, Network_port, Network_GetErrorString(Network_LastError));
        char errorMsg[256];
        snprintf(errorMsg, sizeof(errorMsg), "Connection failed to %s:%d - %s",
                 Network_ip, Network_port, Network_GetErrorString(Network_LastError));
        Network_Disconnect(errorMsg);
        return;
    }

    uint8_t disconnected = false;
    
    //read events
    while (*state != -1) {
        while (enet_host_service(client, &event, 33) > 0) {
            switch (event.type) {
                case ENET_EVENT_TYPE_RECEIVE:
                    {
                        unsigned char opcode = ((unsigned char*)event.packet->data)[0];
                        // Log packets to file (skip entity teleport packets - opcode 4, sent for position updates)
                        if (Network_VerbosePacketLogging && opcode != 4) {
                            LOG_DEBUG(NETWORK, "Received packet: opcode=%d size=%zu bytes",
                                    opcode, event.packet->dataLength);
                        }
                        Network_Receive((unsigned char*)event.packet->data, event.packet->dataLength);
                        enet_packet_destroy(event.packet);
                    }
                    break;

                case ENET_EVENT_TYPE_DISCONNECT:
                    Network_LastError = NETWORK_ERROR_PEER_RESET;
                    LOG_INFO(NETWORK, "Disconnected from server (normal disconnect) - %s",
                           Network_GetErrorString(Network_LastError));
                    Network_Disconnect(NULL);
                    disconnected = true;
                    break;

                case ENET_EVENT_TYPE_DISCONNECT_TIMEOUT:
                    Network_LastError = NETWORK_ERROR_DISCONNECT_TIMEOUT;
                    LOG_WARN(NETWORK, "Disconnected from server (timeout) - %s",
                           Network_GetErrorString(Network_LastError));
                    Network_Disconnect(NULL);
                    disconnected = true;
                    break;

                default:
                    break;
            }
        }
    }

    pthread_mutex_lock(&peer_mutex);
    if (!disconnected && peer != NULL) {
        enet_peer_disconnect_now(peer, 0);
        enet_peer_reset(peer);
    }
    peer = NULL;
    pthread_mutex_unlock(&peer_mutex);

    enet_host_destroy(client);

    *state = 0;
    Network_connectedToServer = false;
}

void Client_Send(unsigned char* packet, int packetLength) {
    // Validate input
    if (packet == NULL || packetLength <= 0) {
        Network_LastError = NETWORK_ERROR_INVALID_PACKET;
        LOG_ERROR(NETWORK, "Cannot send invalid packet");
        return;
    }

    pthread_mutex_lock(&peer_mutex);
    if (peer == NULL) {
        pthread_mutex_unlock(&peer_mutex);
        Network_LastError = NETWORK_ERROR_NULL_PEER;
        LOG_ERROR(NETWORK, "Cannot send packet, peer is NULL");
        return;
    }

    // Log packets to file (skip position packets - opcode 2)
    if (Network_VerbosePacketLogging && packet[0] != 2) {
        LOG_DEBUG(NETWORK, "Sending packet: opcode=%d size=%d bytes", packet[0], packetLength);
    }

    ENetPacket *epacket = enet_packet_create(packet, packetLength, ENET_PACKET_FLAG_RELIABLE);
    if (epacket == NULL) {
        pthread_mutex_unlock(&peer_mutex);
        Network_LastError = NETWORK_ERROR_MEMORY_ALLOCATION;
        LOG_ERROR(NETWORK, "Failed to create packet");
        return;
    }

    enet_peer_send(peer, 0, epacket);
    pthread_mutex_unlock(&peer_mutex);
}

#endif
