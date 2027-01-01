#pragma once
#include "catan/data_structures.hpp"
#include <array>
#include <cstddef>
#include <limits>
#include <stdexcept>

namespace catan {

struct BoardEdge {
    int id{-1};
    int a{-1};
    int b{-1};
    int weight{1};
    int owner{-1};

    bool occupied() const noexcept { return owner >= 0; }
};

struct AdjacentEdge {
    int edgeId{-1};
    int neighbor{-1};
};

struct RoadPath {
    ds::DynamicArray<int> vertices;
    ds::DynamicArray<int> edges;
    int totalCost{0};
    int woodCost{0};
    int brickCost{0};
    int newRoadCount{0};
    bool found{false};
};

// The graph stores each physical road edge once and references it from both endpoints.
// Vertex IDs are the board's canonical 0..53 IDs; edge IDs are 0..71.
class BoardGraph {
public:
    static constexpr int VertexCount = 54;
    static constexpr int EdgeCapacity = 72;

private:
    BoardEdge edges_[EdgeCapacity]{};
    ds::DynamicArray<AdjacentEdge> adjacency_[VertexCount];
    int vertexOwner_[VertexCount]{};
    int edgeCount_{0};

public:
    BoardGraph() {
        for (int& owner : vertexOwner_) owner = -1;
    }

    bool addEdge(int id, int a, int b, int weight) {
        if (id < 0 || id >= EdgeCapacity || a < 0 || a >= VertexCount ||
            b < 0 || b >= VertexCount || a == b || weight < 1 || weight > 3) {
            return false;
        }
        if (edges_[id].id != -1) return false;
        for (int i = 0; i < EdgeCapacity; ++i) {
            if (edges_[i].id != -1 &&
                ((edges_[i].a == a && edges_[i].b == b) ||
                 (edges_[i].a == b && edges_[i].b == a))) return false;
        }

        edges_[id] = {id, a, b, weight, -1};
        adjacency_[a].pushBack({id, b});
        adjacency_[b].pushBack({id, a});
        ++edgeCount_;
        return true;
    }

    const BoardEdge* edge(int id) const noexcept {
        return id >= 0 && id < EdgeCapacity && edges_[id].id != -1 ? &edges_[id] : nullptr;
    }

    BoardEdge* edge(int id) noexcept {
        return id >= 0 && id < EdgeCapacity && edges_[id].id != -1 ? &edges_[id] : nullptr;
    }

    const ds::DynamicArray<AdjacentEdge>& neighbors(int vertex) const {
        if (vertex < 0 || vertex >= VertexCount) throw std::out_of_range("BoardGraph vertex");
        return adjacency_[vertex];
    }

    int edgeCount() const noexcept { return edgeCount_; }

    bool setOwner(int edgeId, int playerId) {
        auto* e = edge(edgeId);
        if (!e || playerId < -1) return false;
        if (playerId >= 0 && e->owner >= 0 && e->owner != playerId) return false;
        e->owner = playerId;
        return true;
    }

    bool setVertexOwner(int vertex, int playerId) {
        if (vertex < 0 || vertex >= VertexCount || playerId < -1) return false;
        vertexOwner_[vertex] = playerId;
        return true;
    }

    int vertexOwner(int vertex) const {
        if (vertex < 0 || vertex >= VertexCount) throw std::out_of_range("BoardGraph vertex");
        return vertexOwner_[vertex];
    }

    // Backtracking DFS: an edge may be used once per path; vertices may repeat.
    // A building belonging to another player may be an endpoint, but blocks continuation.
    int longestRoad(int playerId) const {
        if (playerId < 0) return 0;
        bool used[EdgeCapacity]{};
        int best = 0;
        for (int start = 0; start < VertexCount; ++start) {
            longestRoadDfs(start, playerId, 0, used, best);
        }
        return best;
    }

    // Multi-source BFS over unoccupied edges. Sources are vertices already connected
    // to the player's existing road network; the returned path contains only new roads.
    RoadPath minimumNewRoads(int playerId, const int* sources, std::size_t sourceCount, int target) const {
        validateTarget(target);
        if (playerId < 0) throw std::invalid_argument("Invalid player ID");
        RoadPath result;
        if (!sources || sourceCount == 0) return result;

        int parentVertex[VertexCount];
        int parentEdge[VertexCount];
        bool visited[VertexCount]{};
        for (int i = 0; i < VertexCount; ++i) {
            parentVertex[i] = -1;
            parentEdge[i] = -1;
        }

        ds::CircularQueue<int> queue;
        for (std::size_t i = 0; i < sourceCount; ++i) {
            const int s = sources[i];
            if (s < 0 || s >= VertexCount) continue;
            if (vertexOwner_[s] >= 0 && vertexOwner_[s] != playerId) continue;
            if (!visited[s]) {
                visited[s] = true;
                queue.enqueue(s);
            }
        }

        while (!queue.empty()) {
            const int u = queue.dequeue();
            if (u == target) break;
            if (isOpponentVertex(u, playerId)) continue;
            const auto& adjacent = adjacency_[u];
            for (std::size_t i = 0; i < adjacent.size(); ++i) {
                const auto item = adjacent[i];
                const BoardEdge& e = edges_[item.edgeId];
                if (e.owner != -1 || visited[item.neighbor]) continue;
                if (isOpponentVertex(item.neighbor, playerId) && item.neighbor != target) {
                    // It can be reached as an endpoint, but cannot be traversed through.
                }
                visited[item.neighbor] = true;
                parentVertex[item.neighbor] = u;
                parentEdge[item.neighbor] = item.edgeId;
                queue.enqueue(item.neighbor);
            }
        }

        if (!visited[target]) return result;
        reconstructPath(target, parentVertex, parentEdge, result);
        result.newRoadCount = static_cast<int>(result.edges.size());
        result.totalCost = result.newRoadCount;
        result.woodCost = result.newRoadCount;
        result.brickCost = result.newRoadCount;
        result.found = true;
        return result;
    }

    // Multi-source Dijkstra over unoccupied edges, using the project's custom min heap.
    // Edge weight is the required wood amount and also the required brick amount.
    RoadPath minimumRoadCost(int playerId, const int* sources, std::size_t sourceCount, int target) const {
        validateTarget(target);
        if (playerId < 0) throw std::invalid_argument("Invalid player ID");
        RoadPath result;
        if (!sources || sourceCount == 0) return result;

        struct HeapItem {
            int distance;
            int vertex;
        };
        struct HeapLess {
            bool operator()(const HeapItem& a, const HeapItem& b) const noexcept {
                return a.distance < b.distance;
            }
        };

        constexpr int Infinity = std::numeric_limits<int>::max();
        int distance[VertexCount];
        int parentVertex[VertexCount];
        int parentEdge[VertexCount];
        bool settled[VertexCount]{};
        for (int i = 0; i < VertexCount; ++i) {
            distance[i] = Infinity;
            parentVertex[i] = -1;
            parentEdge[i] = -1;
        }

        ds::MinHeap<HeapItem, HeapLess> heap;
        for (std::size_t i = 0; i < sourceCount; ++i) {
            const int s = sources[i];
            if (s < 0 || s >= VertexCount) continue;
            if (vertexOwner_[s] >= 0 && vertexOwner_[s] != playerId) continue;
            if (distance[s] != 0) {
                distance[s] = 0;
                heap.insert({0, s});
            }
        }

        while (!heap.empty()) {
            const HeapItem item = heap.extractMin();
            const int u = item.vertex;
            if (settled[u] || item.distance != distance[u]) continue;
            settled[u] = true;
            if (u == target) break;
            if (isOpponentVertex(u, playerId)) continue;

            const auto& adjacent = adjacency_[u];
            for (std::size_t i = 0; i < adjacent.size(); ++i) {
                const auto next = adjacent[i];
                const BoardEdge& e = edges_[next.edgeId];
                if (e.owner != -1 || settled[next.neighbor]) continue;
                const int candidate = distance[u] + e.weight;
                if (candidate < distance[next.neighbor]) {
                    distance[next.neighbor] = candidate;
                    parentVertex[next.neighbor] = u;
                    parentEdge[next.neighbor] = next.edgeId;
                    heap.insert({candidate, next.neighbor});
                }
            }
        }

        if (distance[target] == Infinity) return result;
        reconstructPath(target, parentVertex, parentEdge, result);
        result.totalCost = distance[target];
        result.woodCost = distance[target];
        result.brickCost = distance[target];
        result.newRoadCount = static_cast<int>(result.edges.size());
        result.found = true;
        return result;
    }

private:
    void validateTarget(int target) const {
        if (target < 0 || target >= VertexCount) throw std::out_of_range("BoardGraph target");
    }

    bool isOpponentVertex(int vertex, int playerId) const noexcept {
        return vertexOwner_[vertex] >= 0 && vertexOwner_[vertex] != playerId;
    }

    void longestRoadDfs(int vertex, int playerId, int length,
                        bool (&used)[EdgeCapacity], int& best) const {
        if (length > best) best = length;
        if (length > 0 && vertexOwner_[vertex] >= 0 && vertexOwner_[vertex] != playerId) return;

        const auto& adjacent = adjacency_[vertex];
        for (std::size_t i = 0; i < adjacent.size(); ++i) {
            const auto next = adjacent[i];
            const BoardEdge& e = edges_[next.edgeId];
            if (e.owner != playerId || used[next.edgeId]) continue;
            used[next.edgeId] = true;
            longestRoadDfs(next.neighbor, playerId, length + 1, used, best);
            used[next.edgeId] = false;
        }
    }

    static void reconstructPath(int target, const int* parentVertex, const int* parentEdge,
                                RoadPath& result) {
        ds::Stack<int> reverseVertices;
        ds::Stack<int> reverseEdges;
        int current = target;
        reverseVertices.push(current);
        while (parentVertex[current] != -1) {
            reverseEdges.push(parentEdge[current]);
            current = parentVertex[current];
            reverseVertices.push(current);
        }
        while (!reverseVertices.empty()) result.vertices.pushBack(reverseVertices.pop());
        while (!reverseEdges.empty()) result.edges.pushBack(reverseEdges.pop());
    }
};

} // namespace catan
