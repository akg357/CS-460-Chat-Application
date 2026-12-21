#include "startup.h"

#include <arpa/inet.h>
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

// read an ip and port from the properties file. returns 0 if valid, -1 if not
int read_endpoint(Properties *settings, char *ip_key, char *port_key, ChatNode *node)
{
    // look up the two values by their keys
    char *ip = property_get_property(settings, ip_key);
    char *port = property_get_property(settings, port_key);
    struct in_addr address;

    // both keys must exist, and the ip must be a real ipv4 address
    if (!ip || !port || inet_pton(AF_INET, ip, &address) != 1)
    {
        return -1;
    }

    // the port must be only digits, between 1 and 65535
    char *end_of_number;
    long port_number = strtol(port, &end_of_number, 10);
    if (*end_of_number != '\0' || port_number < 1 || port_number > 65535)
    {
        return -1;
    }

    strcpy(node->ip, ip);
    node->port = (unsigned short)port_number;
    return 0;
}

// open a socket that listens on the node's ip and port
int open_listener(const ChatNode *node)
{
    // listen on the ip and port from the file
    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    // byte order: the port has to be in network byte order
    address.sin_port = htons(node->port);
    if (inet_pton(AF_INET, node->ip, &address.sin_addr) != 1)
    {
        return -1;
    }

    int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0)
    {
        return -1;
    }

    // let a restarted program use the same port right away
    int reuse = 1;
    setsockopt(socket_fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    // claim the ip and port, then start waiting for connections
    if (bind(socket_fd, (struct sockaddr *)&address, sizeof(address)) < 0 ||
        listen(socket_fd, SOMAXCONN) < 0)
    {
        close(socket_fd);

        return -1;
    }
    return socket_fd;
}

// wait for a connection and start a thread for it. returns -1 if the listener failed
int accept_client(int listener, void *(*worker)(void *))
{
    // wait here until someone connects
    int socket_fd = accept(listener, NULL, NULL);
    if (socket_fd < 0)
    {
        // a signal interrupted the wait, so just wait again
        if (errno == EINTR)
        {
            return 0;
        }

        return -1;
    }
    // race conditions: each thread gets its own copy of the socket number,
    // so the next accept() can't overwrite it
    int *argument = malloc(sizeof(*argument));
    if (argument == NULL)
    {
        close(socket_fd);
        return 0;
    }
    *argument = socket_fd;

    // the thread cleans up after itself, so nobody has to join it
    pthread_t thread;
    if (pthread_create(&thread, NULL, worker, argument) == 0)
    {
        pthread_detach(thread);
    }
    else
    {
        // the thread didn't start, so clean up
        free(argument);
        close(socket_fd);
    }
    return 0;
}

// connect to another node. returns the socket or -1
int connect_to(const ChatNode *node)
{
    // build the address of the node we want to reach
    struct sockaddr_in address = {0};
    address.sin_family = AF_INET;
    // byte order: the port has to be in network byte order
    address.sin_port = htons(node->port);
    if (inet_pton(AF_INET, node->ip, &address.sin_addr) != 1)
    {
        return -1;
    }

    int socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (socket_fd < 0)
    {
        return -1;
    }

    // fails if nobody is listening at that ip and port
    if (connect(socket_fd, (struct sockaddr *)&address, sizeof(address)) < 0)
    {
        close(socket_fd);

        return -1;
    }
    return socket_fd;
}
