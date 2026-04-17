/**
 * Copyright (c) 2021-2022 Sirvoid
 *
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <math.h>
#include <string.h>
#include <unistd.h>
#include "stb_ds.h"
#include "raylib.h"
#include "networkhandler.h"
#include "packet.h"
#include "screens.h"
#include "world.h"
#include "gamestate.h"
#include "../../common/logger.h"

PacketDefinition packets[256];
int Network_connectedToServer = 0;
void (*Network_Internal_Client_Send)(unsigned char*, int);
void (*Network_Internal_Client_Disconnect)(void);

unsigned char* *queuedData = NULL;
int packetsNb;

int Network_ping = 0;
int Network_threadState = 0;
pthread_t Network_clientThread = 0;
char *Network_name = "Sudo";
char *Network_ip = "127.0.0.1";
char *Network_fullAddress = "127.0.0.1:25565";
int Network_port = 25565;

// Flag to prevent multiple disconnect calls
static bool networkDisconnecting = false;

// Debug logging flags (0 = off, 1 = on)
int Network_VerbosePacketLogging = 0;

// Network error tracking
NetworkError Network_LastError = NETWORK_ERROR_NONE;
char Network_lastErrorMsg[256] = "";

pthread_mutex_t queue_mutex = PTHREAD_MUTEX_INITIALIZER;
static int queue_mutex_initialized = 0;

// Maximum packet queue size to prevent memory exhaustion
#define MAX_PACKET_QUEUE_SIZE 1000

void Network_Init(void) {
    // Initialize mutex if not already done (for non-static initialization platforms)
    if (!queue_mutex_initialized) {
        pthread_mutex_init(&queue_mutex, NULL);
        queue_mutex_initialized = 1;
    }

    packetsNb = 0;
    packets[packetsNb++] = (PacketDefinition) {&Packet_H_MapInit}; //0
    packets[packetsNb++] = (PacketDefinition) {&Packet_H_LoadChunk}; //1
    packets[packetsNb++] = (PacketDefinition) {&Packet_H_SetBlock}; //2
    packets[packetsNb++] = (PacketDefinition) {&Packet_H_SpawnEntity}; //3
    packets[packetsNb++] = (PacketDefinition) {&Packet_H_TeleportEntity}; //4
    packets[packetsNb++] = (PacketDefinition) {&Packet_H_Message}; //5
    packets[packetsNb++] = (PacketDefinition) {&Packet_H_DespawnEntity}; //6
    packets[packetsNb++] = (PacketDefinition) {&Packet_H_UnloadChunk}; //7
}

void Network_Connect(void) {
    Network_connectedToServer = true;
    // Reset disconnect flag when connecting
    networkDisconnecting = false;
    GameState_Set(GAME_STATE_SANDBOX); // Enter sandbox
    LOG_INFO(NETWORK, "Connected to sandbox server, sending identification...");
    LOG_DEBUG(NETWORK, "Player name: '%s', Draw distance: %d", Network_name, world.drawDistance);
    Network_Send(Packet_Identification(1, Network_name));
    Network_Send(Packet_SetDrawDistance(world.drawDistance));
}

void Network_Disconnect(const char* errorMsg) {
    // Prevent multiple disconnect calls
    if (networkDisconnecting) {
        LOG_DEBUG(NETWORK, "Network_Disconnect already in progress, skipping");
        return;
    }
    networkDisconnecting = true;
    
    LOG_INFO(NETWORK, "Disconnecting from server...");
    GameState_Set(GAME_STATE_MENU); // Return to menu state
    
    if (errorMsg != NULL && errorMsg[0] != '\0') {
        // Copy error message for display
        snprintf(Network_lastErrorMsg, sizeof(Network_lastErrorMsg), "%s", errorMsg);
        LOG_INFO(NETWORK, "Showing connection error: %s", Network_lastErrorMsg);
        Screen_Switch(SCREEN_CONNECTION_ERROR);
    } else {
        Network_lastErrorMsg[0] = '\0';
        Screen_Switch(SCREEN_LOGIN);
    }
    
    // Signal network thread to stop
    Network_threadState = -1; //End network thread
    
    // Don't call World_Unload() here - let main thread handle it
    // World_Unload() should only be called from main thread to avoid
    // race conditions with network thread accessing freed memory
    LOG_INFO(NETWORK, "Network_Disconnect completed (world will be unloaded by main thread)");
    
    Screen_cursorEnabled = false;

#if defined(PLATFORM_WEB)
    Network_Internal_Client_Disconnect();
#endif
    
    // Allow future disconnect calls
    networkDisconnecting = false;
}

void Network_WaitForThread(void) {
    if (Network_clientThread != 0) {
        // Check if we're in the network thread (don't join ourselves!)
        if (pthread_equal(pthread_self(), Network_clientThread)) {
            LOG_WARN(NETWORK, "Network_WaitForThread called from network thread, skipping join");
            return;
        }
        
        LOG_DEBUG(NETWORK, "Waiting for network thread to finish...");
        pthread_join(Network_clientThread, NULL);
        Network_clientThread = 0;
        LOG_DEBUG(NETWORK, "Network thread finished");
    }
}

//Executed on the main thread
void Network_ReadQueue(void) {
    while (true) {
        unsigned char* startQueuedData = NULL;
        unsigned char opcode = 0;

        // Lock while checking and removing from queue
        pthread_mutex_lock(&queue_mutex);
        if (arrlen(queuedData) == 0) {
            pthread_mutex_unlock(&queue_mutex);
            return;
        }

        // Get and remove from queue while locked - also copy opcode while locked
        startQueuedData = queuedData[0];
        opcode = startQueuedData[0];  // Copy opcode while holding lock
        arrdel(queuedData, 0);
        pthread_mutex_unlock(&queue_mutex);

        // Handle packet outside the lock - we own this data now
        Packet_data = startQueuedData;
        PacketReader_index = 1;
        
        printf("[DEBUG] Network_ReadQueue: Processing opcode %d\n", opcode);
        fflush(stdout);
        
        if (opcode < packetsNb) {
            (*packets[opcode].handler)();
            printf("[DEBUG] Network_ReadQueue: Handler for opcode %d completed\n", opcode);
            fflush(stdout);
        } else {
            LOG_WARN(NETWORK, "Unknown packet opcode: %d", opcode);
        }

        printf("[DEBUG] Network_ReadQueue: Freeing packet data for opcode %d\n", opcode);
        fflush(stdout);
        MemFree(startQueuedData);
        printf("[DEBUG] Network_ReadQueue: Packet data freed\n");
        fflush(stdout);
    }
}

//Receive data and list it for the main thread to execute
void Network_Receive(unsigned char *data, int dataLength) {
    // Validate input parameters
    if (data == NULL || dataLength <= 0) {
        Network_LastError = NETWORK_ERROR_INVALID_PACKET;
        LOG_ERROR(NETWORK, "Invalid packet data (NULL or zero length)");
        return;
    }

    // Check for packet size limits
    if (dataLength > 65536) {  // Max reasonable packet size
        Network_LastError = NETWORK_ERROR_PACKET_TOO_LARGE;
        LOG_ERROR(NETWORK, "Packet too large: %d bytes", dataLength);
        return;
    }

    // Check queue size before allocating
    pthread_mutex_lock(&queue_mutex);
    int queue_size = arrlen(queuedData);
    if (queue_size >= MAX_PACKET_QUEUE_SIZE) {
        pthread_mutex_unlock(&queue_mutex);
        Network_LastError = NETWORK_ERROR_QUEUE_OVERFLOW;
        LOG_ERROR(NETWORK, "Packet queue overflow (size=%d), dropping packet", queue_size);
        return;
    }
    pthread_mutex_unlock(&queue_mutex);

    //Copy received data before enet clears it later.
    unsigned char* nextData = MemAlloc(dataLength);
    if (nextData == NULL) {
        Network_LastError = NETWORK_ERROR_MEMORY_ALLOCATION;
        LOG_ERROR(NETWORK, "Failed to allocate memory for packet (%d bytes)", dataLength);
        return;
    }
    memcpy(nextData, data, dataLength);

    pthread_mutex_lock(&queue_mutex);
    arrput(queuedData, nextData);
    queue_size = arrlen(queuedData);
    pthread_mutex_unlock(&queue_mutex);

    LOG_DEBUG(NETWORK, "Queued packet: opcode=%d size=%d bytes, queue_size=%d",
              data[0], dataLength, queue_size);
    if (data[0] == 5 && (logger_get_console_level() >= LOG_LEVEL_TRACE || logger_get_file_level() >= LOG_LEVEL_TRACE)) {
        char hex[512];
        int pos = 0;
        for (int i = 0; i < dataLength && pos < sizeof(hex) - 5; i++) {
            pos += snprintf(hex + pos, sizeof(hex) - pos, "%02x ", data[i]);
            if (i > 0 && i % 16 == 0) {
                // Add newline and indentation for formatting
                pos += snprintf(hex + pos, sizeof(hex) - pos, "\n                     ");
            }
        }
        LOG_TRACE(NETWORK, "Message packet bytes (full): %s", hex);
    }
}

void Network_Send(unsigned char *packet) {
    GameState currentState = GameState_Get();

    // Filter network packets - only send in sandbox or while connecting
    if (currentState != GAME_STATE_SANDBOX && currentState != GAME_STATE_CONNECTING) {
        // Silently skip - not in sandbox mode
        return;
    }

    if (Network_connectedToServer) {
        Network_Internal_Client_Send(packet, Packet_GetLength(packet[0]));
    }
}

const char* Network_GetErrorString(NetworkError error) {
    switch (error) {
        case NETWORK_ERROR_NONE:
            return "No error";
        case NETWORK_ERROR_CONNECTION_FAILED:
            return "Connection failed";
        case NETWORK_ERROR_CONNECTION_TIMEOUT:
            return "Connection timeout";
        case NETWORK_ERROR_DISCONNECT_TIMEOUT:
            return "Disconnect timeout";
        case NETWORK_ERROR_PEER_RESET:
            return "Peer connection reset";
        case NETWORK_ERROR_INVALID_PACKET:
            return "Invalid packet data";
        case NETWORK_ERROR_PACKET_TOO_LARGE:
            return "Packet size too large";
        case NETWORK_ERROR_NULL_PEER:
            return "NULL peer pointer";
        case NETWORK_ERROR_MEMORY_ALLOCATION:
            return "Memory allocation failed";
        case NETWORK_ERROR_QUEUE_OVERFLOW:
            return "Packet queue overflow";
        default:
            return "Unknown error";
    }
}
