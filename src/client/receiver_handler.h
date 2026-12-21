#ifndef RECEIVER_HANDLER_H
#define RECEIVER_HANDLER_H

// listen for the server and read what it sends
void *receiver_loop(void *thread_argument);

void *handle_server_connection(void *thread_argument);
#endif
