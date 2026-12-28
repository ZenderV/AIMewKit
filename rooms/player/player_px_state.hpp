#pragma once
// Developer preview only. Persist observations, never a proposed plan or a command.
#include "nights.hpp"

namespace mewkit::px {
struct BreedingRecord {
    int day=-1, first=-1, pair=-1, seen=-1, inherited=-1;
    bool twins=false;
    nights::Frame recent;

    Progress progress() const { return {first>=0,pair>=0}; }

    std::string encode(const std::string& slot) const {
        std::ostringstream out;
        out<<"PXHOME1 "<<slot<<" "<<day<<" "<<first<<" "<<pair<<" "<<twins<<" "
           <<seen<<" "<<inherited<<" "<<!recent.cats.empty()<<"\n";
        if(!recent.cats.empty())out<<recent.text();
        out<<"END\n";
        return out.str();
    }

    static bool decode(const std::string& raw,const std::string& slot,BreedingRecord& result){
        BreedingRecord r;
        std::istringstream in(raw);
        std::string tag,key;
        bool frame=false;
        if(!(in>>tag>>key>>r.day>>r.first>>r.pair>>r.twins>>r.seen>>r.inherited>>frame)||
           tag!="PXHOME1"||key!=slot||!same_day::valid(slot)||r.day<0||r.day>100000000)return false;
        for(int n:{r.first,r.pair,r.seen,r.inherited})if(n< -1||n>r.day)return false;
        if((r.pair>=0&&(r.first<0||r.pair<r.first))||
           (r.inherited>=0&&(r.seen<0||r.inherited<=r.seen))||
           (!r.twins&&(r.seen>=0||r.inherited>=0||frame)))return false;
        if(frame){
            if(r.seen<0||r.inherited>=0||!r.recent.read(in)||r.recent.day!=r.day||
               r.recent.trial||!r.recent.residents())return false;
            for(const auto& [id,row]:r.recent.cats)
                if(!row.hits.empty()&&(row.hits.size()!=1||!row.hits.count(twin)))return false;
        }
        if(r.encode(slot)!=raw)return false;
        result=std::move(r);
        return true;
    }
};

struct RosterFacts {
    Progress current;
    int carriers=0;
    nights::Frame frame;
    std::string key;
    bool ancestryComplete=true;
};

// The host supplies the same family rows as mkWorld, with no admission preview.
// Missing ancestry stays unknown. Never create unverified founder rows.
template<class ReadParents>
inline bool rosterFacts(const RoomSnapshot& s,const Profiles& genes,ReadParents read,RosterFacts& facts,
                        const RosterFacts* previous=nullptr){
    if(!s.valid||!s.in_house||s.suspended||!s.cat_database||!s.scene||s.game_day<0||
       s.game_day>100000000)return false;
    World w;
    std::ostringstream key;
    key<<s.game_day<<" "<<s.scene<<" "<<s.generation;
    int residents=0,qualified=0;
    std::set<Id> present;
    bool complete=s.cats.size()<=512;
    auto& frame=facts.frame;
    frame.day=s.game_day;
    for(const auto& loc:s.locations)if(home(loc.key))++frame.houses;
    std::vector<Id> stack;
    for(const auto& c:s.cats){
        if(!c.id||!present.insert(c.id).second)return false;
        if(c.parents.valid)w.family[c.id]=c.parents.ids;
        const auto it=genes.find(c.id);
        bool resident=home(c.location_key);
        if(!c.details.valid||it==genes.end()||!it->second.complete||!it->second.seed||it->second.seed==UINT64_MAX){
            if(resident)return false;
            complete=false;continue;
        }
        const auto& v=it->second;
        if(v.dead)continue;
        if(!c.parents.valid)complete=false;
        auto& row=frame.cats[c.id];
        row.seed=v.seed;row.parents=c.parents.ids;row.room=resident?c.location_key:"-";
        row.young=c.details.age>=0&&c.details.age<=1;
        if(!resident)continue;
        if(!c.active||c.record_only||!c.component)return false;
        ++residents;
        const bool good=qualifiedResident(c,v),carrier=v.has(twin);
        key<<"|"<<c.id<<" "<<v.seed<<" "<<c.details.revision<<" "<<c.details.age<<" "
           <<c.location_key<<" "<<good<<" "<<carrier<<" "<<c.parents.valid;
        if(c.parents.valid)key<<" "<<c.parents.ids[0]<<" "<<c.parents.ids[1];
        key<<" "<<eligible(c,v)<<" "<<c.details.sex<<" "<<c.details.sexuality<<" "<<v.preferenceSex
           <<" "<<v.lover<<" "<<v.affection<<" "<<v.mateCharm<<" "<<v.libido;
        if(good&&eligible(c,v)){
            ++qualified;
            if(c.parents.valid)for(Id p:c.parents.ids)if(p)stack.push_back(p);
        }
        if(!carrier)continue;
        ++facts.carriers;
        row.hits.insert(twin);
    }
    if(!complete||frame.houses<1||frame.houses>12)frame={};
    key<<"|"<<frame.text();
    if(!residents||residents>2048)return false;
    // Avoid rewalking a confirmed pedigree on every HUD refresh. Missing
    // ancestors are retried. A change of save, day, room or cat invalidates it.
    if(previous&&previous->ancestryComplete&&previous->key==key.str()){
        facts.current=previous->current;
        facts.key=previous->key;
        return true;
    }
    if(qualified>=2){
        std::set<Id> visited;
        while(!stack.empty()&&visited.size()<4096){
            Id id=stack.back();stack.pop_back();
            if(!visited.insert(id).second)continue;
            if(w.family.count(id)){
                for(Id p:w.family.at(id))if(p&&p<id)stack.push_back(p);
                continue;
            }
            std::array<Id,2> parents{};
            if(present.count(id)||!read(id,parents)){facts.ancestryComplete=false;continue;}
            w.family[id]=parents;
            for(Id p:parents)if(p&&p<id)stack.push_back(p);
        }
    }
    facts.current=observeRoster(s,genes,w,{});
    facts.key=key.str();
    return true;
}

inline void advanceRecord(BreedingRecord& r,const RosterFacts& facts,int day){
    r.day=day;
    if(facts.current.qualified&&r.first<0)r.first=day;
    if(facts.current.established&&r.pair<0)r.pair=day;
    if(!r.twins)return;
    if(facts.carriers&&r.seen<0)r.seen=day;
    // Compare yesterday's last real household with today's first confirmed one.
    const auto& a=r.recent;
    const auto& b=facts.frame;
    if(r.inherited<0&&a.day>=0&&a.day+1==b.day&&a.consistent(b)){
        for(const auto& [id,kid]:b.cats){
            auto p=kid.parents;
            if(!kid.young||!kid.hits.count(twin)||a.cats.count(id)||p[0]>=id||p[1]>=id||!a.together(p))continue;
            if(a.cats.at(p[0]).hits.count(twin)||a.cats.at(p[1]).hits.count(twin)){
                r.inherited=day;break;
            }
        }
    }
    r.recent=(facts.carriers&&r.inherited<0)?facts.frame:nights::Frame{};
}

enum class Observation { Waiting, Temporary, Ready, Rewind, Damaged, WriteFailed };

struct PlayerStudy {
    Observation status=Observation::Waiting;
    BreedingRecord record;
    RosterFacts facts;
    std::string slot, pending, saved;
    std::filesystem::path file;
    Id owner=0,menu=0;
    bool loaded=false;

    bool ready() const {return status==Observation::Ready;}
    bool matches(const RoomSnapshot& s,const std::string& key,Id generation) const {
        return ready()&&s.valid&&s.in_house&&!s.suspended&&s.cat_database==owner&&
               menu==generation&&slot==key&&record.day==s.game_day;
    }

    std::string compare(PlayerPreview& preview,const RoomSnapshot& s,const Profiles& genes,
                        const World& w,const Options& cfg,const Today& live,
                        const std::string& fingerprint,Id generation) const {
        if(!matches(s,w.slot,generation))return {};
        auto shadow=w;
        auto options=cfg;
        bool active=record.twins&&facts.carriers>0;
        options.focus=active?twin:"";
        std::set<std::string> goals;
        if(active)goals.insert(twin);
        shadow.transmittedParts.erase(twin);
        if(active&&record.inherited>=0)shadow.transmittedParts.insert(twin);
        const auto progress=record.progress();
        auto key=fingerprint+"|"+std::to_string(menu)+"|"+std::to_string(int(progress.stage()))+
                 "|"+std::to_string(record.twins)+"|"+std::to_string(facts.carriers)+
                 "|"+std::to_string(record.inherited);
        auto diff=preview.observe(s,genes,shadow,options,goals,live,key,&progress);
        if(diff.empty())return {};
        return diff+" twins="+std::to_string(record.twins)+" carriers="+std::to_string(facts.carriers)+
               " inherited="+std::to_string(record.inherited>=0);
    }

    bool store(const BreedingRecord& next){
        const auto raw=next.encode(slot);
        if(raw!=saved&&!same_day::write(file,raw)){
            status=Observation::WriteFailed;
            return false;
        }
        record=next;
        saved=raw;
        status=Observation::Ready;
        return true;
    }

    bool select(bool twins){
        if(!ready()||record.twins==twins)return false;
        auto next=record;
        next.twins=twins;
        next.seen=next.inherited=-1;
        next.recent={};
        advanceRecord(next,facts,next.day);
        return store(next);
    }

    // Rewinding never silently adopts a future milestone or overwrites it.
    bool restart(){
        if(status!=Observation::Rewind||pending.empty())return false;
        BreedingRecord next;
        next.twins=record.twins;
        advanceRecord(next,facts,observedDay);
        return store(next);
    }

    int observedDay=-1;
    template<class ReadParents>
    void poll(const RoomSnapshot& s,const Profiles& genes,const std::filesystem::path& folder,
              const std::string& identity,Id generation,bool allowed,ReadParents read){
        const bool trusted=same_day::valid(identity)&&!folder.empty();
        const auto path=trusted?folder/("breeding-"+identity+".txt"):std::filesystem::path{};
        if(!allowed||!s.cat_database){*this={};return;}
        if(s.cat_database!=owner||generation!=menu||identity!=slot||path!=file||
           s.game_day<observedDay){
            *this={};owner=s.cat_database;menu=generation;slot=identity;file=path;
        }
        observedDay=s.game_day;
        if(status==Observation::Damaged||status==Observation::WriteFailed)return;
        RosterFacts sample;
        if(!rosterFacts(s,genes,read,sample,ready()?&facts:nullptr)){
            pending.clear();status=Observation::Waiting;return;
        }
        auto confirmation=sample.key+"|"+std::to_string(int(sample.current.stage()));
        if(pending!=confirmation){
            pending=std::move(confirmation);status=Observation::Waiting;return;
        }
        if(ready()&&sample.key==facts.key&&facts.ancestryComplete)return;
        facts=std::move(sample);
        if(!trusted){
            record={};advanceRecord(record,facts,s.game_day);
            status=Observation::Temporary;return;
        }
        if(!loaded){
            std::error_code ec;
            if(std::filesystem::exists(file,ec)){
                saved=same_day::read(file);
                if(!BreedingRecord::decode(saved,slot,record)){
                    status=Observation::Damaged;return;
                }
            }else if(ec){status=Observation::Damaged;return;}
            loaded=true;
        }
        if(s.game_day<record.day){status=Observation::Rewind;return;}
        auto next=record;
        advanceRecord(next,facts,s.game_day);
        store(next);
    }
};
} // namespace mewkit::px
