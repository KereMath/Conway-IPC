# Conway-IPC

Conway's Game of Life where every grid cell is its own Unix process — 400 processes on the default 20x20 grid — coordinated over pipes by a parent process and exposed through a from-scratch HTTP server written directly on POSIX sockets.

## What it is

A deliberately over-engineered Game of Life built to exercise Unix systems programming rather than to run Life fast:

- **C backend** (`backend/`): a parent "grid manager" process `fork()`s one child process per cell. Each cell gets two `pipe()`s (commands in, responses out) and runs a `select()`-based event loop, exchanging fixed-size binary messages with the parent. The same parent process serves a small REST API over a hand-written HTTP/1.1 server — plain `socket`/`bind`/`listen`/`accept`, manual request parsing and response assembly, no libraries — on port 8081.
- **Angular 17 frontend** (`src/`): a split-screen UI with a drawing canvas on the left and a live simulation view on the right, talking to the backend through the dev-server proxy (`proxy.conf.json`).
- **Benchmark tooling**: `benchmark.py` measures tick latency over the REST API; measured results are recorded in `BENCHMARK_RESULTS.txt`.

## Why it exists

This is an educational systems-programming project. Any array-based Life implementation is orders of magnitude faster; the point here is to make operating-system concepts concrete and observable: process creation and teardown (`fork`, `waitpid`), pipe-based IPC with structured messages, `select()` event loops, coordinator-style synchronization, and a bare-metal HTTP server. It also turned into an honest case study in profiling: the repo's own benchmark shows that pipe IPC — not the Game of Life computation — dominates runtime (see below).

## How it works

### Process model

On startup, `conway_server` binds port 8081 and then spawns the grid (`grid_spawn_cells` in `backend/src/grid.c`): for each of the `width x height` cells it creates two pipes and forks a child. The child runs `cell_process_main` (`backend/src/cell.c`), which blocks in `select()` waiting for messages on its parent pipe and answers with fixed-size `Message` structs (`backend/include/cell.h`): `MSG_STATE_QUERY` / `MSG_STATE_RESPONSE`, `MSG_UPDATE`, `MSG_SHUTDOWN`. On shutdown the parent broadcasts `MSG_SHUTDOWN`, closes the pipes, and reaps every child with `waitpid`.

### Tick flow

A generation advance (`POST /api/tick`, handled in `backend/src/server.c` → `grid_tick` in `grid.c`) works like this:

1. The parent queries all cells for their current state, one blocking write/read pair per cell.
2. The parent computes the next generation **centrally**, restricted to the bounding box of live cells expanded by one (an optimization that skips empty regions).
3. The parent pushes the new state to every cell via `MSG_UPDATE` and returns the new generation number over HTTP.

Note an honest architectural detail: although `cell.c` contains a per-cell rule engine (`MSG_TICK`, `cell_query_neighbors`, `cell_compute_next_state`), that path is never triggered — the parent never sends `MSG_TICK`, and direct cell-to-cell neighbor pipes are stubbed out (`grid_setup_neighbor_pipes`). In the running system, cell processes are isolated state holders coordinated by the parent, and the Game of Life rules execute in the parent.

### HTTP API

| Method | Path | Effect |
| --- | --- | --- |
| GET | `/api/state` | Grid dimensions, generation counter, list of live cells |
| POST | `/api/set` | Set one cell: `{"x":5,"y":5,"alive":1}` |
| POST | `/api/tick` | Advance one generation |
| POST | `/api/clear` | Kill all live cells |

CORS headers are sent on every response and `OPTIONS` preflights are answered, so the Angular dev server can talk to it directly.

## Building & running

Requirements: a POSIX system (Linux, macOS, or WSL), `gcc` and `make` for the backend; Node.js and npm for the frontend; Python 3 with `requests` for the benchmark.

### Backend

```sh
make -C backend                    # builds backend/bin/conway_server
./backend/bin/conway_server        # default 20x20 grid = 400 cell processes
./backend/bin/conway_server 30 30  # custom size, up to 50x50 (MAX_GRID_SIZE)
```

Equivalent npm wrappers exist: `npm run build-backend` and `npm run start-backend`. The server listens on **port 8081** (hardcoded in `backend/include/server.h`) and forks the cell processes at startup. Other targets: `make -C backend clean`, `make -C backend debug` (adds `-g -DDEBUG`), `make -C backend run`.

### Frontend

```sh
npm install
npm start        # ng serve on http://localhost:4200, proxies /api to :8081
```

Open `http://localhost:4200`, draw a pattern on the left canvas, load it to the grid, then step manually or auto-run with a 50–1000 ms interval.

`./start.sh` builds and launches both together (its banner mentions port 8080, but the server actually listens on 8081).

### Driving it with curl

```sh
curl http://localhost:8081/api/state
curl -X POST http://localhost:8081/api/set -H "Content-Type: application/json" -d '{"x":5,"y":5,"alive":1}'
curl -X POST http://localhost:8081/api/tick
curl -X POST http://localhost:8081/api/clear
```

### Benchmark

With the server running:

```sh
pip install requests   # no requirements.txt is provided
python3 benchmark.py
```

Measured results (`BENCHMARK_RESULTS.txt`, 20x20 grid): roughly 28–29 ms per tick, of which about 95% is spent querying the 400 processes over pipes. The bounding-box optimization cuts the rule computation ~26x (400 cells to ~15 for a blinker) yet improves the total by only ~2% — Amdahl's Law in action: IPC, not computation, is the bottleneck.

## Status & caveats

Working demo with known, intentional limitations:

- **Centralized computation.** Conway's rules run in the parent, not in the cells; the per-cell tick path in `cell.c` is unreachable, and cell-to-cell neighbor pipes were never wired (parent-mediated by design). Cells are process-per-cell state holders, not autonomous actors.
- **Sequential IPC.** The parent talks to the 400 cells one at a time (blocking write then read), which is where nearly all tick time goes.
- **Minimal HTTP server.** Single-threaded and blocking, one request at a time; reads only the first 4 KB of a request; parses the request line and JSON bodies with `sscanf` (the `/api/set` body must match the exact key order shown above). No TLS, no auth, CORS wide open — local demo use only.
- **Fixed limits.** Grid capped at 50x50 (`MAX_GRID_SIZE`); port 8081 hardcoded; grid edges are not toroidal; no state persistence.
- **Platform.** Unix-only (`fork`/`pipe`/`select`, BSD sockets); will not build on native Windows — use WSL.
- **Housekeeping.** `ARCHITECTURE.md` and `start.sh` mention port 8080 while the code uses 8081; `package.json` declares MIT but the repository does not yet contain a LICENSE file.