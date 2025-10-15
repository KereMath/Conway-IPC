#include "../include/server.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <errno.h>

// Create server context
ServerContext* server_create(int width, int height) {
    ServerContext *ctx = (ServerContext*)malloc(sizeof(ServerContext));
    if (!ctx) {
        perror("Failed to allocate server context");
        return NULL;
    }

    ctx->grid = grid_create(width, height);
    if (!ctx->grid) {
        free(ctx);
        return NULL;
    }

    ctx->running = true;
    ctx->server_fd = -1;

    return ctx;
}

// Destroy server context
void server_destroy(ServerContext *ctx) {
    if (!ctx) return;

    if (ctx->server_fd >= 0) {
        close(ctx->server_fd);
    }

    if (ctx->grid) {
        grid_destroy(ctx->grid);
    }

    free(ctx);
}

// Run the server
void server_run(ServerContext *ctx) {
    if (!ctx) return;

    struct sockaddr_in address;
    int opt = 1;
    int addrlen = sizeof(address);

    // Create socket
    if ((ctx->server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("socket failed");
        return;
    }

    // Set socket options
    if (setsockopt(ctx->server_fd, SOL_SOCKET, SO_REUSEADDR | SO_REUSEPORT,
                   &opt, sizeof(opt))) {
        perror("setsockopt");
        return;
    }

    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    // Bind socket
    if (bind(ctx->server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("bind failed");
        return;
    }

    // Listen
    if (listen(ctx->server_fd, 10) < 0) {
        perror("listen");
        return;
    }

    printf("Server listening on port %d\n", PORT);
    printf("Grid size: %dx%d\n", ctx->grid->width, ctx->grid->height);

    // Spawn cell processes
    grid_spawn_cells(ctx->grid);

    // Accept connections
    while (ctx->running) {
        int client_fd = accept(ctx->server_fd, (struct sockaddr *)&address,
                               (socklen_t*)&addrlen);

        if (client_fd < 0) {
            if (errno == EINTR) continue;
            perror("accept");
            break;
        }

        server_handle_request(ctx, client_fd);
        close(client_fd);
    }
}

// Send CORS headers
void send_cors_headers(int client_fd) {
    const char *cors = "Access-Control-Allow-Origin: *\r\n"
                       "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
                       "Access-Control-Allow-Headers: Content-Type\r\n";
    write(client_fd, cors, strlen(cors));
}

// Send HTTP response
void send_response(int client_fd, const char *status, const char *content_type, const char *body) {
    char header[BUFFER_SIZE];
    int body_len = body ? strlen(body) : 0;

    int header_len = snprintf(header, BUFFER_SIZE,
        "HTTP/1.1 %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %d\r\n",
        status, content_type, body_len);

    write(client_fd, header, header_len);
    send_cors_headers(client_fd);
    write(client_fd, "\r\n", 2);

    if (body) {
        write(client_fd, body, body_len);
    }
}

// Handle HTTP request
void server_handle_request(ServerContext *ctx, int client_fd) {
    char buffer[BUFFER_SIZE] = {0};
    ssize_t bytes_read = read(client_fd, buffer, BUFFER_SIZE - 1);

    if (bytes_read <= 0) {
        return;
    }

    // Parse request line
    char method[16], path[256], version[16];
    sscanf(buffer, "%s %s %s", method, path, version);

    printf("Request: %s %s\n", method, path);

    // Handle OPTIONS (CORS preflight)
    if (strcmp(method, "OPTIONS") == 0) {
        send_response(client_fd, "200 OK", "text/plain", "");
        return;
    }

    // GET /api/state - Get current grid state
    if (strcmp(method, "GET") == 0 && strcmp(path, "/api/state") == 0) {
        bool state[MAX_GRID_SIZE][MAX_GRID_SIZE];
        grid_get_state(ctx->grid, state);

        char response[BUFFER_SIZE * 4];
        int offset = snprintf(response, sizeof(response),
            "{\"width\":%d,\"height\":%d,\"generation\":%d,\"cells\":[",
            ctx->grid->width, ctx->grid->height, ctx->grid->generation);

        for (int y = 0; y < ctx->grid->height; y++) {
            for (int x = 0; x < ctx->grid->width; x++) {
                if (state[y][x]) {
                    offset += snprintf(response + offset, sizeof(response) - offset,
                        "{\"x\":%d,\"y\":%d},", x, y);
                }
            }
        }

        if (offset > 0 && response[offset - 1] == ',') {
            offset--;
        }

        snprintf(response + offset, sizeof(response) - offset, "]}");

        send_response(client_fd, "200 OK", "application/json", response);
    }
    // POST /api/set - Set cell state
    else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/set") == 0) {
        // Find body
        char *body = strstr(buffer, "\r\n\r\n");
        if (body) {
            body += 4;

            int x, y, alive;
            if (sscanf(body, "{\"x\":%d,\"y\":%d,\"alive\":%d}", &x, &y, &alive) == 3) {
                grid_set_cell_state(ctx->grid, x, y, alive != 0);
                send_response(client_fd, "200 OK", "application/json",
                    "{\"success\":true}");
            } else {
                send_response(client_fd, "400 Bad Request", "application/json",
                    "{\"error\":\"Invalid request\"}");
            }
        }
    }
    // POST /api/tick - Advance one generation
    else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/tick") == 0) {
        grid_tick(ctx->grid);

        char response[256];
        snprintf(response, sizeof(response),
            "{\"success\":true,\"generation\":%d}", ctx->grid->generation);

        send_response(client_fd, "200 OK", "application/json", response);
    }
    // POST /api/clear - Clear grid
    else if (strcmp(method, "POST") == 0 && strcmp(path, "/api/clear") == 0) {
        for (int y = 0; y < ctx->grid->height; y++) {
            for (int x = 0; x < ctx->grid->width; x++) {
                grid_set_cell_state(ctx->grid, x, y, false);
            }
        }

        send_response(client_fd, "200 OK", "application/json",
            "{\"success\":true}");
    }
    // 404 Not Found
    else {
        send_response(client_fd, "404 Not Found", "text/plain", "Not Found");
    }
}
