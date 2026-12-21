#include "main.h"
#include "receiver_handler.h"

#include "sender_handler.h"

#include "startup.h"

#include <pthread.h>


#include <signal.h>
#include <stdlib.h>


#include <unistd.h>

int main(int argc, char **argv)
{



    // the only argument is the properties file
    if (argc != 2)



    {


        fprintf(stderr, "Usage: %s client.properties\n", argv[0]);


        return 1;
    }

    // ignore SIGPIPE so writing to a closed socket returns an error instead of crashing
    signal(SIGPIPE, SIG_IGN);



    Properties *settings = property_read_properties(argv[1]);



    // read where the server listens and where this client receives notes
    Client client = {0};
    int server_ok = read_endpoint(settings, "server_ip", "server_port", &client.server);

    int client_ok = read_endpoint(settings, "client_ip", "client_port", &client.self);

    // the name other clients will see in front of our notes
    client.self.name = property_get_property(settings, "name");

    // stop if anything in the properties file is missing or wrong
    if (server_ok < 0 || client_ok < 0 || !client.self.name || !*client.self.name)



    {
        fprintf(stderr, "Invalid client properties\n");
        property_list_free(settings);
        return 1;
    }

    // start listening before the user can type JOIN
    client.listener = open_listener(&client.self);
    if (client.listener < 0)
    {
        perror("client listener");
        property_list_free(settings);
        return 1;




    }

    // race conditions: one lock for what both threads share
    pthread_mutex_init(&client.lock, NULL);

    // tell the user who we are and which commands exist
    printf("%s is ready, receiving on %s:%u\n", client.self.name, client.self.ip, client.self.port);
    printf("Commands: JOIN <ip> <port>, LEAVE, SHUTDOWN, SHUTDOWN ALL, anything else is a note\n");

    // one thread receives from the server, the other reads what the user types
    pthread_t receiver;



    pthread_t sender;

    int result = 1;


    
    if (pthread_create(&receiver, NULL, receiver_loop, &client) == 0)
    {
        if (pthread_create(&sender, NULL, sender_loop, &client) == 0)
        {
            // wait until the user shuts down. if the server shuts down the chat,
            // the receiver ends the program instead
            pthread_join(sender, NULL);
            result = 0;
        }
        // the receiver might still be waiting for a connection
        pthread_cancel(receiver);
        pthread_join(receiver, NULL);
    }
    if (result != 0)
    {
        fprintf(stderr, "Could not start client threads\n");
    }

    // clean up before the program ends
    close(client.listener);
    pthread_mutex_destroy(&client.lock);
    property_list_free(settings);
    return result;
}
