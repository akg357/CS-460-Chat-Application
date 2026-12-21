#include "receiver_handler.h"
#include "main.h"
#include "message.h"
#include "startup.h"

#include <pthread.h>

#include <stdlib.h>
#include <unistd.h>

// client settings for the connection threads.
// set once before any connection is accepted
static Client *chat_client = NULL;

void *receiver_loop(void *thread_argument)
{
    Client *client = thread_argument;

    chat_client = client;

    while (accept_client(client->listener, handle_server_connection) == 0)
    {
        // keep accepting connections from the server
    }
    return NULL;
}

void *handle_server_connection(void *thread_argument)
{
    int socket_fd = *(int *)thread_argument;

    free(thread_argument);

    Message incoming;


    while (receive_message(socket_fd, &incoming) == 1)
    {
        switch (incoming.type)
        {
            case NOTE:

                // show who sent the note
                printf("%s: %s\n", incoming.node.name, incoming.text);
                break;

            case JOINING:
                // show the name of the client that joined
                printf("%s is joining the chat\n", incoming.node.name);
                break;

            case LEFT:
                // show who left
                printf("%s is leaving the chat\n", incoming.node.name);
                break;

            case SHUTDOWN:
                // the server is shutting down the whole chat
                printf("%s shut down the whole chat. Goodbye!\n", incoming.node.name);
                fflush(stdout);



                // race conditions: take the lock so the sender isn't in the middle of sending
                pthread_mutex_lock(&chat_client->lock);
                chat_client->joined = 0;
                

                free_message(&incoming);
                close(socket_fd);

                // exit while holding the lock. this also ends the sender thread.
                // race conditions: _exit instead of exit, because the sender holds the stdin lock
                // while it waits in getline, and exit would get stuck on it
                _exit(EXIT_SUCCESS);
                break;
            default:
                // skip unknown messages
                break;
        }
        fflush(stdout);

        // receive_message allocated the name and text
        free_message(&incoming);
    }
    close(socket_fd);

    return NULL;
}
