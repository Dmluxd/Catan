#pragma once
#include "catan/data_structures.hpp"
#include <cstddef>
#include <stdexcept>

namespace catan {
struct BoardEdge {
    int id{-1}; int a{-1}; int b{-1}; int weight{1}; int owner{-1};
    bool occupied() const noexcept { return owner >= 0; }
};
struct AdjacentEdge { int edgeId{-1}; int neighbor{-1}; };

// Catan topology stores every physical edge once and references it from both endpoints.
class BoardGraph {
public:
    static constexpr int VertexCount = 54;
    static constexpr int EdgeCapacity = 72;
private:
    BoardEdge edges_[EdgeCapacity]{};
    ds::DynamicArray<AdjacentEdge> adjacency_[VertexCount];
    int edgeCount_{0};
public:
    bool addEdge(int id,int a,int b,int weight) {
        if(id<0||id>=EdgeCapacity||a<0||a>=VertexCount||b<0||b>=VertexCount||a==b||weight<1||weight>3) return false;
        if(edges_[id].id!=-1) return false;
        for(int i=0;i<edgeCount_;++i) if(edges_[i].a==a&&edges_[i].b==b||edges_[i].a==b&&edges_[i].b==a) return false;
        edges_[id]={id,a,b,weight,-1};
        adjacency_[a].pushBack({id,b}); adjacency_[b].pushBack({id,a}); ++edgeCount_;
        return true;
    }
    const BoardEdge* edge(int id) const noexcept { return id>=0&&id<EdgeCapacity&&edges_[id].id!=-1?&edges_[id]:nullptr; }
    BoardEdge* edge(int id) noexcept { return id>=0&&id<EdgeCapacity&&edges_[id].id!=-1?&edges_[id]:nullptr; }
    const ds::DynamicArray<AdjacentEdge>& neighbors(int vertex) const {
        if(vertex<0||vertex>=VertexCount) throw std::out_of_range("BoardGraph vertex");
        return adjacency_[vertex];
    }
    int edgeCount() const noexcept{return edgeCount_;}
    bool setOwner(int edgeId,int playerId){auto*e=edge(edgeId);if(!e||playerId<0)return false;e->owner=playerId;return true;}
};
}
