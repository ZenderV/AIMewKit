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
struct Run {
    Id ticket=0;
    Ledger expected;
    std::set<Id> added;
    std::string input;
    Replay plan;
    size_t cursor=0;
    bool ready=false;
    Exploration lab;
    int placements=0;
    bool review=false,labPlan=false;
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
