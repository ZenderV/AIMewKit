#pragma once
#include "assistant.hpp"
#include <chrono>

namespace mewkit::decor {
struct Model {const char* title;Effects value;bool rare,food;const char* shape;};
inline const std::map<std::string,Model>& catalog(){
    static const std::map<std::string,Model> items={
#include "fittings.inl"
#ifdef MK_PF_LIVE
#include "pf_fixed.generated.inl"
#endif
    };
    return items;
}
struct Piece {
    std::string room,key;
    bool rare=false;
    int x=0,y=0;
#ifdef MK_PLAYER
    Id record=0,actor=0;
#endif
    Effects stats()const{
        auto& e=catalog().at(key).value;
        auto out=e;if(rare)out.add(e);
        return out;
    }
};
#include "placement.inl"
struct Stock {bool valid=false;std::vector<Piece> pieces;};
struct Scan {bool valid=false;std::vector<Piece> pieces;int waste=0;Layout layout;Stock stock;bool layoutMismatch=false;};
// The drawer owns furniture records, not FurniturePiece components.
// 0xAFB63 resolves type 0x3EA. 0x1A6DD8 inserts pointers at +0x50 and
// 0x1A6E0C increments +0x4C. An item being dragged isn't a confirmed slot.
template<class Reader>
Stock inventory(Id scene,Id table,Reader& mem,std::set<Id> seen){
    Id list=0,data=0,ui=0,current=0,pool=0;
    unsigned n=0,cap=0,count=0;
    if(!mem.get(table+0x3ea0,list)||!list||!mem.get(list+12,n)||n!=1||
       !mem.get(list+16,data)||!data||!mem.get(data,ui)||!ui||!mem.drawer(ui)||
       !mem.get(ui+0x20,current)||current!=scene||!mem.get(ui+0x48,cap)||
       !mem.get(ui+0x4c,count)||count>cap||count>2048||!mem.get(ui+0x50,pool)||(!pool&&count))return {};
    Stock result;
    std::vector<Id> order;
    for(unsigned i=0;i<count;++i){
        Id record=0;unsigned char flags=0;std::string key,room;
        if(!mem.get(pool+i*8,record)||!record||!seen.insert(record).second||
           !mem.name(record+8,key)||!catalog().count(key)||!mem.name(record+0x30,room)||!room.empty()||
           !mem.get(record+0x28,flags)||((flags&2)&&!catalog().at(key).rare))return {};
        result.pieces.push_back({"",key,bool(flags&2)});
#ifdef MK_PLAYER
        result.pieces.back().record=record;
#endif
        order.push_back(record);
    }
    if(!mem.get(ui+0x4c,n)||n!=count||!mem.get(ui+0x50,current)||current!=pool||
       !mem.get(data,current)||current!=ui||!mem.get(table+0x3ea0,current)||current!=list)return {};
    for(unsigned i=0;i<count;++i)if(!mem.get(pool+i*8,current)||current!=order[i])return {};
    result.valid=true;return result;
}
inline bool agrees(const Effects& a,const Effects& b){
    auto eq=[](double a,double b){return std::abs(a-b)<.001;};
    return eq(a.comfort,b.comfort)&&eq(a.stim,b.stim)&&eq(a.health,b.health)&&
        eq(a.evolution,b.evolution)&&eq(a.appeal,b.appeal)&&eq(a.suppress,b.suppress)&&eq(a.risk,b.risk);
}
// FurnitureGrid::recompute (2EAD94..2EAED3). Read only, and discard the
// entire suggestion if the live furniture and cats cannot explain every room.
template<class Reader>
Scan read(const RoomSnapshot& s,const World& w,Reader& mem,bool collecting=false){
    if(!s.valid||!s.in_house||s.suspended||!s.scene||!w.effects||w.rooms.empty())return {};
    Id table=0,list=0,items=0;unsigned count=0;
    if(!mem.get(s.scene+0x20,table)||!table||!mem.get(table+0x3f00,list)||!list||
       !mem.get(list+12,count)||count>2048||!mem.get(list+16,items)||(!items&&count))return {};
    std::map<Id,std::string> rooms;
    std::map<std::string,Capacity> total;
    for(auto& l:s.locations)if(home(l.key)){
        if(!l.component||!w.rooms.count(l.key)||!rooms.emplace(l.component,l.key).second||
           !total.emplace(l.key,Capacity{}).second)return {};
    }
    if(rooms.size()!=w.rooms.size())return {};
    Scan out;
    std::set<Id> seen;
    for(unsigned i=0;i<count;++i){
        Id p=0,scene=0,grid=0,record=0;unsigned char flags=0;std::string key;
        if(!mem.get(items+i*8,p)||!p||!mem.piece(p)||!mem.get(p+0x20,scene)||scene!=s.scene||
           !mem.get(p+0x48,grid))return {};
        if(!rooms.count(grid))continue; // drawer and other grids
        if(!mem.get(p+0x2d8,record)||!record||!seen.insert(record).second||
           !mem.get(record+0x28,flags)||!mem.name(record+8,key)||!catalog().count(key))return {};
        Piece part{rooms.at(grid),key,bool(flags&2)};
        if(part.rare&&!catalog().at(key).rare)return {};
        Id position=0;
        if(!mem.get(record+0x50,position))return {};
#ifdef MK_PLAYER
        part.actor=p;part.record=record;
#endif
        part.x=int(position&0xffffffffu);part.y=int(position>>32);
        if(part.x< -24||part.x>40||part.y< -24||part.y>24)return {};
        total.at(part.room).sum.add(part.stats());
        out.waste+=key=="poop";out.pieces.push_back(part);
    }
    for(auto& c:s.cats)if(home(c.location_key)&&c.active&&!c.record_only){
        if(!w.aura.count(c.id)||!total.count(c.location_key))return {};
        total.at(c.location_key).adjust(w.aura.at(c.id),1);
    }
    for(auto& [key,room]:total){
        auto& expected=w.rooms.at(key);
        if(room.count!=expected.count||!agrees(room.sum,expected.sum))return {};
    }
    Id next=0;unsigned n=0;
    if(!mem.get(s.scene+0x20,next)||next!=table||!mem.get(table+0x3f00,next)||next!=list||
       !mem.get(list+12,n)||n!=count||!mem.get(list+16,next)||next!=items)return {};
    if(!out.waste&&!out.layout.load(w,out.pieces)){
        out.layoutMismatch=true;
        // A confirmed pickup needs verified records, not a free destination.
        if(!collecting)return out;
    }
    out.stock=inventory(s.scene,table,mem,seen);
    out.valid=true;return out;
}
struct Hint {
    Piece item;
    std::string to;
    Capacity source,dest;
    int x=0,y=0;
    size_t index=0;
    bool found()const{return !item.key.empty();}
};
#include "decor_search.inl"
}
