/**
 * Copyright (c) 2021-2022 Sirvoid
 * 
 * This software is released under the MIT License.
 * https://opensource.org/licenses/MIT
 */

#ifndef S_SERVER_H
#define S_SERVER_H

#include <pthread.h>

typedef struct OutgoingPacket {
    void *peer;
    unsigned char *packet;
    int length;
    struct OutgoingPacket *next;
} OutgoingPacket;

void *Server_Init(void *state);
void Server_Do(int *state);
void Server_Send(void *peer, unsigned char* packet, int length);
void Server_SetPort(int port);

// Debug logging flags (0 = off, 1 = on)
extern int Server_VerbosePacketLogging;

// Thread-safe outgoing packet queue
extern pthread_mutex_t outgoing_mutex;
extern OutgoingPacket *outgoingQueueHead;
extern OutgoingPacket *outgoingQueueTail;
extern int outgoingQueueCount;

#endif