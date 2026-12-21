#ifndef CLIENT_MAIN_H
#define CLIENT_MAIN_H
#include "chat_node.h"

#include <pthread.h>

// settings shared by the sender and receiver
typedef struct


{
    ChatNode server;

    ChatNode self;
    int listener;

    // 1 while joined, 0 otherwise
    int joined;

    // race conditions: both threads use joined and server, so they lock this first
    pthread_mutex_t lock;
} Client;
#endif
