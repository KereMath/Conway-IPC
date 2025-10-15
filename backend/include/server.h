#ifndef SERVER_H
#define SERVER_H

#include "grid.h"

#define PORT 8081
#define BUFFER_SIZE 4096

// Server context
typedef struct {
    int server_fd;
    Grid *grid;
    bool running;
} ServerContext;

// Function declarations
ServerContext* server_create(int width, int height);
void server_destroy(ServerContext *ctx);
void server_run(ServerContext *ctx);
void server_handle_request(ServerContext *ctx, int client_fd);
void send_response(int client_fd, const char *status, const char *content_type, const char *body);
void send_cors_headers(int client_fd);

#endif // SERVER_H
