#include "catan/data_structures.hpp"
#include "catan/board_graph.hpp"
#include "catan/board_topology.hpp"
#include "catan/game_model.hpp"
#include "catan/tcp_server.hpp"
#include <cassert>
#include <string>

int main() {
    using namespace catan::ds;
    DynamicArray<int> a; for(int i=9;i>=0;--i)a.pushBack(i);
    assert(a.size()==10&&a[0]==9); a[0]=42; assert(a.at(0)==42);

    Stack<int> st; assert(st.isEmpty()); st.push(4);st.push(7);assert(st.peek()==7);assert(st.pop()==7);assert(st.pop()==4);assert(st.isEmpty());

    CircularQueue<int> q; for(int i=0;i<20;++i)q.enqueue(i);for(int i=0;i<13;++i)assert(q.dequeue()==i);for(int i=20;i<35;++i)q.enqueue(i);for(int i=13;i<35;++i)assert(q.dequeue()==i);assert(q.empty());

    HashMap<int,std::string> map;for(int i=0;i<100;++i)map.put(i,"v"+std::to_string(i));assert(map.size()==100);assert(*map.get(42)=="v42");assert(map.contains(7));assert(map.remove(7));assert(!map.contains(7));

    MinHeap<int> heap;heap.insert(8);heap.insert(2);heap.insert(5);assert(heap.extractMin()==2);assert(heap.extractMin()==5);assert(heap.extractMin()==8);

    AVLTree<int> tree;for(int v:{30,20,40,10,25,35,50,5})assert(tree.insert(v));assert(tree.find(25));assert(tree.remove(20));assert(!tree.find(20));assert(tree.size()==7);

    int values[]={8,3,7,1,9,2};mergeSort(values,6);for(int i=1;i<6;++i)assert(values[i-1]<=values[i]);assert(lowerBound(values,6,7)==3);

    catan::BoardGraph graph;
    assert(graph.addEdge(0,0,1,2));
    assert(graph.addEdge(1,1,2,3));
    assert(graph.addEdge(2,0,3,1));
    assert(graph.addEdge(3,3,2,1));
    assert(!graph.addEdge(4,0,1,1));
    assert(graph.edgeCount()==4);
    assert(graph.neighbors(1).size()==2);

    const int source[]={0};
    auto byRoads=graph.minimumNewRoads(1,source,1,2);
    assert(byRoads.found&&byRoads.newRoadCount==2);
    assert(byRoads.edges.size()==2);
    auto byCost=graph.minimumRoadCost(1,source,1,2);
    assert(byCost.found&&byCost.totalCost==2);
    assert(byCost.woodCost==2&&byCost.brickCost==2);
    assert(byCost.edges.size()==2);
    assert(byCost.edges[0]==2&&byCost.edges[1]==3);

    assert(graph.setOwner(0,1));
    assert(!graph.setOwner(0,2));
    assert(graph.edge(0)->owner==1);
    assert(graph.setOwner(1,1));
    assert(graph.setOwner(2,1));
    assert(graph.setOwner(3,1));
    assert(graph.longestRoad(1)==4);
    assert(graph.setVertexOwner(1,2));
    // The cycle may still be traversed as a path starting and ending at vertex 1.
    assert(graph.longestRoad(1)==4);

    catan::BoardGraph blocked;
    assert(blocked.addEdge(0,0,1,1));
    assert(blocked.addEdge(1,1,2,1));
    assert(blocked.addEdge(2,2,3,1));
    for(int edgeId=0;edgeId<3;++edgeId) assert(blocked.setOwner(edgeId,1));
    assert(blocked.setVertexOwner(1,2));
    assert(blocked.longestRoad(1)==2);

    // Dijkstra must reject invalid players and choose the cheaper weighted route,
    // even when that route contains more edges than the alternative.
    bool invalidPlayerRejected = false;
    try {
        (void)blocked.minimumRoadCost(-1, source, 1, 3);
    } catch (const std::invalid_argument&) {
        invalidPlayerRejected = true;
    }
    assert(invalidPlayerRejected);

    catan::BoardGraph weighted;
    assert(weighted.addEdge(0, 0, 3, 3));
    assert(weighted.addEdge(1, 0, 1, 1));
    assert(weighted.addEdge(2, 1, 3, 1));
    const int weightedSource[] = {0};
    const auto weightedByRoads = weighted.minimumNewRoads(0, weightedSource, 1, 3);
    const auto weightedByCost = weighted.minimumRoadCost(0, weightedSource, 1, 3);
    assert(weightedByRoads.found && weightedByRoads.newRoadCount == 1);
    assert(weightedByCost.found && weightedByCost.totalCost == 2);
    assert(weightedByCost.newRoadCount == 2);
    assert(weightedByCost.edges.size() == 2);
    assert(weightedByCost.edges[0] == 1 && weightedByCost.edges[1] == 2);

    // Multi-source search starts from the closest reachable source and handles
    // invalid/duplicate source IDs without corrupting the reconstructed path.
    const int multipleSources[] = {-4, 0, 0, 1, 99};
    const auto multiSource = weighted.minimumRoadCost(0, multipleSources, 5, 3);
    assert(multiSource.found && multiSource.totalCost == 1);
    assert(multiSource.edges.size() == 1 && multiSource.edges[0] == 2);

    catan::BoardTopology topology(12345);
    assert(topology.tileCount()==19);
    assert(topology.vertexCount()==54);
    assert(topology.edgeCount()==72);
    assert(topology.seed()==12345);
    std::array<int,6> resourceCounts{};
    std::array<int,13> tokenCounts{};
    int robberCount=0;
    for(int tileId=0;tileId<19;++tileId) {
        const auto& tile=topology.tile(tileId);
        const int resource=static_cast<int>(tile.resource);
        assert(resource>=0&&resource<6);
        ++resourceCounts[resource];
        if(tile.hasRobber) {
            ++robberCount;
            assert(tile.resource==catan::ResourceType::Desert);
            assert(tile.tokenNumber==0);
            assert(topology.robberTileId()==tileId);
        } else {
            assert(tile.resource!=catan::ResourceType::Desert);
            assert(tile.tokenNumber>=2&&tile.tokenNumber<=12);
            assert(tile.tokenNumber!=7);
            ++tokenCounts[tile.tokenNumber];
        }
    }
    const std::array<int,6> expectedResources{4,3,4,4,3,1};
    assert(resourceCounts==expectedResources);
    assert(robberCount==1);
    assert(tokenCounts[2]==1&&tokenCounts[12]==1);
    for(int token:{3,4,5,6,8,9,10,11}) assert(tokenCounts[token]==2);
    assert(tokenCounts[7]==0);

    catan::BoardTopology sameSeed(12345);
    for(int tileId=0;tileId<19;++tileId) {
        assert(topology.tile(tileId).resource==sameSeed.tile(tileId).resource);
        assert(topology.tile(tileId).tokenNumber==sameSeed.tile(tileId).tokenNumber);
        assert(topology.tile(tileId).hasRobber==sameSeed.tile(tileId).hasRobber);
    }

    bool usedVertex[54]{};
    int edgeUse[72]{};
    for(int tileId=0;tileId<19;++tileId) {
        const auto& tile=topology.tile(tileId);
        for(int i=0;i<6;++i) {
            assert(tile.vertices[i]>=0&&tile.vertices[i]<54);
            assert(tile.edges[i]>=0&&tile.edges[i]<72);
            usedVertex[tile.vertices[i]]=true;
            ++edgeUse[tile.edges[i]];
            assert(tile.vertices[i]!=tile.vertices[(i+1)%6]);
        }
    }
    for(bool used:usedVertex) assert(used);
    for(int count:edgeUse) assert(count==1||count==2);
    for(int vertex=0;vertex<54;++vertex) {
        assert(topology.graph().neighbors(vertex).size()<=3);
    }
    // Core game model: lobby, players, atomic resources, board entities and trades.
    catan::GameState game(3, 777);
    assert(game.phase()==catan::GamePhase::Lobby);
    assert(game.playerCount()==3);
    assert(!game.addPlayer(0, ""));
    assert(game.addPlayer(0, "Alice"));
    assert(game.addPlayer(1, "Bob"));
    assert(game.addPlayer(2, "Carol"));
    assert(!game.addPlayer(2, "Carol"));
    assert(game.allPlayersJoined());
    assert(game.startSetup());
    assert(!game.addPlayer(3, "Dave"));
    assert(game.startPlaying());
    assert(game.currentPlayerId()==0);

    const auto versionBeforeGrant=game.stateVersion();
    assert(game.adjustResources(0, {3, 2, 1, 1, 0}));
    assert(game.stateVersion()==versionBeforeGrant+1);
    const auto resourcesBeforeInvalid=game.player(0).resources;
    assert(!game.adjustResources(0, {-4, 0, 0, 0, 0}));
    assert(game.player(0).resources==resourcesBeforeInvalid);
    assert(game.adjustResources(1, {0, 0, 2, 0, 1}));
    assert(game.transferResources(0, 1, {1, 1, 0, 0, 0}));
    assert(game.player(0).resources==(catan::ResourceSet{2,1,1,1,0}));
    assert(game.player(1).resources==(catan::ResourceSet{1,1,2,0,1}));
    assert(!game.transferResources(0, 1, {99,0,0,0,0}));

    assert(game.placeBuilding(0, 10, catan::BuildingType::Settlement));
    assert(game.vertex(10).ownerPlayerId==0);
    assert(game.vertex(10).building==catan::BuildingType::Settlement);
    assert(game.board().graph().vertexOwner(10)==0);
    assert(!game.placeBuilding(1, 10, catan::BuildingType::Settlement));
    assert(game.placeRoad(0, 0));
    assert(game.edge(0).ownerPlayerId==0);
    assert(game.board().graph().edge(0)->owner==0);
    assert(!game.placeRoad(1, 0));

    assert(game.addTrade(0, 1, {1,0,0,0,0}, {0,0,1,0,0}));
    assert(game.trades().size()==1);
    const auto tradeId=game.trades()[0].id;
    assert(!game.acceptTrade(tradeId, 2));
    assert(game.acceptTrade(tradeId, 1));
    assert(game.trades()[0].accepted);
    assert(!game.acceptTrade(tradeId, 1));

    assert(game.addTrade(1, -1, {0,0,1,0,0}, {0,0,0,1,0}));
    const auto cancelId=game.trades()[1].id;
    assert(game.cancelTrade(cancelId, 1));
    assert(game.trades()[1].cancelled);
    assert(!game.cancelTrade(cancelId, 1));

    assert(game.addDevelopmentCard(0, catan::DevelopmentCardType::Knight));
    assert(game.player(0).developmentCards.size()==1);
    assert(game.events().size()>=10);
    assert(game.finish(0));
    assert(game.phase()==catan::GamePhase::Finished);
    assert(!game.finish(1));

    // Rule-checked construction: setup placement, distance rule, road connectivity,
    // weighted road cost, turn ownership and city upgrade cost.
    catan::GameState rulesGame(3, 2027);
    assert(rulesGame.addPlayer(0, "R1"));
    assert(rulesGame.addPlayer(1, "R2"));
    assert(rulesGame.addPlayer(2, "R3"));
    assert(rulesGame.startSetup());
    assert(rulesGame.buildSettlement(0, 0));
    assert(!rulesGame.buildSettlement(1, rulesGame.board().graph().neighbors(0)[0].neighbor));
    const auto& startAdjacency = rulesGame.board().graph().neighbors(0);
    assert(startAdjacency.size() > 0);
    const int firstRoadId = startAdjacency[0].edgeId;
    assert(rulesGame.buildRoad(0, firstRoadId));
    assert(rulesGame.player(0).roadsBuilt == 1);
    assert(rulesGame.player(0).resources == catan::ResourceSet{});
    assert(rulesGame.resourceBank().available.wood == 19);
    assert(rulesGame.resourceBank().available.brick == 19);
    assert(rulesGame.startPlaying());
    assert(rulesGame.adjustResources(0, {0, 0, 2, 0, 3}));
    assert(rulesGame.upgradeSettlement(0, 0));
    assert(rulesGame.vertex(0).building == catan::BuildingType::City);
    assert(rulesGame.player(0).citiesBuilt == 1);
    assert(rulesGame.player(0).settlementsBuilt == 0);
    assert(rulesGame.player(0).victoryPoints == 2);
    assert(rulesGame.player(0).resources == catan::ResourceSet{});
    assert(!rulesGame.upgradeSettlement(1, 0));

    // Dice production: settlements receive one resource, cities receive two,
    // and all production is transferred from the bank.
    catan::GameState productionGame(3, 9090);
    assert(productionGame.addPlayer(0, "D1"));
    assert(productionGame.addPlayer(1, "D2"));
    assert(productionGame.addPlayer(2, "D3"));
    int productionTileId = -1;
    for (int tileId = 0; tileId < catan::BoardTopology::TileCount; ++tileId) {
        if (!productionGame.board().tile(tileId).hasRobber) {
            productionTileId = tileId;
            break;
        }
    }
    assert(productionTileId >= 0);
    const auto& productionTile = productionGame.board().tile(productionTileId);
    assert(productionGame.placeBuilding(0, productionTile.vertices[0], catan::BuildingType::Settlement));
    assert(productionGame.placeBuilding(1, productionTile.vertices[3], catan::BuildingType::City));
    assert(productionGame.startSetup());
    assert(productionGame.startPlaying());
    const int productionNumber = productionTile.tokenNumber;
    const auto production = productionGame.resolveDiceRoll(
        productionNumber == 7 ? 1 : (productionNumber == 2 ? 1 : productionNumber / 2),
        productionNumber == 7 ? 6 : (productionNumber == 2 ? 1 : productionNumber - productionNumber / 2));
    assert(production.total == productionNumber);
    assert(production.productionResolved);
    int expectedProduction = 0;
    for (int tileId = 0; tileId < catan::BoardTopology::TileCount; ++tileId) {
        const auto& tile = productionGame.board().tile(tileId);
        if (tile.tokenNumber != productionNumber || tile.hasRobber) continue;
        for (int vertexId : tile.vertices) {
            if (productionGame.vertex(vertexId).ownerPlayerId >= 0) {
                expectedProduction += productionGame.vertex(vertexId).building == catan::BuildingType::City ? 2 : 1;
            }
        }
    }
    int actualProduction = productionGame.player(0).resources.total() +
                          productionGame.player(1).resources.total();
    assert(actualProduction == expectedProduction);
    assert(productionGame.resourceBank().available.total() == 95 - actualProduction);

    const auto invalidRoll = productionGame.resolveDiceRoll(0, 4);
    assert(invalidRoll.total == 0);
    assert(!invalidRoll.productionResolved);
    const auto sevenRoll = productionGame.resolveDiceRoll(1, 6);
    assert(sevenRoll.total == 7);
    assert(!sevenRoll.productionResolved);


    // Boundary and collision coverage for the custom containers.
    struct ConstantHash {
        std::size_t operator()(int) const noexcept { return 0; }
    };
    HashMap<int, std::string, ConstantHash> collisionMap;
    for (int i = 0; i < 80; ++i) assert(collisionMap.put(i, std::to_string(i)));
    assert(collisionMap.size() == 80);
    for (int i = 0; i < 80; ++i) assert(collisionMap.get(i) && *collisionMap.get(i) == std::to_string(i));
    assert(!collisionMap.put(17, "updated"));
    assert(*collisionMap.get(17) == "updated");
    assert(collisionMap.remove(0));
    assert(collisionMap.remove(79));
    assert(!collisionMap.remove(79));
    assert(collisionMap.size() == 78);

    DynamicArray<int> copiedArray = a;
    assert(copiedArray.size() == a.size() && copiedArray[0] == 42);
    DynamicArray<int> movedArray = std::move(copiedArray);
    assert(movedArray.size() == a.size() && copiedArray.empty());
    movedArray.clear();
    assert(movedArray.empty());

    bool emptyQueueRejected = false;
    try { (void)q.dequeue(); } catch (const std::out_of_range&) { emptyQueueRejected = true; }
    assert(emptyQueueRejected);
    bool emptyHeapRejected = false;
    try { (void)heap.extractMin(); } catch (const std::out_of_range&) { emptyHeapRejected = true; }
    assert(emptyHeapRejected);

    // AVL insertion/removal sequences exercise all rebalancing directions and duplicates.
    AVLTree<int> balanced;
    for (int i = 0; i < 100; ++i) assert(balanced.insert(i));
    for (int i = 0; i < 100; ++i) assert(!balanced.insert(i));
    for (int i = 0; i < 100; i += 2) assert(balanced.remove(i));
    for (int i = 0; i < 100; i += 2) assert(!balanced.remove(i));
    assert(balanced.size() == 50);
    for (int i = 1; i < 100; i += 2) assert(balanced.find(i) != nullptr);
    int sortedCount = 0;
    int previousValue = -1;
    balanced.inOrder([&](int value) {
        assert(value > previousValue);
        previousValue = value;
        ++sortedCount;
    });
    assert(sortedCount == 50);

    int duplicateValues[] = {4, 1, 4, 2, 1, 3, 3, 0};
    mergeSort(duplicateValues, 8);
    for (int i = 1; i < 8; ++i) assert(duplicateValues[i - 1] <= duplicateValues[i]);
    assert(lowerBound(duplicateValues, 8, -1) == 0);
    assert(lowerBound(duplicateValues, 8, 4) == 6);
    assert(lowerBound(duplicateValues, 8, 9) == 8);
    assert(lowerBound(static_cast<const int*>(nullptr), 0, 5) == 0);
    mergeSort(duplicateValues, 0);
    mergeSort(duplicateValues, 1);

    // An opponent's building can be a destination, but cannot be crossed.
    catan::BoardGraph blockedSearch;
    assert(blockedSearch.addEdge(0, 0, 1, 1));
    assert(blockedSearch.addEdge(1, 1, 2, 1));
    assert(blockedSearch.setVertexOwner(1, 2));
    const int blockedSource[] = {0};
    const auto opponentEndpoint = blockedSearch.minimumNewRoads(1, blockedSource, 1, 1);
    assert(opponentEndpoint.found && opponentEndpoint.newRoadCount == 1);
    assert(!blockedSearch.minimumNewRoads(1, blockedSource, 1, 2).found);
    assert(!blockedSearch.minimumRoadCost(1, blockedSource, 1, 2).found);
    assert(!blockedSearch.minimumNewRoads(1, nullptr, 1, 2).found);
    assert(!blockedSearch.minimumRoadCost(1, nullptr, 1, 2).found);
    assert(!blockedSearch.addEdge(-1, 3, 4, 1));
    assert(!blockedSearch.addEdge(2, 3, 4, 0));
    assert(!blockedSearch.addEdge(2, 3, 3, 1));


    // TCP protocol primitives: UTF-8 payloads, escaped strings and malformed fields.
    {
        const std::string message = R"({"action":"join","name":"Ali \\"A\\"","note":"ignored"})";
        std::string action;
        std::string name;
        assert(catan::net::validJsonEnvelope(message));
        assert(catan::net::jsonStringField(message, "action", action));
        assert(action == "join");
        assert(catan::net::jsonStringField(message, "name", name));
        assert(name == "Ali \\"A\\"");
        assert(!catan::net::jsonStringField(R"({"action":7})", "action", action));
        assert(!catan::net::jsonStringField(R"({"action":"bad\\u1234"})", "action", action));
        assert(!catan::net::validJsonEnvelope(R"(["not","an","object"])"));
        assert(catan::net::jsonEscape("a\\nb") == "a\\\\nb");
    }

    return 0;
}
