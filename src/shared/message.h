#ifndef MESSAGE_H
#define MESSAGE_H

#include "chat_node.h"

#include <sys/types.h>

// limits so a bad length from the network can't make us allocate too much
#define MAX_NAME_LENGTH 256
#define MAX_TEXT_LENGTH 4096

// JOIN and LEAVE are requests. JOINING and LEFT tell the other clients
typedef enum
{
    JOIN, LEAVE, NOTE, SHUTDOWN, SHUTDOWN_ALL, JOINING, LEFT
} MessageType;

typedef struct
{
    MessageType type;

    ChatNode node;
    // the text someone typed
    char *text;
} Message;

Message create_message(MessageType type, ChatNode node, char *text);

// incomplete reads and writes: keep calling read() / write() until every byte is moved.
// returns the number of bytes moved, or -1 on error
ssize_t read_complete(int socket_fd, void *buffer, size_t byte_count);
ssize_t write_complete(int socket_fd, const void *buffer, size_t byte_count);

// return 0 when the whole message was sent, -1 on error
int send_message(int socket_fd, const Message *message);
// return 1 for a complete message, 0 at end of stream, -1 on error
int receive_message(int socket_fd, Message *message);

// free the name and text that receive_message allocated
void free_message(Message *message);
#endif
