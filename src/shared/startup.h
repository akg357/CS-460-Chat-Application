#ifndef STARTUP_H
#define STARTUP_H

#include "chat_node.h"
#include "properties.h"

int read_endpoint(Properties *settings, char *ip_key, char *port_key, ChatNode *node);

int open_listener(const ChatNode *node);
// accept one connection and pass its socket to the handler
int accept_client(int listener, void *(*worker)(void *));

// open a connection to another node, return the socket or -1
int connect_to(const ChatNode *node);
#endif
