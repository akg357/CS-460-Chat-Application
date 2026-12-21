#include "client_handler.h"
#include "message.h"
#include "startup.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

// everyone who joined the chat, shared by all client threads
static NodeLink *members = NULL;

// race conditions: each client has its own thread, so the member list is locked
// while a request is handled. this also keeps every member seeing events in the same order
static pthread_mutex_t members_lock = PTHREAD_MUTEX_INITIALIZER;

// connect to one member, send the message, then hang up
static void send_to_member(const ChatNode *member, const Message *message)
{
    int socket_fd = connect_to(member);

    if (socket_fd < 0)
    {
        fprintf(stderr, "Could not reach %s at %s:%u\n", member->name, member->ip, member->port);
        return;
    }

    if (send_message(socket_fd, message) < 0)
    {
        fprintf(stderr, "Could not send to %s\n", member->name);
    }
    close(socket_fd);
}

// send the message to every member except skip (NULL means everyone)
static void send_to_all(const Message *message, const ChatNode *skip)
{
    NodeLink *link = members;

    while (link != NULL)
    {
        if (skip == NULL || !same_node(&link->node, skip))
        {
            send_to_member(&link->node, message);
        }
        link = link->next;
    }
}

void *talk_to_client(void *thread_argument)
{
    int socket_fd = *(int *)thread_argument;

    free(thread_argument);

    // one request from the client
    Message request;

    while (receive_message(socket_fd, &request) == 1)
    {
        // race conditions: lock the list for the whole request
        pthread_mutex_lock(&members_lock);

        // NULL if the sender has not joined
        ChatNode *member = find_node(members, &request.node);

        switch (request.type)
        {
            case JOIN:
                // add the client once. send JOINING to everyone else
                if (member != NULL)
                {
                    printf("%s already joined, JOIN ignored\n", request.node.name);
                }
                else if (add_node(&members, &request.node) == 0)
                {
                    printf("%s joined the chat\n", request.node.name);

                    Message notice = create_message(JOINING, request.node, NULL);
                    send_to_all(&notice, &request.node);
                }
                break;

            case LEAVE:
                // remove the client if joined, then tell the remaining members who left
                if (member == NULL)
                {
                    printf("%s is not in the chat, LEAVE ignored\n", request.node.name);
                }
                else
                {
                    remove_node(&members, &request.node);
                    printf("%s left the chat\n", request.node.name);

                    // the client already left the list, so it isn't notified
                    Message notice = create_message(LEFT, request.node, NULL);
                    send_to_all(&notice, NULL);
                }
                break;

            case NOTE:
                // check that the sender joined. send the note and name to everyone else
                if (member == NULL)
                {
                    printf("%s is not in the chat, NOTE ignored\n", request.node.name);
                }
                else
                {
                    printf("%s: %s\n", member->name, request.text);

                    // use the name saved at JOIN, and skip the sender itself
                    Message note = create_message(NOTE, *member, request.text);
                    send_to_all(&note, member);
                }
                break;

            case SHUTDOWN_ALL:
                // check membership first. tell everyone to shut down, then stop the server
                if (member == NULL)
                {
                    printf("%s is not in the chat, SHUTDOWN ALL ignored\n", request.node.name);
                }
                else
                {
                    printf("%s asked to shut down the whole chat\n", member->name);

                    // every member gets SHUTDOWN, including the one who asked
                    Message notice = create_message(SHUTDOWN, *member, NULL);
                    send_to_all(&notice, NULL);

                    printf("Chat server is shutting down\n");

                    // print everything before exiting
                    fflush(stdout);
                    free_message(&request);
                    close(socket_fd);

                    // exit while still holding the lock so nothing new starts.
                    // race conditions: _exit skips the stdio cleanup, which could get stuck on another thread's lock
                    _exit(EXIT_SUCCESS);
                }
                break;
            default:
                // ignore anything else
                break;
        }
        pthread_mutex_unlock(&members_lock);

        // receive_message allocated the name and text
        free_message(&request);
    }
    close(socket_fd);

    return NULL;
}
