// Opt-in dev build only. The old player proposal remains the sole execution source.
namespace px {
#ifdef MK_PX_LIVE
// Missing personal data must never stand in for a missing physical actor.
inline bool unreadable(const Cat& c,const Profiles& genes){
    auto it=genes.find(c.id);
    if(it==genes.end())return true;
    const auto& v=it->second;
    return !c.details.valid||!v.complete||!v.seed||v.seed==UINT64_MAX||
           (!v.dead&&(!v.gearKnown||!c.parents.valid||c.details.age<0||v.aging<0||v.aging>2));
}

#endif
inline bool qualifiedResident(const Cat& c,const Genes& v){
    if(!c.active||c.record_only||!c.details.valid||!home(c.location_key)||!v.complete||v.dead||
       !pure_stock::healthyFull(genetic7(c),c.details.inbreeding,!birthDefects(v)&&!v.slots))return false;
    for(const auto& key:v.keys){
        if(key==twin)continue;
        auto part=partOf(key);
        if(part&&std::accumulate(part->delta.begin(),part->delta.end(),0)<0)return false;
    }
    return true;
}

inline Progress observeRoster(const RoomSnapshot& s,const Profiles& genes,const World& w,Progress history){
    if(history.established)return history;
    Kinship kin{w.family};
    std::vector<const Cat*> adults;
    for(const auto& c:s.cats){
        if(!genes.count(c.id))continue;
        const auto& v=genes.at(c.id);
#ifdef MK_PX_LIVE
        if(unreadable(c,genes))continue;
#endif
        if(!qualifiedResident(c,v))continue;
        history.qualified=true;
        if(!eligible(c,v))continue;
        for(auto mate:adults){
            const auto& m=genes.at(mate->id);
            double f=kin.estimate(c.id,mate->id);
            if(f>=0&&f<=pure_stock::preferred&&matchesPair(c,v,*mate,m)&&
               mateWeight(c,v,*mate,m)>0&&mateWeight(*mate,m,c,v)>0){
                history.established=true;
                return history;
            }
        }
        adults.push_back(&c);
    }
    return history;
}

inline auto plannedPairs(const Today& a){
    std::map<std::string,std::array<Id,2>> pairs;
    auto add=[&](const std::string& room,const Pair& p){
        if(!room.empty()&&p.a&&p.b)pairs[room]={p.a,p.b};
    };
    add(a.nursery,a.pair);
    add(a.secondary,a.backup);
    for(const auto& item:a.additionalPairs)add(item.first,item.second);
    return pairs;
}

// Session-local observation only. Never persist a hypothetical household or an action.
struct PlayerPreview {
    std::uintptr_t owner=0;
    int day=-1;
    std::string slot,last;
    Progress history;

    std::string observe(const RoomSnapshot& s,const Profiles& genes,const World& w,
                        const Options& cfg,const std::set<std::string>& goals,
                        const Today& live,const std::string& fingerprint,const Progress* confirmed=nullptr){
        if(owner!=s.cat_database||slot!=w.slot||day>s.game_day){
            owner=s.cat_database;slot=w.slot;day=-1;history={};last.clear();
        }
        if(!owner||!s.valid||s.suspended||!s.in_house||s.game_day<0||
           !live.complete||!w.effects||!w.resources||!w.defenseKnown||w.defense()||
           (day==s.game_day&&last==fingerprint))return {};
        for(const auto& c:s.cats){
            // The final succession audit can inspect any located cat, including a non-resident.
            if(c.location&&!genes.count(c.id))return {};
            if(home(c.location_key)&&(!genes.count(c.id)||!genes.at(c.id).complete||
               !w.aura.count(c.id)||!w.rooms.count(c.location_key)))return {};
        }
        day=s.game_day;last=fingerprint;
        history=confirmed?*confirmed:observeRoster(s,genes,w,history);
        if(!cfg.focus.empty()&&cfg.focus!=twin)return "skipped=unsupported-focus";
        auto candidate=calculate(s,genes,w,cfg,goals,history);
        const auto& a=candidate.plan;
        int moves=0;
        for(const auto& [id,c]:live.cats)
            moves+=!a.cats.count(id)||a.cats.at(id).target!=c.target;
        return "day="+std::to_string(day)+" stage="+std::to_string(int(history.stage()))+
            " pure="+std::to_string(a.pure)+" safe="+std::to_string(a.safe)+
            " pairs_changed="+std::to_string(plannedPairs(a)!=plannedPairs(live))+
            " keep_changed="+std::to_string(a.pureKeep!=live.pureKeep)+
            " rooms_changed="+std::to_string(moves)+
            " guest_changed="+std::to_string(a.incoming!=live.incoming||a.entry!=live.entry)+
            " crew_changed="+std::to_string(a.team!=live.team);
    }
};
}
