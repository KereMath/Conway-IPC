#!/bin/bash

echo "================================"
echo "Conway's Game of Life - IPC Demo"
echo "================================"
echo ""

# Check if backend is built
if [ ! -f "backend/bin/conway_server" ]; then
    echo "Building C backend..."
    make -C backend
    if [ $? -ne 0 ]; then
        echo "Failed to build backend"
        exit 1
    fi
    echo ""
fi

# Check if node_modules exists
if [ ! -d "node_modules" ]; then
    echo "Installing frontend dependencies..."
    npm install
    if [ $? -ne 0 ]; then
        echo "Failed to install dependencies"
        exit 1
    fi
    echo ""
fi

echo "Starting C backend server on port 8080..."
./backend/bin/conway_server 20 20 &
BACKEND_PID=$!

# Wait for backend to start
sleep 2

echo "Starting Angular frontend on port 4200..."
echo ""
echo "Open your browser at: http://localhost:4200"
echo ""
echo "Press Ctrl+C to stop both servers"
echo ""

# Trap Ctrl+C to kill both processes
trap "echo ''; echo 'Shutting down...'; kill $BACKEND_PID 2>/dev/null; exit" INT

# Start Angular dev server (this blocks)
npm start

# Cleanup
kill $BACKEND_PID 2>/dev/null
