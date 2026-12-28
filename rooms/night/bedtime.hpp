#pragma once
#include "assistant.hpp"

namespace mewkit::bedtime {
struct Room {
    int group=0; // 1 main, 2 secondary, 3 additional planned pair
    bool matched=false,keepDisease=false,stress=false;
    Id otherA=0,otherB=0;
    bool kin=false,uncertain=false;
};
struct Review {
    Id owner=0;
    int day=-1;
    std::map<Id,std::string> positions;
    std::map<std::string,Room> rooms;
    CapacityForecast places;
    bool valid=false,foodKnown=false,defenseKnown=false,today=false,tomorrow=false;
    int planned=0,unplanned=0,risks=0,living=0,foodGap=0,guardGap=0;
    bool current(const RoomSnapshot& s)const{
        if(!valid||!s.valid||s.suspended||!s.in_house||day!=s.game_day||owner!=s.cat_database||
           positions.size()!=s.cats.size())return false;
        for(auto& c:s.cats){
            auto it=positions.find(c.id);
            if(it==positions.end()||it->second!=c.location_key)return false;
        }
        return true;
    }
};
// Use residents and effects from the same sample. No proposed move, outing,
// donation or cleaning is credited here, even if the controller is armed.
inline Review inspect(const RoomSnapshot& s,const Profiles& g,const World& w,const Today& a){
    Review r;
    r.owner=s.cat_database;r.day=s.game_day;
    r.foodKnown=w.resources&&w.food>=0;
    r.defenseKnown=w.defenseKnown&&(w.boss.empty()||w.countdown>=0);
    r.today=w.defense();
    r.tomorrow=r.defenseKnown&&!w.boss.empty()&&w.countdown==1;
    if(r.tomorrow)r.guardGap=std::max(0,4-int(a.tomorrow.checked?a.tomorrow.team.size():a.guard.size()));
    if(!s.valid||!s.in_house||s.suspended||!r.owner||r.day<0||!a.complete||
        !w.effects||w.rooms.empty()||a.cats.size()!=s.cats.size())return r;
    std::map<std::string,std::vector<const Cat*>> residents;
    for(auto& c:s.cats){
        if(!c.id||!r.positions.emplace(c.id,c.location_key).second||!a.cats.count(c.id))return r;
        if(!home(c.location_key))continue;
        if(!w.rooms.count(c.location_key)||!g.count(c.id))return r;
        auto& v=a.cats.at(c.id);
        if(v.dead!=g.at(c.id).dead)return r;
        if(c.active&&!c.record_only)residents[c.location_key].push_back(&c);
        if(v.dead)continue;
        if(!c.active||c.record_only||!g.at(c.id).complete)return r;
        ++r.living;
        if(v.preserveDisease)r.rooms[c.location_key].keepDisease=true;
    }
    if(r.living!=a.housed)return r;
    r.foodGap=r.foodKnown?std::max(0,r.living-w.food):0;
    r.places.returning=returnCount(s,w);
    for(auto& [key,cap]:w.rooms){
        auto& room=r.rooms[key];
        auto& cats=residents[key];
        auto& e=cap.sum;
        if(!home(key)||int(cats.size())!=cap.count)return r;
        for(double v:{e.comfort,e.stim,e.health,e.evolution,e.appeal,e.suppress,e.risk})
            if(!std::isfinite(v))return r;
        room.stress=cap.count&&(!compatible(cap,room.keepDisease)||cap.net()<0);
        if(room.stress)++r.risks;
        if(a.safe)room.group=key==a.nursery?1:key==a.secondary?2:a.additionalPairs.count(key)?3:0;
        if(room.group)++r.planned;
        int remains=0;
        for(auto c:cats)if(g.at(c->id).dead)++remains;
        // Locks and kinship filter the assistant's plans, not native cohabitation.
        // Show one example per room. Prefer an immediate relative if present.
        if(e.suppress==0)for(auto x:cats){
            if(room.kin)break;
            auto& gx=g.at(x->id);
            if(!eligible(*x,gx))continue;
            for(auto y:cats){
                auto& gy=g.at(y->id);
                if(x->id>=y->id||!eligible(*y,gy)||!matchesPair(*x,gx,*y,gy))continue;
                double ab=mateWeight(*x,gx,*y,gy),ba=mateWeight(*y,gy,*x,gx);
                if(!ab||!ba)continue;
                auto& p=room.group==1?a.pair:room.group==3?a.additionalPairs.at(key):a.backup;
                if(room.group&&nurseryOK(cap,room.keepDisease,remains)&&
                    ((x->id==p.a&&y->id==p.b)||(x->id==p.b&&y->id==p.a))){
                    room.matched=true;room.uncertain=ab<0||ba<0;
                    ++r.places.breeders;
                    break;
                }
                bool kin=closeKin(*x,*y);
                if(!room.otherA||kin){
                    room.otherA=x->id;room.otherB=y->id;room.kin=kin;room.uncertain=ab<0||ba<0;
                }
                if(kin)break;
            }
        }
        if(room.otherA)++r.unplanned;
        if(room.stress){++r.places.blocked;continue;}
        int free=std::max(0,roomPlaces(cap,room.keepDisease)-cap.count);
        if(room.matched)r.places.shared+=free;
        else r.places.spare+=free;
    }
    r.valid=true;
    return r;
}

// Auto-night runs only in the staged lab. The ordinary review may show
// uncertain matches, but they cannot authorize an unattended transition.
enum class Decision { Stop, Breed, Mature, Visitor };
struct Gate {
    Decision decision=Decision::Stop;
    std::string reason="invalid_snapshot",actual;
    bool ready()const{return decision!=Decision::Stop;}
};
// A bounded observation of the original tutorial household. Only the
// non-breeding floor has Evolution furniture. No assistant moves allowed.
inline bool probeLayout(const RoomSnapshot& s,const World& w,const Today& a,const Options& cfg){
    const std::string floor="room:Floor1_Large",attic="room:Attic";
    if(s.game_day<11||s.game_day>13||a.housed<11||a.housed>(s.game_day==13?13:11)||
       a.remains||!cfg.locked.empty()||!cfg.uses.empty()||
       cfg.autoTeam||!cfg.focus.empty()||cfg.explore||a.explorer||w.rooms.size()!=2||
       !w.rooms.count(floor)||!w.rooms.count(attic))return false;
    auto& base=w.rooms.at(floor);auto& top=w.rooms.at(attic);
    if(base.count!=7||base.sum.suppress!=1||base.sum.evolution!=20||base.sum.risk>0||
       base.net()<2||base.sum.health<0||base.sum.health>10||top.count!=a.housed-7||top.sum.suppress!=0||
       top.sum.evolution!=0||top.net()<2||!compatible(top,true))return false;
    std::set<Id> fixed{8,9,12,14,16,18,19},open{4,20,21,22};
    for(auto& c:s.cats)if(home(c.location_key)){
        if(!c.active||c.record_only||!c.details.valid||!a.cats.count(c.id)||a.cats.at(c.id).dead)return false;
        if(c.location_key==floor){if(!fixed.erase(c.id))return false;}
        else if(c.location_key!=attic)return false;
        else if(!open.erase(c.id)){
            if(s.game_day!=13||c.id<=22||c.details.age!=1||!c.parents.valid)return false;
            const std::set<Id> founders{4,20,21,22};
            auto x=c.parents.ids[0],y=c.parents.ids[1];
            if(x==y||!founders.count(x)||!founders.count(y))return false;
        }
    }
    return fixed.empty()&&open.empty();
}
inline Gate gate(const RoomSnapshot& s,const Profiles& g,const World& w,const Today& a,
                 const Options& cfg,bool moved,bool probe=false){
    Gate out;
    const auto r=inspect(s,g,w,a);
    if(!r.valid||!r.foodKnown||r.foodGap||!r.defenseKnown||r.today||r.living<2)return out;
    bool open=false,space=false,adult=false,uncertain=false;
    for(auto& [key,cap]:w.rooms){
        if(!findRoom(s,key))return out;
        if(cap.sum.suppress>.99||cap.net()<=-10)continue;
        if(allowNursery(cfg.uses,key)&&!r.rooms.at(key).stress)open=true;
        if(!breedingUse(roomUse(cfg.uses,key))&&roomPlaces(cap,r.rooms.at(key).keepDisease)>cap.count)space=true;
    }
    bool possible=false,planned=false,kin=false;
    for(auto& p:pairs(s,g,{},0,false)){
        auto x=findCat(s,p.a),y=findCat(s,p.b);
        if(!x||!y||!home(x->location_key)||!home(y->location_key))continue;
        if(!p.measured()){uncertain=true;continue;}
        if(cfg.rush||!p.kin)possible=true;
        auto& key=x->location_key;
        if(key!=y->location_key)continue;
        auto& cap=w.rooms.at(key);
        if(cap.sum.suppress>.99||p.attempts(cap.net())<=0||p.litter<=0)continue;
        if(p.kin)kin=true;
        if(!out.actual.empty())out.actual+=";";
        out.actual+=key+","+std::to_string(p.a)+","+std::to_string(p.b);
        if(p.a==a.pair.a&&p.b==a.pair.b)planned=true;
    }
    if(kin&&!cfg.rush){out.reason="close_kin_present";return out;}
    if(probe){
        if(moved||uncertain||!probeLayout(s,w,a,cfg)||r.risks!=1||out.actual.empty()){
            out.reason="invalid_probe_layout";return out;
        }
    }else if(r.risks){
#ifdef MK_BETA_PURE
        // Check actual residents and actual exposure independently of the
        // plan. Only the staged QA configuration can set labParts.
        bool trial=cfg.labParts&&cfg.focus.rfind("M/",0)==0&&a.pure&&a.safe&&!a.shifts&&
            r.risks==1&&w.rooms.size()>=3&&w.rooms.count(a.sampleRoom)&&r.rooms.at(a.sampleRoom).stress;
        if(trial){
            auto sample=w.rooms.at(a.sampleRoom);
            trial=sample.sum.evolution>0&&sample.sum.evolution<=10&&sample.count<=4&&
                  sample.net()>=0&&sample.sum.suppress==0&&!a.nests.count(a.sampleRoom);
            sample.sum.evolution=0;
            trial=trial&&compatible(sample,true);
            for(auto& c:s.cats)if(c.location_key==a.sampleRoom){
                auto& v=g.at(c.id);
                if(!a.pureKeep.count(c.id)||v.dead||!v.complete||!v.worn.empty()||!v.gearKnown||
                   !c.details.valid||cfg.locked.count(c.id)||genetic7(c)==7||v.has(cfg.focus)||
                   a.cats.at(c.id).target!=a.sampleRoom)trial=false;
            }
        }
        if(!trial)
#endif
        {out.reason="room_risk";return out;}
    }
    if(!out.actual.empty()){
        out.decision=Decision::Breed;
        out.reason=planned?"planned":"other_resident_pair";
        return out;
    }
    if(!open){out.reason="no_open_nursery";return out;}
    if(possible||moved||a.pair.a){
        out.reason=moved?"move_not_effective":"separated_or_suppressed";
        return out;
    }
    if(uncertain){out.reason="unknown_weight";return out;}
    // Simulate just the next age transition. Discard the projection each day.
    auto next=s;
    for(auto& c:next.cats)if(home(c.location_key)&&!cfg.locked.count(c.id)){
        if(eligible(c,g.at(c.id)))adult=true;
        if(c.details.age==1)c.details.age=2;
    }
    for(auto& p:pairs(next,g,{},0,!cfg.rush)){
        auto x=findCat(s,p.a),y=findCat(s,p.b);
        if(!x||!y||!home(x->location_key)||!home(y->location_key)||!p.measured()||
           cfg.locked.count(p.a)||cfg.locked.count(p.b)||
           (x->details.age!=1&&y->details.age!=1))continue;
        auto trial=a;
        trial.pair=p;trial.safe=false;trial.nursery.clear();
        allocate(next,w,cfg,trial,0,false,true);
        if(!trial.safe)continue;
        out.decision=Decision::Mature;
        out.reason="mature_"+std::to_string(p.a)+"_"+std::to_string(p.b);
        return out;
    }
    if(adult&&space&&cfg.autoAdmit&&cfg.newBlood&&cfg.complement&&
       !a.incoming&&w.visitorIssue.empty()&&w.food>=a.housed+4){
        out.decision=Decision::Visitor;
        out.reason="await_new_blood";
        return out;
    }
    out.reason="no_recovery";
    return out;
}
}
