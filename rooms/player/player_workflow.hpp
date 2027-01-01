#pragma once
#include <cstdint>
#include <string>

// One explicit click. No commands, persisted cursor or restart token.
namespace mewkit::workflow {
using Tick=std::uint64_t;
enum class Stage { Read, Clean, Remains, Guests, Breed, Plan, Furniture, Rooms, Surplus, Select, Box };
enum class Timeout { None, Idle, Solver };

struct Run {
    Stage stage=Stage::Read;
    Tick deadline=0,solveUntil=0,missingSince=0;
    bool outing=false,complete=false;
    std::size_t done=0,total=0,admitted=0,shifted=0,boxed=0;
    int waste=0;
    std::string notice,quality,goal,blockers,deliveryNote;
    bool repaired=false;

    void progress(Tick now){deadline=now+120000;}
    void begin(bool team,Tick now){
        *this={};outing=team;
        stage=team?Stage::Select:Stage::Clean;
        progress(now);
    }
    void planning(Tick now){
        stage=Stage::Plan;
        if(!solveUntil)solveUntil=now+30000;
    }
    void planned(){solveUntil=0;stage=Stage::Furniture;}
    void skip(const std::string& why){solveUntil=0;notice=why;}
    Timeout timeout(Tick now,bool choosing,bool deliveryPending)const{
        if(solveUntil&&now>=solveUntil)return Timeout::Solver;
        // A submitted NPC action has its own native receipt/dialogue deadline.
        if(choosing||deliveryPending)return Timeout::None;
        return deadline&&now>=deadline?Timeout::Idle:Timeout::None;
    }
    bool missing(Tick now){
        if(!missingSince)missingSince=now;
        return now-missingSince>=10000;
    }
    void batch(Stage kind,std::size_t count){
        stage=kind;done=0;total=count;
    }
    // The native roster only appends to history after reading the destination.
    void moved(std::size_t confirmed,Tick now){
        if(confirmed<=done||confirmed>total)return;
        auto count=confirmed-done;
        if(stage==Stage::Guests)admitted+=count;
        else if(stage==Stage::Rooms)shifted+=count;
        else if(stage==Stage::Box)boxed+=count;
        else return;
        done=confirmed;progress(now);
    }
};

struct Recent {
    std::string slot,text;
    Tick owner=0;
    unsigned menu=0;
    int day=-1;
    bool visible(const std::string& key,Tick db,unsigned generation)const{
        return !text.empty()&&!slot.empty()&&slot==key&&owner&&owner==db&&menu==generation;
    }
};
} // namespace mewkit::workflow
