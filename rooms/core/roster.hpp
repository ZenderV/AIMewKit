#pragma once
#include "cat_moves.hpp"
#include <algorithm>
#include <map>
#include <set>
#include <vector>
#include <string>

// One session, one outstanding move. Do not keep pointers into a previous frame.
namespace mewkit {
using namespace roomcats;
using Id=std::uint64_t;
struct Step {
    Id id;
    std::string source, target;
    Id actor, destination;
};
inline bool room(const std::string& key){
    static const std::set<std::string> allowed={
        "room:Floor1_Large","room:Floor1_Small","room:Floor2_Large","room:Floor2_Small",
        "room:Attic","room:SmallAttic","room:LargeAttic","room:Basement0","room:Basement1",
        "room:Basement2","room:Basement3","room:Basement4"};
    return allowed.count(key)!=0;
}
inline const CatLocation* findRoom(const RoomSnapshot& s,const std::string& key){
    if(!room(key))return nullptr;
    const CatLocation *found=nullptr;
    for(const auto& loc:s.locations)if(loc.key==key){
        if(found||loc.kind!=LocationKind::Room||!loc.component)return nullptr;
        found=&loc;
    }
    return found;
}
inline const CatLocation* findPlace(const RoomSnapshot&s,const std::string& key){
    if(key.rfind("box:",0)!=0)return findRoom(s,key);
    const CatLocation* found=nullptr;
    for(auto& l:s.locations)if(l.key==key){
        if(found||!l.component||l.kind!=LocationKind::Box)return nullptr;
        found=&l;
    }
    return found;
}
inline const Cat* actor(const RoomSnapshot&s,Id id){
    const Cat* found=nullptr;
    for(auto& c:s.cats)if(c.id==id){
        if(found||!c.active||c.record_only||!c.component||!findPlace(s,c.location_key))return nullptr;
        found=&c;
    }
    return found;
}
inline const Cat* findCat(const RoomSnapshot& s,Id id){
    const Cat* found=nullptr;
    for(const auto& c:s.cats)if(c.id==id){
        if(found||!c.active||c.record_only||!c.component||!findRoom(s,c.location_key))return nullptr;
        found=&c;
    }
    return found;
}
inline const Cat* visitor(const RoomSnapshot& s,Id id){
    const Cat* result=nullptr;
    for(auto& c:s.cats)if(c.id==id){
        if(result||c.location||!c.location_key.empty()||!c.active||!c.component||c.record_only||
           !c.details.valid||c.details.age!=2||!c.parents.valid||c.parents.ids[0]||c.parents.ids[1])return nullptr;
        result=&c;
    }
    return result;
}
struct Roster {
    std::set<Id> selected;
    std::map<Id,Step> plans;
    std::vector<Step> history;
    std::map<Id,std::string> confirmed;
    std::map<Id,std::string> autoSources;
    std::string message;
    Id scene=0,generation=0,database=0,waiting=0;
    int day=-1;
    bool running=false,ack=false;
    size_t total=0;
    bool same(const RoomSnapshot&s)const{
        return s.valid&&s.in_house&&!s.suspended&&s.scene&&s.cat_database&&
            s.scene==scene&&s.generation==generation&&s.cat_database==database&&s.game_day==day;
    }
    void stop(std::string why){
        running=false; waiting=0;ack=false;message=std::move(why);
    }
    void observe(const RoomSnapshot&s){
        if(same(s))return;
        bool changed=running||!plans.empty()||!selected.empty();
        *this=Roster{};
        scene=s.scene;generation=s.generation;day=s.game_day;database=s.cat_database;
        if(changed)message="家园或日期已变化，已停止并清空待办";
    }
    bool choose(const RoomSnapshot&s,Id id,bool on,bool fromBox=false){
        if(running||!same(s)||!(fromBox?actor(s,id):findCat(s,id)))return false;
        if(on)selected.insert(id);else selected.erase(id);
        return true;
    }
    std::string projected(const Cat& c)const{
        auto it=plans.find(c.id);
        return it==plans.end()?c.location_key:it->second.target;
    }
    bool stage(const RoomSnapshot&s,const std::string& target){
        const auto* dest=findRoom(s,target);
        if(!same(s)||running||!dest||selected.empty())return false;
        auto next=plans;
        for(auto id:selected){
            const auto* c=actor(s,id);
            if(!c)return false;
            if(c->location_key==target)next.erase(id);
            else next[id]={id,c->location_key,target,c->generation,dest->generation};
        }
        plans.swap(next); selected.clear();autoSources.clear();message="已加入预览，尚未移动";return true;
    }
    bool valid(const RoomSnapshot&s,const Step&t) const{
        const auto *c=t.source.empty()&&room(t.target)?visitor(s,t.id):actor(s,t.id);
        const auto *r=findPlace(s,t.target);
        return same(s)&&c&&r&&c->generation==t.actor&&r->generation==t.destination&&
            c->location_key==t.source&&t.source!=t.target;
    }
    bool start(const RoomSnapshot&s){
        if(!same(s)||running||plans.empty()||HasPendingCatMove())return false;
        if(!autoSources.empty()){
            std::map<Id,std::string> live;
            for(auto& c:s.cats)live[c.id]=c.location_key;
            if(live!=autoSources){message="房间成员有变化，请清空并重新生成配对方案";return false;}
        }
        for(auto& [id,t]:plans){
            bool allowed=false;
            if(valid(s,t))for(auto& option:CatMoveChoices(s,id))
                if(option.destination.key==t.target&&option.enabled)allowed=true;
            if(!allowed){message="猫咪或目标房间有变化，请清空后重新分配";return false;}
        }
        selected.clear();history.clear();confirmed.clear();autoSources.clear();
        running=true;total=plans.size();message="正在逐只移动";return true;
    }
    bool reverse(const RoomSnapshot&s){
        if(!same(s)||running||!plans.empty()||history.empty())return false;
        std::map<Id,Step> back;
        for(auto& t:history){
            auto* src=findPlace(s,t.source);
            if(!src)return false;
            Step undo{t.id,t.target,t.source,t.actor,src->generation};
            if(!valid(s,undo))return false;
            back.emplace(t.id,undo);
        }
        plans.swap(back);selected.clear();message="已生成移回方案，请核对后执行";return true;
    }
    void result(const MoveResult&r){
        if(!running||!waiting)return;
        if(!r.success||r.cat!=waiting){stop("移动未确认，已停止。"+r.message);return;}
        ack=true;
    }
    // Called only on a fresh all-house snapshot after consuming native results.
    void tick(const RoomSnapshot&s,bool cancel=false){
        if(!same(s)){observe(s);return;}
        if(!running)return;
        if(waiting){
            if(!ack)return;
            const auto* c=actor(s,waiting);
            auto t=plans.at(waiting);
            if(!c||c->generation!=t.actor||c->location_key!=t.target){
                stop("房间回读不符，已停止。请核对当前房间");return;
            }
            history.push_back(t);confirmed[t.id]=t.target;
            plans.erase(waiting);waiting=0;ack=false;
        }
        for(auto& [id,target]:confirmed){
            auto c=actor(s,id);
            if(!c||c->location_key!=target){stop("已移动的猫位置有变化，批次停止");return;}
        }
        if(plans.empty()){stop("已核对当前房间。尚未确认写入存档，当日退出可能丢失改动。");return;}
        if(cancel){stop("已停止剩余移动");return;}
        auto& t=plans.begin()->second;
        if(!valid(s,t)||!QueueCatMove(s,t.id,t.target)){
            stop("原房间或目标已变化，已停止剩余移动");return;
        }
        waiting=t.id;
    }
};
}
