#pragma once
#include <cstdint>
#include <atomic>
#include <string>
#include <vector>
namespace mewkit::clean {
using Ptr=std::uintptr_t;
struct State {
    std::atomic<Ptr> owner{0};
    std::atomic<bool> automatic{false}, once{false}, failed{false};
    std::atomic<int> total{0};
    std::atomic<unsigned> completed{0};
    void reset(){
        automatic=false;once=false;total=0;owner=0;
    }
    void bind(Ptr db){
        if(owner.load()!=db){reset();owner=db;}
    }
    void stop(){failed=true;automatic=false;once=false;}
    void request(bool enable,bool manual,Ptr db){
        if(!db||owner!=db||failed)return;
        if(manual)once=true;
        else automatic=enable;
    }
};
inline State state;
// Native tick reports title / save selection transitions to the panel thread.
inline std::atomic<unsigned> menuGeneration{0};
struct FoodLimit {
    std::atomic<Ptr> db{0},scene{0};
    std::atomic<int> value{0};
    void clear(){db=0;scene=0;value=0;}
    int limit(Ptr owner,Ptr house)const{
        if(!owner||!house||db!=owner||scene!=house)return 0;
        int n=value;return db==owner&&scene==house?n:0;
    }
};
inline FoodLimit foodLimit;
inline bool matches(const std::string& id){return id=="poop";}
struct Item {
    Ptr piece,record,room;
    std::uint64_t generation;
    bool operator==(const Item& x) const {
        return piece==x.piece && record==x.record && room==x.room && generation==x.generation;
    }
};
enum class Result { Idle, Empty, Removed, Blocked, Error };
// Process one attached piece per UI tick. No pointer survives the native pop.
template<class World>
Result step(State& s, World& world){
    if(s.failed || !s.owner || (!s.automatic&&!s.once))return Result::Idle;
    if(!world.ready(s.owner))return Result::Blocked;
    std::vector<Ptr> pieces;
    if(!world.list(pieces))return Result::Blocked;
    for(Ptr p:pieces){
        Item before{},again{};
        if(!world.identify(p,before))continue;
        if(s.failed||(!s.once&&!s.automatic)||!world.ready(s.owner)||!world.identify(p,again)||!(again==before))return Result::Blocked;
        if(!world.pop(p)){s.stop();return Result::Error;}
        ++s.total;
        return Result::Removed;
    }
    ++s.completed;s.once=false;
    return Result::Empty;
}
}
