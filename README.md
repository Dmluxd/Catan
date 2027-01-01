# Catan

Multiplayer Catan desktop game built with Electron, React, TypeScript, and a C++ authoritative TCP server.

## Stack
- Electron + React + TypeScript desktop client
- C++20 game server and engine
- TCP sockets with newline-delimited UTF-8 JSON (NDJSON)
- CMake build system

## Current implementation
- Custom data structures and board graph algorithms.
- Deterministic 19-hex board topology (54 vertices, 72 edges).
- Initial game model and core construction/resource rules.
- TCP server foundation with multiple client connections and a single sequential request dispatcher.
- Session-bound player joining, state snapshots, and host-controlled setup start.

The networking protocol is intentionally being implemented incrementally. Gameplay actions beyond joining, reading state, and starting setup are not exposed over TCP yet.

## Requirements
- Node.js 20+
- npm
- C++20 compiler
- CMake 3.24+

## Build server

    cmake -S server -B build/server
    cmake --build build/server --config Release

## Run server

    ./build/server/catan-server
    ./build/server/catan-server 127.0.0.1 45454 4

Arguments are optional and mean: bind IPv4 address, TCP port, and player count (3 or 4). The default is `127.0.0.1:45454` with 3 players. Bind to `0.0.0.0` to accept connections from the local network; only do this on a trusted network.

## Initial TCP protocol

Messages are UTF-8 JSON objects terminated by a newline. The server sends a connection greeting immediately after accept.

Join a seat:

    {"action":"join","name":"Alice"}

Read the public lobby/game snapshot:

    {"action":"state"}

Start setup (only the session assigned player ID 0 can request this, and all seats must be joined):

    {"action":"start_setup"}

Each request receives one JSON response line. The server assigns player IDs in join order. A session can join only once. The request dispatcher processes complete lines sequentially, so game-state mutations are serialized.

## Tests

    ctest --test-dir build/server --output-on-failure

The current automated suite covers the implemented data structures, board algorithms, game-model behavior, and TCP JSON helper routines. It does not yet verify a live multi-client socket session or the complete Catan gameplay protocol.
