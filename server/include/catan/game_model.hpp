#pragma once

#include "catan/board_topology.hpp"
#include "catan/data_structures.hpp"

#include <array>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>

namespace catan {

enum class GamePhase : std::uint8_t {
    Lobby,
    Setup,
    Playing,
    Finished
};

enum class BuildingType : std::uint8_t {
    None,
    Settlement,
    City
};

enum class DevelopmentCardType : std::uint8_t {
    Knight,
    RoadBuilding,
    YearOfPlenty,
    Monopoly,
    VictoryPoint
};

struct ResourceSet {
    int wood{0};
    int brick{0};
    int wheat{0};
    int wool{0};
    int ore{0};

    int total() const noexcept { return wood + brick + wheat + wool + ore; }
    bool nonNegative() const noexcept {
        return wood >= 0 && brick >= 0 && wheat >= 0 && wool >= 0 && ore >= 0;
    }
    bool contains(const ResourceSet& cost) const noexcept {
        return wood >= cost.wood && brick >= cost.brick &&
               wheat >= cost.wheat && wool >= cost.wool && ore >= cost.ore;
    }
    ResourceSet& operator+=(const ResourceSet& other) noexcept {
        wood += other.wood; brick += other.brick; wheat += other.wheat;
        wool += other.wool; ore += other.ore;
        return *this;
    }
    ResourceSet& operator-=(const ResourceSet& other) noexcept {
        wood -= other.wood; brick -= other.brick; wheat -= other.wheat;
        wool -= other.wool; ore -= other.ore;
        return *this;
    }
    friend ResourceSet operator+(ResourceSet a, const ResourceSet& b) noexcept { return a += b; }
    friend ResourceSet operator-(ResourceSet a, const ResourceSet& b) noexcept { return a -= b; }
    friend bool operator==(const ResourceSet& a, const ResourceSet& b) noexcept {
        return a.wood == b.wood && a.brick == b.brick && a.wheat == b.wheat &&
               a.wool == b.wool && a.ore == b.ore;
    }
};

struct Player {
    int id{-1};
    std::string name;
    ResourceSet resources{};
    int victoryPoints{0};
    int knightsPlayed{0};
    int roadsBuilt{0};
    int settlementsBuilt{0};
    int citiesBuilt{0};
    bool connected{false};
    bool ready{false};
    ds::DynamicArray<DevelopmentCardType> developmentCards;
};

struct Vertex {
    int id{-1};
    int ownerPlayerId{-1};
    BuildingType building{BuildingType::None};
};

struct Edge {
    int id{-1};
    int endpointA{-1};
    int endpointB{-1};
    int roadLength{1};
    int ownerPlayerId{-1};
};

struct Trade {
    std::uint64_t id{0};
    int proposerPlayerId{-1};
    int targetPlayerId{-1}; // -1 means offered to every other player.
    ResourceSet offered{};
    ResourceSet requested{};
    bool accepted{false};
    bool cancelled{false};
};

struct GameEvent {
    std::uint64_t sequence{0};
    std::uint64_t stateVersion{0};
    int actorPlayerId{-1};
    std::string type;
    std::string publicDescription;
    std::string privateDescription;
};

struct MatchResult {
    std::uint64_t matchId{0};
    std::string startedAt;
    std::string finishedAt;
    int winnerPlayerId{-1};
    int turnCount{0};
    ds::DynamicArray<Player> players;
};

struct PlayerProfile {
    std::string name;
    int matchesPlayed{0};
    int matchesWon{0};
    int totalVictoryPoints{0};
    int bestVictoryPoints{0};
};

struct ResourceBank {
    ResourceSet available{};
};

struct DiceRollResult {
    int firstDie{0};
    int secondDie{0};
    int total{0};
    bool productionResolved{false};
};

class GameState {
public:
    static constexpr int MinimumPlayers = 3;
    static constexpr int MaximumPlayers = 4;

private:
    BoardTopology board_;
    std::array<Player, MaximumPlayers> players_{};
    std::array<Vertex, BoardGraph::VertexCount> vertices_{};
    std::array<Edge, BoardGraph::EdgeCapacity> edges_{};
    ResourceBank bank_{};
    ds::DynamicArray<GameEvent> events_;
    ds::DynamicArray<Trade> trades_;
    int playerCount_{0};
    int currentPlayerIndex_{0};
    GamePhase phase_{GamePhase::Lobby};
    std::uint64_t stateVersion_{0};
    std::uint64_t nextEventSequence_{1};
    std::uint64_t nextTradeId_{1};
    int turnCount_{0};
    std::mt19937 diceRng_;

public:
    explicit GameState(int playerCount, std::uint32_t seed = 0xCA7A2027u)
        : board_(seed), playerCount_(playerCount), diceRng_(seed ^ 0x9E3779B9u) {
        if (playerCount < MinimumPlayers || playerCount > MaximumPlayers) {
            throw std::invalid_argument("Catan requires exactly 3 or 4 players");
        }
        bank_.available = {19, 19, 19, 19, 19};
        for (int i = 0; i < BoardGraph::VertexCount; ++i) vertices_[i] = {i, -1, BuildingType::None};
        for (int i = 0; i < BoardGraph::EdgeCapacity; ++i) {
            const BoardEdge* source = board_.graph().edge(i);
            if (!source) throw std::logic_error("Board topology contains a missing edge");
            edges_[i] = {i, source->a, source->b, source->weight, -1};
        }
    }

    bool addPlayer(int id, const std::string& name) {
        if (phase_ != GamePhase::Lobby || id < 0 || id >= playerCount_ || name.empty()) return false;
        for (int i = 0; i < playerCount_; ++i) {
            if (players_[i].id == id) return false;
            if (!players_[i].name.empty() && players_[i].name == name) return false;
        }
        players_[id].id = id;
        players_[id].name = name;
        ++stateVersion_;
        recordEvent(id, "player_joined", name + " joined the match");
        return true;
    }

    bool allPlayersJoined() const noexcept {
        for (int i = 0; i < playerCount_; ++i) if (players_[i].id != i) return false;
        return true;
    }

    bool startSetup() {
        if (phase_ != GamePhase::Lobby || !allPlayersJoined()) return false;
        phase_ = GamePhase::Setup;
        ++stateVersion_;
        recordEvent(-1, "setup_started", "Initial placement phase started");
        return true;
    }

    bool startPlaying() {
        if (phase_ != GamePhase::Setup) return false;
        phase_ = GamePhase::Playing;
        currentPlayerIndex_ = 0;
        ++stateVersion_;
        recordEvent(-1, "game_started", "Main game phase started");
        return true;
    }

    bool finish(int winnerPlayerId) {
        if (phase_ != GamePhase::Playing || !validPlayerId(winnerPlayerId)) return false;
        phase_ = GamePhase::Finished;
        ++stateVersion_;
        recordEvent(winnerPlayerId, "game_finished", players_[winnerPlayerId].name + " won the match");
        return true;
    }

    bool setCurrentPlayer(int playerId) {
        if (phase_ != GamePhase::Playing || !validPlayerId(playerId)) return false;
        currentPlayerIndex_ = playerId;
        ++turnCount_;
        ++stateVersion_;
        recordEvent(playerId, "turn_changed", players_[playerId].name + "'s turn");
        return true;
    }

    // Atomic resource adjustment: no field is changed unless every resulting balance is valid.
    bool adjustResources(int playerId, const ResourceSet& delta) {
        if (!validPlayerId(playerId)) return false;
        const ResourceSet next = players_[playerId].resources + delta;
        if (!next.nonNegative()) return false;
        players_[playerId].resources = next;
        ++stateVersion_;
        recordEvent(playerId, "resources_changed", "Player resources updated");
        return true;
    }

    bool transferResources(int fromPlayerId, int toPlayerId, const ResourceSet& amount) {
        if (!validPlayerId(fromPlayerId) || !validPlayerId(toPlayerId) ||
            fromPlayerId == toPlayerId || !amount.nonNegative() || amount.total() == 0 ||
            !players_[fromPlayerId].resources.contains(amount)) return false;
        const ResourceSet fromNext = players_[fromPlayerId].resources - amount;
        const ResourceSet toNext = players_[toPlayerId].resources + amount;
        players_[fromPlayerId].resources = fromNext;
        players_[toPlayerId].resources = toNext;
        ++stateVersion_;
        recordEvent(fromPlayerId, "resources_transferred", "Resources transferred between players");
        return true;
    }

    bool placeBuilding(int playerId, int vertexId, BuildingType type) {
        if (!validPlayerId(playerId) || vertexId < 0 || vertexId >= BoardGraph::VertexCount ||
            (type != BuildingType::Settlement && type != BuildingType::City) ||
            vertices_[vertexId].building != BuildingType::None) return false;
        vertices_[vertexId].ownerPlayerId = playerId;
        vertices_[vertexId].building = type;
        if (!board_.graph().setVertexOwner(vertexId, playerId)) {
            vertices_[vertexId] = {vertexId, -1, BuildingType::None};
            return false;
        }
        if (type == BuildingType::Settlement) ++players_[playerId].settlementsBuilt;
        else ++players_[playerId].citiesBuilt;
        ++stateVersion_;
        recordEvent(playerId, type == BuildingType::Settlement ? "settlement_placed" : "city_placed",
                    "A building was placed");
        return true;
    }

    bool placeRoad(int playerId, int edgeId) {
        if (!validPlayerId(playerId) || edgeId < 0 || edgeId >= BoardGraph::EdgeCapacity ||
            edges_[edgeId].ownerPlayerId != -1) return false;
        if (!board_.graph().setOwner(edgeId, playerId)) return false;
        edges_[edgeId].ownerPlayerId = playerId;
        ++players_[playerId].roadsBuilt;
        ++stateVersion_;
        recordEvent(playerId, "road_placed", "A road was placed");
        return true;
    }

    // Rule-checked construction. Initial settlements are free but must obey the
    // distance rule; roads must connect to the player's own network.
    bool buildSettlement(int playerId, int vertexId) {
        if (!isPlayersTurnOrSetup(playerId) || vertexId < 0 ||
            vertexId >= BoardGraph::VertexCount || vertices_[vertexId].building != BuildingType::None ||
            players_[playerId].settlementsBuilt >= 5) return false;
        const auto& adjacent = board_.graph().neighbors(vertexId);
        for (std::size_t i = 0; i < adjacent.size(); ++i) {
            if (vertices_[adjacent[i].neighbor].building != BuildingType::None) return false;
        }
        if (phase_ == GamePhase::Playing && !touchesOwnedRoad(vertexId, playerId)) return false;

        const ResourceSet cost = phase_ == GamePhase::Setup
            ? ResourceSet{} : ResourceSet{1, 1, 1, 1, 0};
        if (!payCost(playerId, cost)) return false;
        if (!placeBuilding(playerId, vertexId, BuildingType::Settlement)) {
            refundCost(playerId, cost);
            return false;
        }
        players_[playerId].victoryPoints += 1;
        return true;
    }

    bool upgradeSettlement(int playerId, int vertexId) {
        if (phase_ != GamePhase::Playing || currentPlayerIndex_ != playerId ||
            !validPlayerId(playerId) || vertexId < 0 || vertexId >= BoardGraph::VertexCount ||
            vertices_[vertexId].ownerPlayerId != playerId ||
            vertices_[vertexId].building != BuildingType::Settlement ||
            players_[playerId].citiesBuilt >= 4) return false;
        const ResourceSet cost{0, 0, 2, 0, 3};
        if (!payCost(playerId, cost)) return false;
        vertices_[vertexId].building = BuildingType::City;
        ++players_[playerId].citiesBuilt;
        --players_[playerId].settlementsBuilt;
        ++players_[playerId].victoryPoints;
        ++stateVersion_;
        recordEvent(playerId, "city_upgraded", "A settlement was upgraded to a city");
        return true;
    }

    bool buildRoad(int playerId, int edgeId) {
        if (!isPlayersTurnOrSetup(playerId) || edgeId < 0 ||
            edgeId >= BoardGraph::EdgeCapacity || edges_[edgeId].ownerPlayerId != -1 ||
            players_[playerId].roadsBuilt >= 15) return false;
        const Edge& candidate = edges_[edgeId];
        const bool connected = roadCanConnectAt(candidate.endpointA, playerId) ||
                               roadCanConnectAt(candidate.endpointB, playerId);
        if (!connected) return false;
        const int amount = candidate.roadLength;
        const ResourceSet cost = phase_ == GamePhase::Setup
            ? ResourceSet{} : ResourceSet{amount, amount, 0, 0, 0};
        if (!payCost(playerId, cost)) return false;
        if (!placeRoad(playerId, edgeId)) {
            refundCost(playerId, cost);
            return false;
        }
        return true;
    }

    // Server-side dice roll. Two independent dice are sampled uniformly from 1..6.
    // A deterministic overload is provided for rule tests and replay validation.
    DiceRollResult rollDice() {
        std::uniform_int_distribution<int> die(1, 6);
        return resolveDiceRoll(die(diceRng_), die(diceRng_));
    }

    DiceRollResult resolveDiceRoll(int firstDie, int secondDie) {
        if (phase_ != GamePhase::Playing || firstDie < 1 || firstDie > 6 ||
            secondDie < 1 || secondDie > 6) return {};
        DiceRollResult result{firstDie, secondDie, firstDie + secondDie, false};
        ++stateVersion_;
        if (result.total == 7) {
            recordEvent(currentPlayerIndex_, "seven_rolled",
                        "A 7 was rolled; resource production was skipped");
            return result;
        }

        // Calculate every player's demand first. If the bank cannot satisfy the
        // complete demand for one resource type, nobody receives that type.
        std::array<ResourceSet, MaximumPlayers> demand{};
        ResourceSet totalDemand{};
        for (int tileId = 0; tileId < BoardTopology::TileCount; ++tileId) {
            const Tile& tile = board_.tile(tileId);
            if (tile.tokenNumber != result.total || tile.hasRobber ||
                tile.resource == ResourceType::Desert) continue;
            for (int vertexId : tile.vertices) {
                const Vertex& building = vertices_[vertexId];
                if (building.ownerPlayerId < 0 || building.building == BuildingType::None) continue;
                const int amount = building.building == BuildingType::City ? 2 : 1;
                ResourceSet* playerDemand = &demand[building.ownerPlayerId];
                switch (tile.resource) {
                    case ResourceType::Wood: playerDemand->wood += amount; totalDemand.wood += amount; break;
                    case ResourceType::Brick: playerDemand->brick += amount; totalDemand.brick += amount; break;
                    case ResourceType::Wheat: playerDemand->wheat += amount; totalDemand.wheat += amount; break;
                    case ResourceType::Wool: playerDemand->wool += amount; totalDemand.wool += amount; break;
                    case ResourceType::Ore: playerDemand->ore += amount; totalDemand.ore += amount; break;
                    case ResourceType::Desert: break;
                }
            }
        }

        ResourceSet distributed{};
        if (bank_.available.wood >= totalDemand.wood) distributed.wood = totalDemand.wood;
        if (bank_.available.brick >= totalDemand.brick) distributed.brick = totalDemand.brick;
        if (bank_.available.wheat >= totalDemand.wheat) distributed.wheat = totalDemand.wheat;
        if (bank_.available.wool >= totalDemand.wool) distributed.wool = totalDemand.wool;
        if (bank_.available.ore >= totalDemand.ore) distributed.ore = totalDemand.ore;

        for (int playerId = 0; playerId < playerCount_; ++playerId) {
            ResourceSet received = demand[playerId];
            if (distributed.wood == 0) received.wood = 0;
            if (distributed.brick == 0) received.brick = 0;
            if (distributed.wheat == 0) received.wheat = 0;
            if (distributed.wool == 0) received.wool = 0;
            if (distributed.ore == 0) received.ore = 0;
            players_[playerId].resources += received;
        }
        bank_.available -= distributed;
        result.productionResolved = true;
        recordEvent(currentPlayerIndex_, "resources_produced",
                    "Dice production was resolved and resources were distributed");
        return result;
    }

    bool addTrade(int proposerPlayerId, int targetPlayerId,
                  const ResourceSet& offered, const ResourceSet& requested) {
        if (!validPlayerId(proposerPlayerId) ||
            (targetPlayerId != -1 && (!validPlayerId(targetPlayerId) || targetPlayerId == proposerPlayerId)) ||
            !offered.nonNegative() || !requested.nonNegative() ||
            offered.total() == 0 || requested.total() == 0) return false;
        trades_.pushBack({nextTradeId_++, proposerPlayerId, targetPlayerId,
                          offered, requested, false, false});
        ++stateVersion_;
        recordEvent(proposerPlayerId, "trade_offered", "A trade offer was created");
        return true;
    }

    bool cancelTrade(std::uint64_t tradeId, int playerId) {
        Trade* trade = findTrade(tradeId);
        if (!trade || trade->proposerPlayerId != playerId || trade->accepted || trade->cancelled) return false;
        trade->cancelled = true;
        ++stateVersion_;
        recordEvent(playerId, "trade_cancelled", "A trade offer was cancelled");
        return true;
    }

    bool acceptTrade(std::uint64_t tradeId, int acceptingPlayerId) {
        Trade* trade = findTrade(tradeId);
        if (!trade || trade->accepted || trade->cancelled ||
            trade->proposerPlayerId == acceptingPlayerId ||
            (trade->targetPlayerId != -1 && trade->targetPlayerId != acceptingPlayerId) ||
            !validPlayerId(acceptingPlayerId)) return false;
        const int proposer = trade->proposerPlayerId;
        if (!players_[proposer].resources.contains(trade->offered) ||
            !players_[acceptingPlayerId].resources.contains(trade->requested)) return false;
        const ResourceSet proposerNext = players_[proposer].resources - trade->offered + trade->requested;
        const ResourceSet accepterNext = players_[acceptingPlayerId].resources - trade->requested + trade->offered;
        players_[proposer].resources = proposerNext;
        players_[acceptingPlayerId].resources = accepterNext;
        trade->accepted = true;
        ++stateVersion_;
        recordEvent(acceptingPlayerId, "trade_accepted", "A trade offer was accepted");
        return true;
    }

    bool addDevelopmentCard(int playerId, DevelopmentCardType card) {
        if (!validPlayerId(playerId)) return false;
        players_[playerId].developmentCards.pushBack(card);
        ++stateVersion_;
        recordEvent(playerId, "development_card_received", "A development card was received");
        return true;
    }

    bool validPlayerId(int id) const noexcept { return id >= 0 && id < playerCount_ && players_[id].id == id; }
    int playerCount() const noexcept { return playerCount_; }
    int currentPlayerId() const noexcept { return currentPlayerIndex_; }
    int turnCount() const noexcept { return turnCount_; }
    GamePhase phase() const noexcept { return phase_; }
    std::uint64_t stateVersion() const noexcept { return stateVersion_; }
    const Player& player(int id) const {
        if (!validPlayerId(id)) throw std::out_of_range("GameState player");
        return players_[id];
    }
    const Vertex& vertex(int id) const {
        if (id < 0 || id >= BoardGraph::VertexCount) throw std::out_of_range("GameState vertex");
        return vertices_[id];
    }
    const Edge& edge(int id) const {
        if (id < 0 || id >= BoardGraph::EdgeCapacity) throw std::out_of_range("GameState edge");
        return edges_[id];
    }
    const BoardTopology& board() const noexcept { return board_; }
    BoardTopology& board() noexcept { return board_; }
    const ResourceBank& resourceBank() const noexcept { return bank_; }
    const ds::DynamicArray<GameEvent>& events() const noexcept { return events_; }
    const ds::DynamicArray<Trade>& trades() const noexcept { return trades_; }

private:
    bool isPlayersTurnOrSetup(int playerId) const noexcept {
        return validPlayerId(playerId) &&
               (phase_ == GamePhase::Setup ||
                (phase_ == GamePhase::Playing && currentPlayerIndex_ == playerId));
    }

    bool touchesOwnedRoad(int vertexId, int playerId) const {
        const auto& adjacent = board_.graph().neighbors(vertexId);
        for (std::size_t i = 0; i < adjacent.size(); ++i) {
            const BoardEdge* road = board_.graph().edge(adjacent[i].edgeId);
            if (road && road->owner == playerId) return true;
        }
        return false;
    }

    bool roadCanConnectAt(int vertexId, int playerId) const {
        const Vertex& node = vertices_[vertexId];
        if (node.building != BuildingType::None) return node.ownerPlayerId == playerId;
        const auto& adjacent = board_.graph().neighbors(vertexId);
        for (std::size_t i = 0; i < adjacent.size(); ++i) {
            const BoardEdge* road = board_.graph().edge(adjacent[i].edgeId);
            if (road && road->owner == playerId) return true;
        }
        return false;
    }

    bool payCost(int playerId, const ResourceSet& cost) {
        if (!validPlayerId(playerId) || !players_[playerId].resources.contains(cost)) return false;
        players_[playerId].resources -= cost;
        bank_.available += cost;
        return true;
    }

    void refundCost(int playerId, const ResourceSet& cost) {
        players_[playerId].resources += cost;
        bank_.available -= cost;
    }

    Trade* findTrade(std::uint64_t id) noexcept {
        for (std::size_t i = 0; i < trades_.size(); ++i) if (trades_[i].id == id) return &trades_[i];
        return nullptr;
    }

    void recordEvent(int actor, const std::string& type, const std::string& publicDescription) {
        events_.pushBack({nextEventSequence_++, stateVersion_, actor, type, publicDescription, {}});
    }
};

} // namespace catan
