#pragma once
#include "assistant.hpp"
#include "campaign.hpp"
#include "replace_file.hpp"
#include <fstream>
#include <sstream>
namespace mewkit::same_day {
namespace fs=std::filesystem;
inline bool valid(const std::string& slot){
    return slot.size()==32&&campaign::knownSlot(slot.substr(0,15))&&slot[15]=='-'&&
        slot.find_first_not_of("0123456789abcdef",16)==std::string::npos;
}
inline std::string read(const fs::path& path){
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if(!in||in.tellg()<=0||in.tellg()>std::streampos(1024*1024))return {};
    std::string raw(size_t(in.tellg()),0);
    in.seekg(0);if(!in.read(raw.data(),raw.size()))return {};
    return raw;
}
inline bool write(const fs::path& path,const std::string& text){
    if(text.empty()||text.size()>1024*1024)return false;
    auto temp=path;temp+=".tmp";
    std::ofstream out(temp,std::ios::binary|std::ios::trunc);
    out<<text;out.close();
    return out&&storage::replaceClosed(temp,path);
}
// A notification is acknowledged per cat seed, target ID and campaign.
// A recorded alert suppresses only the toast. It never excludes a carrier.
struct Alerts {
    std::string slot,saved;
    int day=-1;
    std::map<Match,std::pair<Id,bool>> seen;
    bool failed=false,carry=false;
    void bind(const fs::path& dir,const std::string& name,int when){
        if(slot==name&&day==when)return;
        *this={};slot=name;day=when;
        if(!valid(slot)||day<0)return;
        saved=read(dir/("alerts-"+slot+".txt"));
        std::istringstream in(saved);
        std::string tag,owner,key;int d;
        if(!(in>>tag>>owner>>d)||tag!="MKALERT1"||owner!=slot||d<0||d>day||day-d>1)return;
        Id id,seed;int pending;
        decltype(seen) values;
        while(in>>std::ws&&!in.eof()){
            if(!(in>>id>>seed>>pending>>key)||!id||!seed||seed==UINT64_MAX||pending<0||pending>1||
               key.size()>190||!values.emplace(Match{id,key},std::make_pair(seed,bool(pending))).second)return;
        }
        if(!in.bad()){seen=std::move(values);carry=d!=day&&!seen.empty();}
    }
    void restore(Watch& watch,const Profiles& profiles){
        for(auto& [m,entry]:seen){
            auto p=profiles.find(m.first);
            if(!watch.goals.count(m.second)||p==profiles.end()||p->second.seed!=entry.first||
                !p->second.has(m.second))continue;
            if(watch.known.insert(m).second&&entry.second)watch.unread.insert(m);
        }
    }
    void save(const fs::path& dir,const Watch& watch,const Profiles& profiles){
        if(!valid(slot)||day<0||watch.day!=day||watch.missing||failed)return;
        std::ostringstream out;out<<"MKALERT1 "<<slot<<' '<<day<<'\n';
        decltype(seen) current;
        for(auto& m:watch.known){
            auto it=profiles.find(m.first);
            if(it==profiles.end()||!it->second.seed||it->second.seed==UINT64_MAX||!it->second.complete)return;
            bool pending=watch.unread.count(m);
            current[m]={it->second.seed,pending};
            out<<m.first<<' '<<it->second.seed<<' '<<pending<<' '<<m.second<<'\n';
        }
        // Advance the observation date even when the same carriers remain.
        if(current==seen&&!carry)return;
        auto text=out.str();
        if(!write(dir/("alerts-"+slot+".txt"),text)){failed=true;return;}
        saved=text;seen=std::move(current);carry=false;
    }
};
// Compare an independently rebuilt batch byte for byte. The file is never
// interpreted as instructions. Exclude process-local handles and box pointers.
inline std::string evidence(const RoomSnapshot& s,const Profiles& profiles,const World& w,
        const Roster& proposed,bool team,const std::string& config){
    if(!valid(w.slot)||!s.valid||s.suspended||!s.in_house||s.game_day<0||!s.cat_database||
        !w.effects||!w.resources||!w.defenseKnown||proposed.plans.empty()||!proposed.same(s))return {};
    std::ostringstream out;out.precision(17);
    out<<"MKMOVE1 "<<w.slot<<' '<<s.game_day<<' '<<team<<' '<<w.food<<' '<<w.limit<<' '<<w.gold<<' '<<w.countdown<<' '<<w.boss<<'\n'<<config;
    auto field=[&](const Effects& v){
        out<<' '<<v.comfort<<' '<<v.stim<<' '<<v.health<<' '<<v.evolution<<' '<<v.appeal<<' '<<v.suppress<<' '<<v.risk;
    };
    for(auto& [key,room]:w.rooms){out<<key<<' '<<room.count;field(room.sum);out<<'\n';}
    std::map<Id,const Cat*> sorted;
    for(auto& cat:s.cats)if(!cat.id||!sorted.emplace(cat.id,&cat).second)return {};
    auto place=[&](const std::string& key)->std::string{
        if(!w.box.empty()&&key==w.box)return "box";
        return key;
    };
    for(auto& [id,c]:sorted){
        auto p=profiles.find(id);
        if(p==profiles.end()||!p->second.complete||!p->second.seed||p->second.seed==UINT64_MAX)return {};
        auto& g=p->second;
        out<<id<<' '<<g.seed<<' '<<place(c->location_key)<<' '<<g.dead<<g.retired<<g.defended<<g.banned
           <<' '<<g.injuries<<' '<<g.aging<<' '<<w.canBox.count(id)<<' '<<c->details.age<<' '<<c->details.marker;
        for(auto x:c->details.genetic)out<<' '<<int(x);
        for(auto x:c->details.real)out<<' '<<int(x);
        out<<' '<<c->details.sex<<' '<<c->details.sexuality<<' '<<c->details.inbreeding
           <<' '<<g.fertility<<' '<<g.libido<<' '<<g.lover<<' '<<g.affection<<' '<<g.preferenceSex;
        if(g.mateCharm!=-100001)out<<" charm="<<g.mateCharm;
        for(auto x:c->parents.ids)out<<' '<<x;
        for(auto& k:g.keys)out<<" k"<<k<<'='<<g.limb(k);
        for(auto& [k,l]:g.skills)out<<" s"<<k<<'='<<l;
        for(auto& k:g.worn)out<<" w"<<k;
        if(w.aura.count(id))field(w.aura.at(id));
        out<<'\n';
    }
    for(auto& [id,m]:proposed.plans){
        if(!sorted.count(id)||sorted.at(id)->location_key!=m.source||!home(m.source)||
            (team?(w.box.empty()||m.target!=w.box||!w.canBox.count(id)):!home(m.target)))return {};
        out<<"move "<<id<<' '<<place(m.source)<<' '<<place(m.target)<<'\n';
    }
    return out.str();
}
}
