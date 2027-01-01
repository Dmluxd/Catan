#pragma once

#include "catan/board_graph.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <random>
#include <stdexcept>

namespace catan {

enum class ResourceType : int {
    Wood = 0,
    Brick = 1,
    Wheat = 2,
    Wool = 3,
    Ore = 4,
    Desert = 5
};

struct Tile {
    int id{-1};
    int axialQ{0};
    int axialR{0};
    ResourceType resource{ResourceType::Desert};
    int tokenNumber{0};
    bool hasRobber{false};
    std::array<int, 6> vertices{};
    std::array<int, 6> edges{};
};

struct BoardVertexPosition {
    int x{0};
    int y{0};
};

class BoardTopology {
public:
    static constexpr int TileCount = 19;
    static constexpr std::array<int, 5> RowLengths{3, 4, 5, 4, 3};
    static constexpr std::array<int, 6> ResourceCounts{4, 3, 4, 4, 3, 1};
    static constexpr std::array<int, 18> NumberTokens{
        2, 12, 3, 3, 4, 4, 5, 5, 6, 6, 8, 8, 9, 9, 10, 10, 11, 11
    };

private:
    BoardGraph graph_;
    std::array<Tile, TileCount> tiles_{};
    std::array<BoardVertexPosition, BoardGraph::VertexCount> vertexPositions_{};
    int vertexCount_{0};
    int robberTileId_{-1};
    std::uint32_t seed_{0};

    static std::int64_t pointKey(int x, int y) noexcept {
        return (static_cast<std::int64_t>(static_cast<std::uint32_t>(x)) << 32) |
               static_cast<std::uint32_t>(y);
    }

    static std::int64_t edgeKey(int a, int b) noexcept {
        if (a > b) { const int t = a; a = b; b = t; }
        return (static_cast<std::int64_t>(a) << 32) | static_cast<std::uint32_t>(b);
    }

    static void axialRow(int row, int& qStart, int& qEnd) noexcept {
        static constexpr int starts[5] = {0, -1, -2, -2, -2};
        static constexpr int ends[5] = {2, 2, 2, 1, 0};
        qStart = starts[row];
        qEnd = ends[row];
    }

    void assignTerrainAndTokens(std::mt19937& rng) {
        std::array<ResourceType, TileCount> resources{
            ResourceType::Wood, ResourceType::Wood, ResourceType::Wood, ResourceType::Wood,
            ResourceType::Brick, ResourceType::Brick, ResourceType::Brick,
            ResourceType::Wheat, ResourceType::Wheat, ResourceType::Wheat, ResourceType::Wheat,
            ResourceType::Wool, ResourceType::Wool, ResourceType::Wool, ResourceType::Wool,
            ResourceType::Ore, ResourceType::Ore, ResourceType::Ore,
            ResourceType::Desert
        };
        std::shuffle(resources.begin(), resources.end(), rng);
        std::array<int, NumberTokens.size()> numbers = NumberTokens;
        std::shuffle(numbers.begin(), numbers.end(), rng);

        std::size_t numberIndex = 0;
        for (int i = 0; i < TileCount; ++i) {
            tiles_[i].resource = resources[i];
            tiles_[i].hasRobber = resources[i] == ResourceType::Desert;
            tiles_[i].tokenNumber = tiles_[i].hasRobber ? 0 : numbers[numberIndex++];
            if (tiles_[i].hasRobber) robberTileId_ = i;
        }
        if (numberIndex != NumberTokens.size() || robberTileId_ < 0) {
            throw std::logic_error("Invalid resource or number-token distribution");
        }
    }

public:
    explicit BoardTopology(std::uint32_t seed = 0xCA7A2027u) {
        build(seed);
    }

    void build(std::uint32_t seed = 0xCA7A2027u) {
        if (vertexCount_ != 0 || graph_.edgeCount() != 0) {
            throw std::logic_error("BoardTopology::build may only be called once");
        }
        seed_ = seed;
        ds::HashMap<std::int64_t, int> vertexIds;
        ds::HashMap<std::int64_t, int> edgeIds;
        std::mt19937 rng(seed);
        std::uniform_int_distribution<int> roadWeight(1, 3);

        int tileIndex = 0;
        for (int row = 0; row < 5; ++row) {
            int qStart = 0, qEnd = 0;
            axialRow(row, qStart, qEnd);
            const int axialR = row - 2;

            for (int q = qStart; q <= qEnd; ++q) {
                Tile& tile = tiles_[tileIndex];
                tile.id = tileIndex;
                tile.axialQ = q;
                tile.axialR = axialR;
                const int centerX = 4 * q + 2 * axialR;
                const int centerY = 3 * axialR;
                static constexpr int cornerX[6] = {0, 2, 2, 0, -2, -2};
                static constexpr int cornerY[6] = {-2, -1, 1, 2, 1, -1};

                for (int corner = 0; corner < 6; ++corner) {
                    const int x = centerX + cornerX[corner];
                    const int y = centerY + cornerY[corner];
                    const auto key = pointKey(x, y);
                    int* existing = vertexIds.get(key);
                    int vertexId = -1;
                    if (existing) {
                        vertexId = *existing;
                    } else {
                        if (vertexCount_ >= BoardGraph::VertexCount) {
                            throw std::logic_error("Generated more than 54 board vertices");
                        }
                        vertexId = vertexCount_++;
                        vertexIds.put(key, vertexId);
                        vertexPositions_[vertexId] = {x, y};
                    }
                    tile.vertices[corner] = vertexId;
                }

                for (int side = 0; side < 6; ++side) {
                    const int a = tile.vertices[side];
                    const int b = tile.vertices[(side + 1) % 6];
                    const auto key = edgeKey(a, b);
                    int* existing = edgeIds.get(key);
                    int edgeId = -1;
                    if (existing) {
                        edgeId = *existing;
                    } else {
                        edgeId = edgeIds.size() == BoardGraph::EdgeCapacity
                            ? -1 : static_cast<int>(edgeIds.size());
                        if (edgeId < 0 || !graph_.addEdge(edgeId, a, b, roadWeight(rng))) {
                            throw std::logic_error("Failed to create canonical board edge");
                        }
                        edgeIds.put(key, edgeId);
                    }
                    tile.edges[side] = edgeId;
                }
                ++tileIndex;
            }
        }

        if (tileIndex != TileCount || vertexCount_ != BoardGraph::VertexCount ||
            graph_.edgeCount() != BoardGraph::EdgeCapacity) {
            throw std::logic_error("Invalid Catan topology: expected 19 tiles, 54 vertices and 72 edges");
        }
        assignTerrainAndTokens(rng);
    }

    const BoardGraph& graph() const noexcept { return graph_; }
    BoardGraph& graph() noexcept { return graph_; }

    const Tile& tile(int id) const {
        if (id < 0 || id >= TileCount) throw std::out_of_range("BoardTopology tile");
        return tiles_[id];
    }

    const BoardVertexPosition& vertexPosition(int id) const {
        if (id < 0 || id >= vertexCount_) throw std::out_of_range("BoardTopology vertex");
        return vertexPositions_[id];
    }

    int tileCount() const noexcept { return TileCount; }
    int vertexCount() const noexcept { return vertexCount_; }
    int edgeCount() const noexcept { return graph_.edgeCount(); }
    int robberTileId() const noexcept { return robberTileId_; }
    std::uint32_t seed() const noexcept { return seed_; }
};

} // namespace catan
