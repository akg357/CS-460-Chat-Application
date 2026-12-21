#include "sender_handler.h"
#include "main.h"
#include "message.h"
#include "startup.h"

#include <arpa/inet.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// check for JOIN <ip> <port> and save them in server
static int is_join(const char *line, ChatNode *server)
{
    char ip[INET_ADDRSTRLEN];
    char port[6];
    char extra_character;
    struct in_addr address;

    // JOIN must be followed by exactly two words
    if (strncmp(line, "JOIN ", 5) != 0 ||
        sscanf(line + 5, "%15s %5[0-9] %c", ip, port, &extra_character) != 2)
    {
        return 0;
    }

    // check the ip and the port range
    long port_number = strtol(port, NULL, 10);
    if (inet_pton(AF_INET, ip, &address) != 1 || port_number < 1 || port_number > 65535)
    {
        return 0;
    }

    strcpy(server->ip, ip);
    server->port = (unsigned short)port_number;
    return 1;
}

// connect to the server, send one message, then hang up
static int send_to_server(Client *client, MessageType type, char *text)
{
    int socket_fd = connect_to(&client->server);

    if (socket_fd < 0)
    {
        printf("Could not reach the chat server at %s:%u\n", client->server.ip, client->server.port);
        return -1;
    }

    // every message carries our ip, port and name
    Message message = create_message(type, client->self, text);
    int result = send_message(socket_fd, &message);

    close(socket_fd);
    if (result < 0)
    {
        printf("Could not send to the chat server\n");
    }
    return result;
}

void *sender_loop(void *thread_argument)
{
    // client settings shared with the receiver
    Client *client = thread_argument;
    char *line = NULL;

    size_t capacity = 0;

    // read one line at a time until the user shuts down or input ends
    while (getline(&line, &capacity, stdin) >= 0)
    {
        // cut off the newline at the end
        line[strcspn(line, "\r\n")] = '\0';

        // nothing typed
        if (line[0] == '\0')
        {
            continue;
        }

        // set when the user types SHUTDOWN
        int shutting_down = 0;
        ChatNode server = {0};

        // race conditions: joined and server are shared with the receiver thread
        pthread_mutex_lock(&client->lock);

        if (is_join(line, &server))
        {
            // only join once
            if (client->joined)
            {
                printf("You already joined the chat\n");
            }
            else
            {
                // use the server from the JOIN command
                client->server = server;
                if (send_to_server(client, JOIN, NULL) == 0)
                {
                    client->joined = 1;
                    printf("You joined the chat as %s\n", client->self.name);
                }
            }
        }
        else if (strcmp(line, "JOIN") == 0 || strncmp(line, "JOIN ", 5) == 0)
        {
            // JOIN was typed without a valid ip and port
            printf("Usage: JOIN <server ip> <server port>\n");
        }
        else if (strcmp(line, "LEAVE") == 0)
        {
            // send LEAVE if joined, then keep reading commands
            if (!client->joined)
            {
                printf("You are not in the chat\n");
            }
            else if (send_to_server(client, LEAVE, NULL) == 0)
            {
                client->joined = 0;
                printf("You left the chat\n");
            }
        }
        else if (strcmp(line, "SHUTDOWN") == 0)
        {
            // leave first if joined, then stop reading input
            if (client->joined)
            {
                send_to_server(client, LEAVE, NULL);
                client->joined = 0;
                printf("You left the chat\n");
            }
            printf("Shutting down\n");
            shutting_down = 1;
        }
        else if (strcmp(line, "SHUTDOWN ALL") == 0)
        {
            // if joined, ask the server to shut down the chat
            if (!client->joined)
            {
                printf("Join the chat before using SHUTDOWN ALL\n");
            }
            else
            {
                // the server sends SHUTDOWN back and the receiver ends the program
                send_to_server(client, SHUTDOWN_ALL, NULL);
            }
        }
        else
        {
            // if joined, send the whole line as a note
            if (!client->joined)
            {
                printf("Join the chat before sending a note\n");
            }
            else if (strlen(line) > MAX_TEXT_LENGTH)
            {
                printf("Note is too long, the limit is %d characters\n", MAX_TEXT_LENGTH);
            }
            else
            {
                send_to_server(client, NOTE, line);
            }
        }
        fflush(stdout);
        pthread_mutex_unlock(&client->lock);

        if (shutting_down)
        {
            break;
        }
    }
    free(line);

    return NULL;
}
