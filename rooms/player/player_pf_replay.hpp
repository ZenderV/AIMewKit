#pragma once
#include "player_pf_packet.hpp"
#include "pf_input.hpp"
#include "pf_grid.hpp"

namespace mewkit::pf {
struct Step {Id id;std::string room;int x=0,y=0;};
inline void apply(Item& item,const Step& step){
    item.room=step.room;item.x=step.x;item.y=step.y;
}
struct Replay {
    std::string mode;
    bool whole=false;
    double before=0,upper=0,usage=0,after=0;
    std::vector<Step> steps;
    Rows finalRows;
};

inline Replay preflight(const std::string& request,const std::string& response,
                        const Job& job,const std::set<Id>& added){
    auto h=puref::parse(request.c_str());
    puref::Grid grid(h);
    std::istringstream in(response);
    in.imbue(std::locale::classic());
    Replay result;
    check(bool(in>>result.mode>>result.before>>result.upper>>result.usage)&&
          (result.mode=="new"||result.mode=="global"||result.mode=="skip"),"planner failed");
    double v;
    for(int i=0;i<h.size()*2;i++)check(bool(in>>v)&&std::isfinite(v),"invalid vector");
    check(bool(in>>result.after)&&std::isfinite(result.after)&&result.after+1e-8>=result.before&&
          result.after<=result.upper+1e-6&&result.usage>=0&&result.usage<=1,"invalid result");
    std::string line;
    std::getline(in,line);
    check(bool(std::getline(in,line))&&!line.empty(),"missing comparison");
    if(line!="-"){
        // The fifth comparison field reports which candidate won. Display only.
        std::istringstream meta(line);
        std::string status,attempts,local,global,chosen;
        if(meta>>status>>attempts>>local>>global>>chosen)result.whole=chosen=="1";
    }
    auto& rows=result.finalRows;
    rows=index(job);
    std::map<std::string,std::vector<Id>> rooms;
    std::map<std::string,std::set<Id>> stock;
    for(const auto& i:job.items){
        if(!i.room.empty())rooms[i.room].push_back(i.id);
        else if(!(i.flags&2)&&(result.mode!="new"||added.count(i.id)))stock[i.key].insert(i.id);
    }
    std::map<std::string,int> byRoom,byKey;
    for(int n=0;n<h.count();++n){
        const auto& room=h.rooms[n];
        check(byRoom.emplace(room.name,n).second&&room.pieces.size()==rooms[room.name].size(),"room mismatch");
        for(size_t j=0;j<room.pieces.size();++j){
            auto& item=rows.at(rooms[room.name][j]);
            auto& def=definition(item.key);
            auto p=room.pieces[j];
            check(h.catalog.at(p.id).name==item.key&&p.at==item.x+def.left+(item.y+def.bottom)*room.stride(),
                  "anchor mismatch");
        }
    }
    for(int i=0;i<int(h.catalog.size());++i)byKey.emplace(h.catalog[i].name,i);
    auto state=h;
    while(std::getline(in,line)){
        std::istringstream row(line);
        std::string dest,key;
        int x,y;
        check(result.mode!="skip"&&result.steps.size()<8192&&bool(row>>dest>>key>>x),"bad move");
        int r=byRoom.at(dest),id=byKey.at(key);
        auto& list=rooms[dest];auto& drawer=stock[key];
        Step step{};
        puref::Move move{r,id,-1};
        row>>std::ws;
        if(row.eof()){
            check(result.mode=="global"&&x>=0&&size_t(x)<list.size(),"bad removal");
            step.id=list[x];move.index=x;
            const auto& piece=rows.at(step.id);
            check(piece.key==key&&piece.room==dest&&!(piece.flags&2),"wrong removal");
            list.erase(list.begin()+x);
            drawer.insert(step.id);
        }else{
            auto& room=h.rooms[r];
            check(bool(row>>y)&&x>0&&x<=room.w&&y>0&&y<=room.h&&
                  (row>>std::ws).eof()&&!drawer.empty(),"bad placement");
            auto& def=definition(key);
            step={*drawer.begin(),dest,x-def.left,y-def.bottom};
            drawer.erase(drawer.begin());
            check(rows.at(step.id).room.empty(),"not in drawer");
            list.push_back(step.id);
            move.at=x+room.stride()*y;
        }
        puref::replay(grid,state,{move}); // same occupancy, support and shelf checks as the core
        apply(rows.at(step.id),step);
        result.steps.push_back(step);
    }
    check(result.steps.empty()||result.after>result.before,"no improvement");
    return result;
}

inline bool safeAfter(const Rows& before,const Rows& after,const RoomSnapshot& s,const World& w,
                      const px::LivePlan& locked){
    if(before.size()!=after.size())return false;
    auto next=w;
    std::vector<decor::Piece> placed;
    for(const auto& [id,item]:after){
        auto& old=before.at(id);
        if(old.key!=item.key||old.flags!=item.flags||old.record!=item.record)return false;
        decor::Piece p{item.room.empty()?"":"room:"+item.room,item.key,bool(item.flags&2),item.x,item.y};
        if(!p.room.empty())placed.push_back(p);
        if(item.room==old.room)continue;
        if(!old.room.empty())next.rooms.at("room:"+old.room).sum.add(p.stats(),-1);
        if(!p.room.empty())next.rooms.at(p.room).sum.add(p.stats());
    }
    for(auto& [key,room]:next.rooms){
        if(room.sum.health<std::min(0.,double(w.rooms.at(key).sum.health)))return false;
        if(room.sum.evolution>0&&room.tenRoom==0)room.tenRoom=-1;
    }
    decor::Layout layout;auto projected=locked.fixed;
    return layout.load(next,placed)&&locked.project(s,next,projected);
}
} // namespace mewkit::pf
