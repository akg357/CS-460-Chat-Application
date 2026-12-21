#include "chat_node.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

ChatNode *create_node(const char *ip, unsigned short port, const char *name)
{
    // copy the ip, port and name into a new node
    ChatNode *node = malloc(sizeof(*node));
    if (node == NULL)
    {
        return NULL;
    }

    strncpy(node->ip, ip, sizeof(node->ip) - 1);
    node->ip[sizeof(node->ip) - 1] = '\0';
    node->port = port;

    // the node keeps its own copy of the name
    if (name == NULL)
    {
        name = "";
    }
    node->name = strdup(name);
    if (node->name == NULL)
    {
        free(node);

        return NULL;
    }
    return node;
}

NodeLink *create_list(void)
{
    // an empty list starts here
    return NULL;
}

int add_node(NodeLink **head, const ChatNode *node)
{
    // check for a duplicate before adding the node
    if (find_node(*head, node) != NULL)
    {
        return -1;
    }

    NodeLink *link = malloc(sizeof(*link));
    if (link == NULL)
    {
        return -1;
    }

    ChatNode *copy = create_node(node->ip, node->port, node->name);
    if (copy == NULL)
    {
        free(link);

        return -1;
    }

    // the link keeps the copied name, so only free the outer node
    link->node = *copy;
    free(copy);

    // put the new member at the front of the list
    link->next = *head;
    *head = link;

    return 0;
}

int remove_node(NodeLink **head, const ChatNode *node)
{
    // remove the matching link, moving the head if it was first
    NodeLink **current = head;

    while (*current != NULL)
    {
        if (same_node(&(*current)->node, node))
        {
            NodeLink *found = *current;

            // skip over the link we remove
            *current = found->next;

            free(found->node.name);
            free(found);

            return 0;
        }
        current = &(*current)->next;
    }
    return -1;
}

int same_node(const ChatNode *first, const ChatNode *second)
{
    // check whether the ip and port match
    return strcmp(first->ip, second->ip) == 0 && first->port == second->port;
}

ChatNode *find_node(NodeLink *head, const ChatNode *node)
{
    // walk the list until a member has the same ip and port
    while (head != NULL)
    {
        if (same_node(&head->node, node))
        {
            return &head->node;
        }
        head = head->next;
    }
    return NULL;
}
