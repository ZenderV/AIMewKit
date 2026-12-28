#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include <map>
#include <set>
#include <vector>
namespace mewkit::furniture {
using P=std::uintptr_t;
struct Item {
    P id=0,record=0,actor=0,grid=0;
    int x=0,y=0;
    unsigned char flags=0;
    std::string key,room;
};
struct Job {
    P owner=0,scene=0,generation=0,grid=0,drawer=0;
    unsigned menu=0;
    int day=-1,x=0,y=0;
    size_t index=0;
    std::string room;
    std::vector<Item> items;
    std::vector<std::pair<int,int>> cells;
};
enum class Outcome { Placed, Unchanged, Conflict };
inline Outcome reconcile(const Job& before,const Job& after){
    if(before.owner!=after.owner||before.scene!=after.scene||before.generation!=after.generation||
       before.menu!=after.menu||before.day!=after.day||before.drawer!=after.drawer||
       before.items.size()!=after.items.size()||before.index>=before.items.size())return Outcome::Conflict;
    std::map<P,const Item*> current;
    for(auto& i:after.items)if(!i.id||!current.emplace(i.id,&i).second)return Outcome::Conflict;
    bool placed=false;
    for(auto& old:before.items){
        auto it=current.find(old.id);
        if(it==current.end())return Outcome::Conflict;
        auto& i=*it->second;
        current.erase(it);
        if(old.record!=i.record||old.key!=i.key||old.flags!=i.flags)return Outcome::Conflict;
        if(&old==&before.items[before.index]&&i.grid==before.grid&&i.room==before.room&&
           (!i.grid||(i.x==before.x&&i.y==before.y)))placed=true;
        else if(i.grid!=old.grid||i.room!=old.room||(i.grid&&(i.x!=old.x||i.y!=old.y)))return Outcome::Conflict;
    }
    return placed?Outcome::Placed:Outcome::Unchanged;
}
inline bool canSkip(int code){
    return code==2||code==6||code==7||code==8||(code>=12&&code<=16);
}
enum class Action {Accept, Skip, Retry, SkipRest, Stop};
inline Action resolve(Outcome state,int code,bool retried){
    if(state==Outcome::Placed&&(code==0||code==10))return Action::Accept;
    if(state!=Outcome::Unchanged||!canSkip(code))return Action::Stop;
    if(code>=12&&code!=14)return retried?Action::SkipRest:Action::Retry;
    return Action::Skip;
}
enum Phase {Idle,Queued,Working,Applied,Rejected};
inline std::atomic<int> phase{Idle};
inline Job job;
inline int error=0;
inline void cancel(){
    int expected=Queued;
    phase.compare_exchange_strong(expected,Idle);
}
inline bool busy(){int p=phase.load();return p==Queued||p==Working;}
}
