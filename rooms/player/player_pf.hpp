#pragma once
#include "player_pf_repair.hpp"
#include "player_pf_storage.hpp"
#include <future>

extern "C" const char* aimewkit_puref(const char*) noexcept;
namespace mewkit::pf {
// A cancelled click abandons its ticket. No captured pointers into the game,
// item records, UI or DLL-owned return buffer cross the worker boundary.
struct Worker {
    std::future<std::string> result;
    Id serial=0;
    bool busy(){
        return result.valid()&&result.wait_for(std::chrono::seconds(0))!=std::future_status::ready;
    }
    Id start(const std::string& input){
        if(busy())return 0;
        result=std::async(std::launch::async,[input]{
            const char* response=aimewkit_puref(input.c_str());
            return response?std::string(response):std::string();
        });
        return ++serial;
    }
    std::string take(Id ticket){
        check(ticket&&ticket==serial&&result.valid()&&!busy(),"stale solve");
        return result.get();
    }
};
inline Worker worker;
// Preview the drawer before making any changes. Keep cat auras and the
// pinned destination counts, even when the bare rooms would be too small.
inline std::vector<Step> collect(Job& job, World& world, Today& plan, std::set<Id>& added){
    std::vector<Step> lifts;
    std::map<Id,int> height;
    for(auto& i:job.items){
        if(i.key=="autofeeder"||i.key=="poop")continue;
        if(!(i.flags&2))added.insert(i.id);
        if(i.room.empty())continue;
        auto key="room:"+i.room;
        auto effects=decor::Piece{key,i.key,bool(i.flags&2)}.stats();
        world.rooms.at(key).sum.add(effects,-1);
        plan.projected.at(key).sum.add(effects,-1);
        height[i.id]=i.y+definition(i.key).bottom;
        lifts.push_back({i.id,{}});
        i.room.clear();i.x=i.y=0;i.grid=i.actor=0;
    }
    // Old coordinates may extend outside the original grid. Lift upper
    // pieces before their supports without requiring the old layout to fit.
    std::stable_sort(lifts.begin(),lifts.end(),[&](auto& a,auto& b){
        return height.at(a.id)>height.at(b.id);
    });
    return lifts;
}
struct Run {
    Id ticket=0;
    Ledger expected;
    std::set<Id> added;
    std::string input;
    Replay plan;
    size_t cursor=0;
    bool ready=false;
    Exploration lab;
    bool review=false;
    bool lifting()const{return ready&&cursor<plan.steps.size()&&plan.steps[cursor].room.empty();}
    bool repairing()const{return plan.mode=="repair";}
    bool started()const{return ticket!=0||ready;}
    bool complete()const{return ready&&cursor==plan.steps.size();}
    void accepted(){
        const auto& step=plan.steps.at(cursor);
        apply(expected.rows.at(step.id),step);
        ++cursor;
    }
    void prepare(Job& next,const RoomSnapshot& s)const{
        auto& step=plan.steps.at(cursor);
        auto it=std::find_if(next.items.begin(),next.items.end(),[&](auto& item){return item.id==step.id;});
        check(it!=next.items.end()&&it->room.empty()!=step.room.empty(),"changed item");
        next.index=size_t(it-next.items.begin());
        if(step.room.empty())return;
        auto loc=findRoom(s,"room:"+step.room);
        check(loc&&loc->component,"lost grid");
        next.grid=loc->component;next.room=step.room;
        next.x=step.x;next.y=step.y;
        next.cells={{step.x,step.y}}; // exactly the planned anchor, no alternatives
    }
};
} // namespace mewkit::pf
