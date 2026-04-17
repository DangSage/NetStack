/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#ifndef G_NETWORK_H
#define G_NETWORK_H

#include <pthread.h>

// Network error conditions
typedef enum NetworkError {
    NETWORK_ERROR_NONE = 0,
    NETWORK_ERROR_CONNECTION_FAILED,
    NETWORK_ERROR_CONNECTION_TIMEOUT,
    NETWORK_ERROR_DISCONNECT_TIMEOUT,
    NETWORK_ERROR_PEER_RESET,
    NETWORK_ERROR_INVALID_PACKET,
    NETWORK_ERROR_PACKET_TOO_LARGE,
    NETWORK_ERROR_NULL_PEER,
    NETWORK_ERROR_MEMORY_ALLOCATION,
    NETWORK_ERROR_QUEUE_OVERFLOW
} NetworkError;

typedef struct PacketDefinition {
    void (*handler)(void);
} PacketDefinition;

extern int Network_ping;
extern int Network_threadState;
extern pthread_t Network_clientThread;
extern char *Network_name;
extern char *Network_ip;
extern char *Network_fullAddress;
extern int Network_port;
extern int Network_connectedToServer;
extern void (*Network_Internal_Client_Send)(unsigned char*, int);
extern void (*Network_Internal_Client_Disconnect)(void);

// Debug logging flags
extern int Network_VerbosePacketLogging;  // Set to 1 to log all packets

// Network error tracking
extern NetworkError Network_LastError;
extern char Network_lastErrorMsg[256];

void Network_Init(void);
void Network_Connect(void);
void Network_Disconnect(const char* errorMsg);
void Network_WaitForThread(void);
void Network_ReadQueue(void);
void Network_Receive(unsigned char* data, int dataLength);
void Network_Send(unsigned char* packet);
const char* Network_GetErrorString(NetworkError error);

#endif