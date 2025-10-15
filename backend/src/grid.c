#include "../include/grid.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/time.h>

// Create a new grid
Grid* grid_create(int width, int height) {
    if (width > MAX_GRID_SIZE || height > MAX_GRID_SIZE) {
        fprintf(stderr, "Grid size exceeds maximum: %dx%d (max: %d)\n",
                width, height, MAX_GRID_SIZE);
        return NULL;
    }

    Grid *grid = (Grid*)malloc(sizeof(Grid));
    if (!grid) {
        perror("Failed to allocate grid");
        return NULL;
    }

    grid->width = width;
    grid->height = height;
    grid->generation = 0;

    // Initialize all cells
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            grid->cells[y][x].pid = 0;
            grid->cells[y][x].read_fd = -1;
            grid->cells[y][x].write_fd = -1;
            grid->cells[y][x].x = x;
            grid->cells[y][x].y = y;
        }
    }
    return grid;
}

// Destroy grid and kill all cell processes
void grid_destroy(Grid *grid) {
    if (!grid) return;

    Message shutdown_msg;
    shutdown_msg.type = MSG_SHUTDOWN;

    // Send shutdown to all cells
    for (int y = 0; y < grid->height; y++) {
        for (int x = 0; x < grid->width; x++) {
            if (grid->cells[y][x].pid > 0) {
                write(grid->cells[y][x].write_fd, &shutdown_msg, sizeof(Message));
            }
        }
    }

    // Wait for all processes and close pipes
    for (int y = 0; y < grid->height; y++) {
        for (int x = 0; x < grid->width; x++) {
            if (grid->cells[y][x].pid > 0) {
                close(grid->cells[y][x].read_fd);
                close(grid->cells[y][x].write_fd);
                waitpid(grid->cells[y][x].pid, NULL, 0);
            }
        }
    }

    free(grid);
}

// Spawn all cell processes
void grid_spawn_cells(Grid *grid) {
    if (!grid) return;

    for (int y = 0; y < grid->height; y++) {
        for (int x = 0; x < grid->width; x++) {
            int parent_to_child[2];  // Parent writes, child reads
            int child_to_parent[2];  // Child writes, parent reads

            if (pipe(parent_to_child) == -1) {
                perror("pipe failed");
                continue;
            }

            if (pipe(child_to_parent) == -1) {
                perror("pipe failed");
                close(parent_to_child[0]);
                close(parent_to_child[1]);
                continue;
            }

            pid_t pid = fork();

            if (pid < 0) {
                perror("fork failed");
                close(parent_to_child[0]);
                close(parent_to_child[1]);
                close(child_to_parent[0]);
                close(child_to_parent[1]);
                continue;
            }

            if (pid == 0) {
                // Child process (cell)
                close(parent_to_child[1]);  // Close write end
                close(child_to_parent[0]);   // Close read end

                CellContext ctx;
                ctx.state.x = x;
                ctx.state.y = y;
                ctx.state.alive = false;
                ctx.state.neighbor_count = 0;
                ctx.parent_read_fd = parent_to_child[0];
                ctx.parent_write_fd = child_to_parent[1];
                ctx.neighbor_count = 0;
                ctx.generation = 0;

                // This will be set up later by parent
                for (int i = 0; i < MAX_NEIGHBORS; i++) {
                    ctx.neighbors[i].read_fd = -1;
                    ctx.neighbors[i].write_fd = -1;
                }

                cell_process_main(&ctx);

                close(parent_to_child[0]);
                close(child_to_parent[1]);
                exit(0);
            } else {
                // Parent process
                close(parent_to_child[0]);  // Close read end
                close(child_to_parent[1]);   // Close write end

                grid->cells[y][x].pid = pid;
                grid->cells[y][x].write_fd = parent_to_child[1];
                grid->cells[y][x].read_fd = child_to_parent[0];
                grid->cells[y][x].x = x;
                grid->cells[y][x].y = y;

                fprintf(stderr, "Spawned cell at (%d, %d) with PID %d\n", x, y, pid);
            }
        }
    }

    // Small delay to let processes initialize
    usleep(100000);
}

// Set cell state
void grid_set_cell_state(Grid *grid, int x, int y, bool alive) {
    if (!grid || x < 0 || x >= grid->width || y < 0 || y >= grid->height) {
        return;
    }

    Message msg;
    msg.type = MSG_UPDATE;
    msg.x = x;
    msg.y = y;
    msg.alive = alive;
    msg.generation = grid->generation;

    write(grid->cells[y][x].write_fd, &msg, sizeof(Message));
}

// Trigger one generation tick
void grid_tick(Grid *grid) {
    if (!grid) return;

    grid->generation++;

#ifdef DEBUG_TIMING
    // Timing: Start (only in debug mode)
    struct timeval start, end;
    gettimeofday(&start, NULL);
#endif

    // First, get current state from all cells
    bool current_states[MAX_GRID_SIZE][MAX_GRID_SIZE];
    grid_get_state(grid, current_states);

    // OPTIMIZATION: Find bounding box of alive cells
    int min_x = grid->width, max_x = -1;
    int min_y = grid->height, max_y = -1;

    for (int y = 0; y < grid->height; y++) {
        for (int x = 0; x < grid->width; x++) {
            if (current_states[y][x]) {
                if (x < min_x) min_x = x;
                if (x > max_x) max_x = x;
                if (y < min_y) min_y = y;
                if (y > max_y) max_y = y;
            }
        }
    }

    // If no alive cells, skip computation
    if (max_x == -1) {
        return;
    }

    // Expand bounding box by 1 for potential births
    min_x = (min_x > 0) ? min_x - 1 : 0;
    max_x = (max_x < grid->width - 1) ? max_x + 1 : grid->width - 1;
    min_y = (min_y > 0) ? min_y - 1 : 0;
    max_y = (max_y < grid->height - 1) ? max_y + 1 : grid->height - 1;

    // Compute next state using Conway's rules (ONLY for active region!)
    bool new_states[MAX_GRID_SIZE][MAX_GRID_SIZE] = {false};

    for (int y = min_y; y <= max_y; y++) {
        for (int x = min_x; x <= max_x; x++) {
            // Count alive neighbors
            int alive_neighbors = 0;
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    if (dx == 0 && dy == 0) continue; // Skip self

                    int nx = x + dx;
                    int ny = y + dy;

                    // Check bounds
                    if (nx >= 0 && nx < grid->width && ny >= 0 && ny < grid->height) {
                        if (current_states[ny][nx]) {
                            alive_neighbors++;
                        }
                    }
                }
            }

            // Apply Conway's rules
            bool current = current_states[y][x];
            if (current) {
                // Cell is alive
                new_states[y][x] = (alive_neighbors == 2 || alive_neighbors == 3);
            } else {
                // Cell is dead
                new_states[y][x] = (alive_neighbors == 3);
            }
        }
    }

    // Update all cells with new states
    for (int y = 0; y < grid->height; y++) {
        for (int x = 0; x < grid->width; x++) {
            grid_set_cell_state(grid, x, y, new_states[y][x]);
        }
    }

#ifdef DEBUG_TIMING
    // Timing: End and print (only in debug mode)
    gettimeofday(&end, NULL);
    long microseconds = (end.tv_sec - start.tv_sec) * 1000000 + (end.tv_usec - start.tv_usec);
    int bbox_cells = (max_x - min_x + 1) * (max_y - min_y + 1);
    fprintf(stderr, "[TIMING] Gen %d: %.3f ms (bbox: %dx%d = %d cells / %d total)\n",
            grid->generation, microseconds / 1000.0,
            (max_x - min_x + 1), (max_y - min_y + 1),
            bbox_cells, grid->width * grid->height);
#endif
}

// Get current grid state
void grid_get_state(Grid *grid, bool state[MAX_GRID_SIZE][MAX_GRID_SIZE]) {
    if (!grid) return;

    Message query;
    query.type = MSG_STATE_QUERY;

    for (int y = 0; y < grid->height; y++) {
        for (int x = 0; x < grid->width; x++) {
            write(grid->cells[y][x].write_fd, &query, sizeof(Message));

            Message response;
            ssize_t n = read(grid->cells[y][x].read_fd, &response, sizeof(Message));
            if (n == sizeof(Message) && response.type == MSG_STATE_RESPONSE) {
                state[y][x] = response.alive;
            } else {
                state[y][x] = false;
            }
        }
    }
}

// Setup neighbor pipes for inter-cell communication
// This is a simplified version - in a full implementation,
// you would need to pass neighbor pipe file descriptors to child processes
void grid_setup_neighbor_pipes(Grid *grid) {
    // Note: This is complex because we need to pass file descriptors
    // between processes. For simplicity, we'll have cells query neighbors
    // through the parent process in this implementation.
    // A more advanced version would use SCM_RIGHTS to pass FDs between processes.
    fprintf(stderr, "Neighbor pipe setup completed (parent-mediated)\n");
}
