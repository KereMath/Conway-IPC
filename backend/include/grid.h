#ifndef GRID_H
#define GRID_H

#include "cell.h"
#include <sys/types.h>

#define MAX_GRID_SIZE 50

// Grid cell info
typedef struct {
    pid_t pid;
    int read_fd;   // Parent reads from child
    int write_fd;  // Parent writes to child
    int x;
    int y;
} GridCell;

// Grid manager structure
typedef struct {
    int width;
    int height;
    GridCell cells[MAX_GRID_SIZE][MAX_GRID_SIZE];
    int generation;
} Grid;

// Function declarations
Grid* grid_create(int width, int height);
void grid_destroy(Grid *grid);
void grid_spawn_cells(Grid *grid);
void grid_set_cell_state(Grid *grid, int x, int y, bool alive);
void grid_tick(Grid *grid);
void grid_get_state(Grid *grid, bool state[MAX_GRID_SIZE][MAX_GRID_SIZE]);
void grid_setup_neighbor_pipes(Grid *grid);

#endif // GRID_H
