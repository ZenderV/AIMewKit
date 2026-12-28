#pragma once
#include "returns.hpp"
#include "campaign.hpp"
namespace mewkit::training {
struct Class {const char* label;const char* event;};
struct Pool {const char* owner;const char* required;const char* chapter;};
inline const std::map<std::string,Class>& classes(){
    static const std::map<std::string,Class> data={
#include "training_classes.inl"
    };
    return data;
}
inline const std::map<std::string,Pool>& pools(){
    static const std::map<std::string,Pool> data={
#include "training_pools.inl"
    };
    return data;
}
inline const Encounter* area(const std::string& key){
    for(auto& e:encounters)if(e.chapter&&key==e.key)return &e;
    return nullptr;
}
struct Record {
    bool valid=false;
    std::set<std::string> skills;
};
// The v3 unlocks file contains seven vectors of length-prefixed native IDs.
// Only class, active and passive entries are used. Validate the complete blob.
inline Record decode(const void* blob,int bytes,const Armory& live){
    if(!live.classes||!live.unlocked.count("Colorless")||!blob||bytes<60||bytes>524288)return {};
    auto data=static_cast<const unsigned char*>(blob);
    std::uint32_t version;std::memcpy(&version,data,4);
    if(version!=3)return {};
    int pos=4;
    auto read=[&](std::uint64_t& v){
        if(bytes-pos<8)return false;
        std::memcpy(&v,data+pos,8);pos+=8;return true;
    };
    Record result;
    for(int i=0;i<7;++i){
        std::uint64_t count;
        if(!read(count)||count>4096)return {};
        std::set<std::string> seen;
        for(std::uint64_t j=0;j<count;++j){
            std::uint64_t size;
            if(!read(size)||!size||size>150||int(size)>bytes-pos)return {};
            std::string id(reinterpret_cast<const char*>(data+pos),size);pos+=int(size);
            if(id.find('\0')!=std::string::npos||!seen.insert(id).second)return {};
            if(i==1||i==2){
                for(auto& c:id)if(c>='a'&&c<='z')c-='a'-'A';
                id=(i==1?"A/":"P/")+id;
                auto it=pools().find(id);
                if(it==pools().end()||!*it->second.chapter||!result.skills.insert(id).second)return {};
            }
        }
        if(!i&&seen!=live.unlocked)return {};
    }
    if(pos!=bytes)return {};
    result.valid=true;return result;
}
inline Record inspect(const campaign::Reader& r,const std::filesystem::path& path,
                      const std::string& slot,int day,const Armory& gear){
    auto name=slot.substr(0,15);
    if(slot.size()!=32||day<0||!gear.classes||!r.integer||!r.type||!r.available(path,name))return {};
    campaign::Reader::Db* db=nullptr;
    campaign::Reader::Statement* q=nullptr;
    Record result;
    // A single read transaction avoids combining a newly loaded profile with old unlocks.
    const char* sql="SELECT substr(p.data,1,12),d.data,u.data FROM files p,properties d,files u "
        "WHERE p.key='save_file_cat' AND typeof(p.data)='blob' AND length(p.data) BETWEEN 700 AND 65536 "
        "AND d.key='current_day' AND typeof(d.data)='integer' AND u.key='unlocks' "
        "AND typeof(u.data)='blob' AND length(u.data) BETWEEN 60 AND 524288 "
        "AND (SELECT count(DISTINCT key) FROM properties WHERE key IN ('house_night','on_adventure') "
        "AND typeof(data)='integer' AND data=0)=2 LIMIT 2";
    if(!r.open(path.u8string().c_str(),&db,1,nullptr)&&db&&r.readonly(db,"main")==1&&
       !r.prepare(db,sql,-1,&q,nullptr)&&q&&r.step(q)==100&&r.integer(q,1)==day&&
       campaign::key(name,r.column(q,0),r.bytes(q,0))==slot){
        result=decode(r.column(q,2),r.bytes(q,2),gear);
        if(r.step(q)!=101)result={};
    }
    if(q&&r.finish(q))result={};
    if(db&&r.close(db))result={};
    return r.available(path,name)?result:Record{};
}
inline std::string base(const std::string& key){
    auto it=activeUpgrades().find(key);
    return it==activeUpgrades().end()?key:it->second;
}
inline bool skill(const std::string& key){return key.rfind("A/",0)==0||key.rfind("P/",0)==0;}
enum class Stage { Unknown,Owned,Class,Verify,Unlock,Learn };
struct Task {
    std::string goal,source,role,pool;
    Stage stage=Stage::Unknown;
    const Encounter* destination=nullptr;
    Id learner=0;
    int residents=0,boxed=0;
    bool upgrade=false,hasBase=false;
    std::string issue;
};
inline Task describe(const RoomSnapshot& s,const Profiles& profiles,const World& w,const Record& disk,
                     const std::string& key){
    Task t;t.goal=key;t.source=base(key);t.upgrade=t.source!=key;
    for(auto& c:s.cats){
        auto g=profiles.find(c.id);
        if(g==profiles.end()||!g->second.complete||g->second.dead||!g->second.skills.count(key))continue;
        if(findCat(s,c.id))++t.residents;
        else if(!w.box.empty()&&c.location_key==w.box&&actor(s,c.id))++t.boxed;
    }
    if(t.residents||t.boxed){t.stage=Stage::Owned;return t;}
    auto it=pools().find(t.source);
    if(it==pools().end()){t.issue="未在职业常规技能池找到，来源待核实";return t;}
    auto& p=it->second;t.pool=p.owner;
    if(!w.gear.classes){t.issue="当前职业解锁情况未知";return t;}
    if(*p.chapter&&!disk.valid){
        t.stage=Stage::Verify;t.role=p.required;t.destination=area(p.chapter);
        t.issue="磁盘解锁记录待核对";return t;
    }
    const bool locked=*p.chapter&&!disk.skills.count(t.source);
    t.role=locked?p.required:p.owner;
    if(!w.gear.unlocked.count(t.role)){
        t.stage=Stage::Class;t.destination=area(classes().at(t.role).event);
        if(!t.destination)t.issue="请先确认职业解锁";
    }else if(locked){
        t.stage=Stage::Unlock;t.destination=area(p.chapter);
    }else t.stage=Stage::Learn;
    return t;
}
struct Candidate {
    Id id=0;
    int merit=0;
    bool upgrade=false;
};
inline std::vector<Task> plan(const RoomSnapshot& s,const Profiles& profiles,const World& w,
                              const Today& a,const Options& cfg,const Record& record){
    std::vector<Task> out;
    if(!skill(cfg.focus))return out;
    out.push_back(describe(s,profiles,w,record,cfg.focus));
    if(complementarySkills(cfg.focus,cfg.mateSkill))
        out.push_back(describe(s,profiles,w,record,cfg.mateSkill));
    std::array<std::vector<Candidate>,2> choices;
    for(auto& v:choices)v.push_back({});
    for(size_t j=0;j<out.size();++j){
        auto& t=out[j];
        if(t.stage!=Stage::Learn&&t.stage!=Stage::Unlock)continue;
        if(!s.valid||!s.in_house||s.suspended||!w.defenseKnown||w.defense()){
            t.issue="仅在普通出征时推荐";continue;
        }
        if(!a.complete||a.team.size()!=4||a.holdBox||!a.mission.issue.empty()||
           std::set<Id>(a.team.begin(),a.team.end()).size()!=4){
            t.issue="待确认四只出征队员";continue;
        }
        if(t.destination&&a.destination&&a.destination!=t.destination){
            t.issue=a.mission.selected?"博士任务优先，另排此行程":"与当前目的地不同";continue;
        }
        for(auto id:a.team){
            auto c=actor(s,id);
            if(!c||!profiles.count(id)||cfg.locked.count(id)||!a.cats.count(id)||
               (c->location_key!=w.box&&!w.canBox.count(id)))continue;
            auto& g=profiles.at(id);
            if(!g.complete||!g.gearKnown||g.dead||g.retired||g.defended||!g.gains.empty()||g.injuries||
               !eligible(*c,g))continue;
            auto& collar=c->details.collar;
            if(collar!="Colorless"&&collar!=t.role)continue;
            bool ready=t.upgrade&&g.skills.count(t.source);
            if(t.stage==Stage::Learn&&!ready){
                // A base target and its upgraded slot are distinct breeding goals.
                auto upgraded=upgradedActive(t.source);
                if(upgraded&&g.skills.count(upgraded))continue;
                int used=0;
                for(auto& [k,level]:g.skills)used+=!k.empty()&&k.front()==t.goal.front();
                if(used>=3)continue;
            }
            int merit=genetic7(*c)*2+(collar==t.role?16:0)+(ready?40:0);
            if(out.size()==2&&g.skills.count(out[1-j].goal))merit+=32;
            choices[j].push_back({id,merit,ready});
        }
        if(choices[j].size()==1)t.issue="队内缺少合适人选，请核对项圈、伤势和技能位";
    }
    // Never recommend a second class for the same cat, or two different
    // destinations for one expedition. Prefer a single future carrier.
    std::tuple<int,int,int,Id,Id> best{-1,0,0,0,0};
    for(auto x:choices[0])for(auto y:choices[1]){
        if(x.id&&y.id){
            if(out[0].destination&&out[1].destination&&out[0].destination!=out[1].destination)continue;
            if((x.id==y.id)!=(out[0].role==out[1].role))continue;
        }
        auto key=std::make_tuple(int(bool(x.id))+int(bool(y.id)),int(bool(x.id)),
                x.merit+y.merit,UINT64_MAX-x.id,UINT64_MAX-y.id);
        if(key<=best)continue;
        best=key;out[0].learner=x.id;out[0].hasBase=x.upgrade;
        if(out.size()>1){out[1].learner=y.id;out[1].hasBase=y.upgrade;}
    }
    for(size_t i=0;i<out.size();++i)
        if(!out[i].learner&&choices[i].size()>1)out[i].issue="与首选目标冲突，留待下次";
    return out;
}
}
