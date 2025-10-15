#include "../include/cell.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/select.h>

// Main loop for a cell process
void cell_process_main(CellContext *ctx) {
    fd_set read_fds;
    Message msg;
    bool running = true;

    fprintf(stderr, "Cell process started at (%d, %d) with PID %d\n",
            ctx->state.x, ctx->state.y, getpid());

    while (running) {
        FD_ZERO(&read_fds);
        FD_SET(ctx->parent_read_fd, &read_fds);

        int max_fd = ctx->parent_read_fd;

        // Add neighbor file descriptors to the set
        for (int i = 0; i < ctx->neighbor_count; i++) {
            FD_SET(ctx->neighbors[i].read_fd, &read_fds);
            if (ctx->neighbors[i].read_fd > max_fd) {
                max_fd = ctx->neighbors[i].read_fd;
            }
        }

        // Wait for messages
        int activity = select(max_fd + 1, &read_fds, NULL, NULL, NULL);

        if (activity < 0) {
            perror("select error in cell process");
            break;
        }

        // Check for parent messages
        if (FD_ISSET(ctx->parent_read_fd, &read_fds)) {
            ssize_t n = read(ctx->parent_read_fd, &msg, sizeof(Message));
            if (n == sizeof(Message)) {
                cell_handle_message(ctx, &msg);

                if (msg.type == MSG_SHUTDOWN) {
                    running = false;
                }
            } else if (n == 0) {
                // Parent closed pipe, shutdown
                running = false;
            }
        }

        // Check for neighbor messages
        for (int i = 0; i < ctx->neighbor_count; i++) {
            if (FD_ISSET(ctx->neighbors[i].read_fd, &read_fds)) {
                ssize_t n = read(ctx->neighbors[i].read_fd, &msg, sizeof(Message));
                if (n == sizeof(Message)) {
                    cell_handle_message(ctx, &msg);
                }
            }
        }
    }

    fprintf(stderr, "Cell process at (%d, %d) shutting down\n",
            ctx->state.x, ctx->state.y);
}

// Handle incoming messages
void cell_handle_message(CellContext *ctx, Message *msg) {
    Message response;

    switch (msg->type) {
        case MSG_STATE_QUERY:
            // Respond with current state
            response.type = MSG_STATE_RESPONSE;
            response.x = ctx->state.x;
            response.y = ctx->state.y;
            response.alive = ctx->state.alive;
            response.generation = ctx->generation;
            write(ctx->parent_write_fd, &response, sizeof(Message));
            break;

        case MSG_UPDATE:
            // Update cell state
            ctx->state.alive = msg->alive;
            ctx->generation = msg->generation;
            break;

        case MSG_TICK:
            // Compute next generation
            {
                int alive_count = 0;
                cell_query_neighbors(ctx, &alive_count);

                bool next_state = cell_compute_next_state(ctx);

                // Send response with computed next state
                response.type = MSG_STATE_RESPONSE;
                response.x = ctx->state.x;
                response.y = ctx->state.y;
                response.alive = next_state;
                response.generation = msg->generation;
                write(ctx->parent_write_fd, &response, sizeof(Message));
            }
            break;

        case MSG_STATE_RESPONSE:
            // Received neighbor's state (used during tick computation)
            break;

        case MSG_SHUTDOWN:
            // Will be handled by main loop
            break;
    }
}

// Query all neighbors for their states
void cell_query_neighbors(CellContext *ctx, int *alive_count) {
    Message query;
    query.type = MSG_STATE_QUERY;
    query.x = ctx->state.x;
    query.y = ctx->state.y;
    query.generation = ctx->generation;

    *alive_count = 0;

    // Query each neighbor
    for (int i = 0; i < ctx->neighbor_count; i++) {
        // Send query
        write(ctx->neighbors[i].write_fd, &query, sizeof(Message));

        // Wait for response
        Message response;
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(ctx->neighbors[i].read_fd, &read_fds);

        struct timeval timeout;
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        int ret = select(ctx->neighbors[i].read_fd + 1, &read_fds, NULL, NULL, &timeout);

        if (ret > 0 && FD_ISSET(ctx->neighbors[i].read_fd, &read_fds)) {
            ssize_t n = read(ctx->neighbors[i].read_fd, &response, sizeof(Message));
            if (n == sizeof(Message) && response.type == MSG_STATE_RESPONSE) {
                if (response.alive) {
                    (*alive_count)++;
                }
            }
        }
    }

    ctx->state.neighbor_count = *alive_count;
}

// Compute next state based on Conway's rules
bool cell_compute_next_state(CellContext *ctx) {
    int alive_neighbors = ctx->state.neighbor_count;

    // Conway's Game of Life rules:
    // 1. Any live cell with 2 or 3 live neighbors survives
    // 2. Any dead cell with exactly 3 live neighbors becomes alive
    // 3. All other cells die or stay dead

    if (ctx->state.alive) {
        // Cell is currently alive
        return (alive_neighbors == 2 || alive_neighbors == 3);
    } else {
        // Cell is currently dead
        return (alive_neighbors == 3);
    }
}
