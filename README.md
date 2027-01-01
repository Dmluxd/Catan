# Catan

Multiplayer Catan desktop game built with Electron, React, TypeScript, and a C++ authoritative TCP server.

## Stack
- Electron + React + TypeScript desktop client
- C++20 game server and engine
- TCP sockets, UTF-8 JSON messages
- CMake build system

## Development status
Initial repository scaffold. Game rules, custom data structures, graph algorithms, networking, persistence, and complete UI are still under implementation.

## Requirements
- Node.js 20+
- npm
- C++20 compiler
- CMake 3.24+

## Server build

    cmake -S server -B build/server
    cmake --build build/server --config Release
