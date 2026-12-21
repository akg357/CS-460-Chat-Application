#include "message.h"

#include <arpa/inet.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// message layout on the wire:
//   type         4 bytes
//   ip address   4 bytes
//   port         2 bytes
//   name length  4 bytes, then the name
//   text length  4 bytes, then the text
//
// byte order: every number is sent in network byte order (htonl/htons)
// and turned back with ntohl/ntohs, so every machine reads the same value

Message create_message(MessageType type, ChatNode node, char *text)
{
    // the name and text still belong to the caller
    Message message = {type, node, text};

    return message;
}

// incomplete reads: read() can return only part of the data,
// so keep reading until we have all of it
ssize_t read_complete(int socket_fd, void *buffer, size_t byte_count)
{
    char *next_byte = buffer;
    size_t bytes_read = 0;

    while (bytes_read < byte_count)
    {
        ssize_t result = read(socket_fd, next_byte + bytes_read, byte_count - bytes_read);

        if (result < 0)
        {
            // interrupted by a signal, try again
            if (errno == EINTR)
            {
                continue;
            }
            return -1;
        }

        // the other side closed the connection
        if (result == 0)
        {
            break;
        }
        bytes_read += (size_t)result;
    }
    return (ssize_t)bytes_read;
}

// incomplete writes: write() can send only part of the buffer,
// so keep writing until all of it is sent
ssize_t write_complete(int socket_fd, const void *buffer, size_t byte_count)
{
    const char *next_byte = buffer;
    size_t bytes_written = 0;

    while (bytes_written < byte_count)
    {
        ssize_t result = write(socket_fd, next_byte + bytes_written, byte_count - bytes_written);

        if (result <= 0)
        {
            // interrupted by a signal, try again
            if (result < 0 && errno == EINTR)
            {
                continue;
            }
            return -1;
        }
        bytes_written += (size_t)result;
    }
    return (ssize_t)bytes_written;
}

// send a 4 byte number
static int write_number(int socket_fd, uint32_t number)
{
    // byte order: host order to network order
    uint32_t network_number = htonl(number);

    if (write_complete(socket_fd, &network_number, sizeof(network_number)) != (ssize_t)sizeof(network_number))
    {
        return -1;
    }
    return 0;
}

// send a string's length, then the string itself
static int write_string(int socket_fd, const char *text)
{
    uint32_t length = 0;

    if (text != NULL)
    {
        length = (uint32_t)strlen(text);
    }

    if (write_number(socket_fd, length) < 0)
    {
        return -1;
    }

    if (length > 0 && write_complete(socket_fd, text, length) != (ssize_t)length)
    {
        return -1;
    }
    return 0;
}

// read a 4 byte number. returns 1 if ok, 0 if the stream ended first, -1 on error
static int read_number(int socket_fd, uint32_t *number)
{
    uint32_t network_number;
    ssize_t result = read_complete(socket_fd, &network_number, sizeof(network_number));

    if (result == 0)
    {
        return 0;
    }

    // the stream ended in the middle of the number
    if (result != (ssize_t)sizeof(network_number))
    {
        return -1;
    }

    // byte order: network order back to host order
    *number = ntohl(network_number);

    return 1;
}

// read a length, then that many bytes into a new string
static int read_string(int socket_fd, char **text, uint32_t max_length)
{
    uint32_t length;

    if (read_number(socket_fd, &length) != 1)
    {
        return -1;
    }

    // never trust a length that came from the network
    if (length > max_length)
    {
        return -1;
    }

    char *buffer = malloc(length + 1);
    if (buffer == NULL)
    {
        return -1;
    }

    if (length > 0 && read_complete(socket_fd, buffer, length) != (ssize_t)length)
    {
        free(buffer);

        return -1;
    }
    buffer[length] = '\0';
    *text = buffer;

    return 0;
}

int send_message(int socket_fd, const Message *message)
{
    // send the type, node and note. send each string length before its text
    struct in_addr address;

    // byte order: inet_pton already gives the address in network order
    if (inet_pton(AF_INET, message->node.ip, &address) != 1)
    {
        return -1;
    }

    // byte order: 2 byte port, so htons
    uint16_t network_port = htons(message->node.port);

    if (write_number(socket_fd, (uint32_t)message->type) < 0)
    {
        return -1;
    }

    if (write_complete(socket_fd, &address.s_addr, sizeof(address.s_addr)) != (ssize_t)sizeof(address.s_addr))
    {
        return -1;
    }

    if (write_complete(socket_fd, &network_port, sizeof(network_port)) != (ssize_t)sizeof(network_port))
    {
        return -1;
    }

    if (write_string(socket_fd, message->node.name) < 0)
    {
        return -1;
    }

    if (write_string(socket_fd, message->text) < 0)
    {
        return -1;
    }
    return 0;
}

int receive_message(int socket_fd, Message *message)
{
    // keep reading until the whole message arrives, then fill in its fields
    uint32_t type;
    struct in_addr address;
    uint16_t network_port;

    message->node.name = NULL;
    message->text = NULL;

    // the connection may end cleanly before a new message starts
    int status = read_number(socket_fd, &type);
    if (status != 1)
    {
        return status;
    }
    message->type = (MessageType)type;

    if (read_complete(socket_fd, &address.s_addr, sizeof(address.s_addr)) != (ssize_t)sizeof(address.s_addr))
    {
        return -1;
    }

    // turn the 4 network order bytes back into text like 127.0.0.1
    if (inet_ntop(AF_INET, &address, message->node.ip, sizeof(message->node.ip)) == NULL)
    {
        return -1;
    }

    if (read_complete(socket_fd, &network_port, sizeof(network_port)) != (ssize_t)sizeof(network_port))
    {
        return -1;
    }

    // byte order: network order back to host order
    message->node.port = ntohs(network_port);

    if (read_string(socket_fd, &message->node.name, MAX_NAME_LENGTH) < 0)
    {
        return -1;
    }

    if (read_string(socket_fd, &message->text, MAX_TEXT_LENGTH) < 0)
    {
        free_message(message);

        return -1;
    }
    return 1;
}

void free_message(Message *message)
{
    // only call this on a message that came from receive_message
    free(message->node.name);
    free(message->text);

    message->node.name = NULL;
    message->text = NULL;
}
