#ifndef CHAT_NODE_H
#define CHAT_NODE_H

#include <netinet/in.h>

// where the server sends notes, and the name other clients see
typedef struct
{
    char ip[INET_ADDRSTRLEN];
    unsigned short port;

    char *name;
} ChatNode;

// one link per chat member
typedef struct NodeLink
{
    ChatNode node;
    struct NodeLink *next;
} NodeLink;

ChatNode *create_node(const char *ip, unsigned short port, const char *name);
NodeLink *create_list(void);

int add_node(NodeLink **head, const ChatNode *node);
int remove_node(NodeLink **head, const ChatNode *node);
int same_node(const ChatNode *first, const ChatNode *second);

// return the member with the same ip and port, or NULL
ChatNode *find_node(NodeLink *head, const ChatNode *node);
#endif
