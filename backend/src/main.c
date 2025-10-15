#include "../include/server.h"
#include <stdio.h>
#include <stdlib.h>
#include <signal.h>

static ServerContext *global_server = NULL;

void signal_handler(int signo) {
    if (signo == SIGINT || signo == SIGTERM) {
        printf("\nShutting down server...\n");
        if (global_server) {
            global_server->running = false;
        }
    }
}

int main(int argc, char *argv[]) {
    int width = 20;
    int height = 20;

    // Parse command line arguments
    if (argc >= 3) {
        width = atoi(argv[1]);
        height = atoi(argv[2]);

        if (width <= 0 || width > MAX_GRID_SIZE ||
            height <= 0 || height > MAX_GRID_SIZE) {
            fprintf(stderr, "Invalid grid size: %dx%d (max: %d)\n",
                    width, height, MAX_GRID_SIZE);
            return 1;
        }
    }

    printf("Starting Conway's Game of Life Server\n");
    printf("Grid size: %dx%d\n", width, height);
    printf("Using IPC with fork/pipe\n\n");

    // Setup signal handlers
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // Create and run server
    global_server = server_create(width, height);
    if (!global_server) {
        fprintf(stderr, "Failed to create server\n");
        return 1;
    }

    server_run(global_server);

    // Cleanup
    server_destroy(global_server);

    printf("Server shutdown complete\n");
    return 0;
}
