#include "main.h"

#include <signal.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    // read the server ip and port
    if (argc != 2)
    {
        fprintf(stderr, "Usage: %s server.properties\n", argv[0]);
        return 1;
    }

    // ignore SIGPIPE so writing to a closed socket returns an error instead of crashing
    signal(SIGPIPE, SIG_IGN);

    // the server only needs its own ip and port from the file
    Properties *settings = property_read_properties(argv[1]);
    ChatNode server = {0};

    int status = read_endpoint(settings, "server_ip", "server_port", &server);
    property_list_free(settings);
    if (status < 0)
    {
        fprintf(stderr, "Invalid server address in properties file\n");
        return 1;
    }

    // start a thread each time a client connects
    int listener = open_listener(&server);
    if (listener < 0)
    {
        perror("server listener");
        return 1;
    }

    // show each line right away, even when the output goes to a file
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("Chat server listening on %s:%u\n", server.ip, server.port);

    while (accept_client(listener, talk_to_client) == 0)
    {
        // go back and wait for the next client
    }
    // only reached if accept fails. SHUTDOWN ALL ends the server from a client thread
    perror("accept");
    close(listener);
    return 1;
}
