#ifndef CELL_H
#define CELL_H

#include <stdint.h>
#include <stdbool.h>

#define MAX_NEIGHBORS 8

// Cell state structure
typedef struct {
    int x;
    int y;
    bool alive;
    int neighbor_count;
} CellState;

// Message types for IPC
typedef enum {
    MSG_STATE_QUERY,      // Ask for cell's state
    MSG_STATE_RESPONSE,   // Response with cell's state
    MSG_UPDATE,           // Update cell's state
    MSG_TICK,             // Signal to compute next generation
    MSG_SHUTDOWN          // Signal to terminate process
} MessageType;

// IPC Message structure
typedef struct {
    MessageType type;
    int x;
    int y;
    bool alive;
    int generation;
} Message;

// Neighbor pipe information
typedef struct {
    int read_fd;
    int write_fd;
    int x;
    int y;
} NeighborPipe;

// Cell process context
typedef struct {
    CellState state;
    int parent_read_fd;
    int parent_write_fd;
    NeighborPipe neighbors[MAX_NEIGHBORS];
    int neighbor_count;
    int generation;
} CellContext;

// Function declarations
void cell_process_main(CellContext *ctx);
void cell_handle_message(CellContext *ctx, Message *msg);
bool cell_compute_next_state(CellContext *ctx);
void cell_query_neighbors(CellContext *ctx, int *alive_count);

#endif // CELL_H
