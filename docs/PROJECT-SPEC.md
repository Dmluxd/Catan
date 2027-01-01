# Project Specification

This summary is derived from the supplied Final Project PDF. The course document is authoritative where it differs from commercial Catan rules.

## Scope
- Digital Catan for 3 or 4 human players; player count is fixed before a match.
- One central server and independent clients. Clients do not communicate directly.
- Localhost or local-network operation is sufficient; no public internet service is required.
- The server owns game state, dice/card outcomes, validation, and state transitions.
- Persist multiple match results locally; provide player rankings and match reports.
- Board topology: 19 hexes, 54 vertices, 72 edges. Each shared vertex and edge is represented once.
- A schematic board is acceptable; advanced animation, audio, and 3D are not required.

## Required custom structures
Implement these directly rather than substituting standard-library containers for the required core structures:
- Dynamic array
- Singly linked list
- Stack
- Circular queue
- Hash map (collision handling and rehash)
- Adjacency-list graph
- Min heap
- AVL tree
- Merge sort
- Binary search

## Required graph algorithms
- Backtracking DFS for each player's longest road. Edges cannot repeat; vertices may repeat; paths may start/end at an opponent-occupied vertex but cannot pass through one.
- Multi-source BFS for the minimum number of new roads to a destination.
- Multi-source Dijkstra for minimum total road cost, using the custom min heap. Free edges have weights 1–3; weight w costs w wood and w brick.

## Networking
- TCP sockets with configurable address and port.
- UTF-8 JSON messages with explicit framing; newline-delimited JSON is acceptable.
- Fully received requests are enqueued with session identity and processed sequentially by a central queue.
- Validate player identity, game phase, inputs, resources, and legal action conditions on the server.
- Apply valid changes atomically, increment state version, and return state or a clear error.
- Support multiple independent clients.

## Evaluation
The rubric totals 100 points. Custom data structures and algorithms are explicitly graded; extra features do not replace missing required work. The PDF assigns 15 points to game rules, 15 to client-server architecture, and 20 to the GUI.
