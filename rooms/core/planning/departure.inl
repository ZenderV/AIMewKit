// Project only the cats leaving the house now. Later room moves are optional
// and cannot be counted on to repair a harmful departure.
struct Departure {
    std::map<std::string,Capacity> rooms;
    std::set<Id> conflict;
};
inline bool safeAfter(const Capacity& before,const Capacity& after,bool preserve){
    return !after.count||(after.count>0&&after.net()>=std::min(0.,before.net())&&
        after.sum.health>=std::min(0.,before.sum.health)&&
        (!preserve||after.sum.health<=std::max(10.,before.sum.health))&&
        after.sum.risk<=std::max(0.,before.sum.risk)&&after.sum.evolution<=std::max(0.,before.sum.evolution)&&
        (before.sum.suppress<=0||after.sum.suppress>0));
}
inline Departure departures(const RoomSnapshot& s,const World& w,const Today& plan,const std::set<Id>& ids){
    Departure d{w.rooms,{}};
    std::set<std::string> preserve;
    std::map<std::string,std::set<Id>> leaving;
    for(auto& c:s.cats)if(home(c.location_key)){
        auto& k=c.location_key;
        if(!ids.count(c.id)){
            if(plan.cats.count(c.id)&&plan.cats.at(c.id).preserveDisease)preserve.insert(k);
            continue;
        }
        if(!w.rooms.count(k)||!w.aura.count(c.id)){d.conflict.insert(c.id);return d;}
        d.rooms.at(k).adjust(w.aura.at(c.id),-1);
        leaving[k].insert(c.id);
    }
    for(auto& [k,selected]:leaving){
        auto& before=w.rooms.at(k);auto& after=d.rooms.at(k);
        if(!safeAfter(before,after,preserve.count(k)!=0)){
            d.conflict=selected;return d;
        }
    }
    return d;
}
// Fallback for an unsafe optimum. Evaluate complete subsets: an unsafe
// prefix can become safe if two residents with opposite effects both leave.
inline Formation checkCombinations(const RoomSnapshot& s,const World& w,const Today& plan,
                                   const std::vector<const Cat*>& choices,const std::map<Id,int>& traits){
    struct State {Capacity base,after;int watched=0;};
    struct Option {Id id;State* room;const Effects* aura;int power,mask,bits,watched;};
    std::map<std::string,State> rooms;
    for(auto& [k,r]:w.rooms)rooms[k]={r,r,0};
    for(auto& c:s.cats)if(rooms.count(c.location_key)&&plan.cats.count(c.id)&&plan.cats.at(c.id).preserveDisease)
        ++rooms.at(c.location_key).watched;
    auto base=selectTeam({},plan.team,plan.cats,{},{},plan.emphasis());
    if(!base.valid)return {};
    std::set<Id> seen(plan.team.begin(),plan.team.end());
    std::vector<Option> pool;
    int left[7]={};
    for(auto c:choices){
        if(!seen.insert(c->id).second)continue;
        auto& v=plan.cats.at(c->id);
        int bits=traits.count(c->id)?traits.at(c->id):0;
        for(int j=0;j<7;++j)left[j]+=bool(bits&(1<<j));
        if(v.reserve)continue;
        if(w.effects&&(!rooms.count(c->location_key)||!w.aura.count(c->id)))continue;
        pool.push_back({c->id,w.effects?&rooms.at(c->location_key):nullptr,w.effects?&w.aura.at(c->id):nullptr,
                        v.power,v.combat.mask,bits,v.preserveDisease});
    }
    Formation best;
    auto visit=[&](auto& self,size_t pos,Formation f)->void{
        // More departures cannot restore a lost pair. Room effects,
        // however, can compensate, so never prune on a partial room sum.
        if(!plan.keepsBreeders(f))return;
        if(f.betterThan(best)){
            bool ok=true;
            for(auto& [key,r]:rooms)if(r.after.count!=r.base.count&&!safeAfter(r.base,r.after,r.watched>0)){ok=false;break;}
            if(ok)best=f;
        }
        if(f.size==4)return;
        for(size_t i=pos;i<pool.size()&&f.size+pool.size()-i>=size_t(best.size);++i){
            auto& o=pool[i];
            bool last=false;
            for(int j=0;j<7;++j)if((o.bits&(1<<j))&&left[j]<=1)last=true;
            if(last)continue;
            for(int j=0;j<7;++j)left[j]-=bool(o.bits&(1<<j));
            Capacity saved;
            if(o.room){
                saved=o.room->after;
                o.room->after.adjust(*o.aura,-1);o.room->watched-=o.watched;
            }
            auto next=f;next.ids[next.size++]=o.id;next.power+=o.power;next.mask|=o.mask;
            self(self,i+1,next);
            if(o.room){o.room->after=saved;o.room->watched+=o.watched;}
            for(int j=0;j<7;++j)left[j]+=bool(o.bits&(1<<j));
        }
    };
    visit(visit,0,base);
    return best;
}
inline Formation safeSquad(const RoomSnapshot& s,const World& w,Today& plan,
                           const std::vector<const Cat*>& choices,const std::map<Id,int>& traits){
    auto optimum=selectTeam(choices,plan.team,plan.cats,traits,{},plan.emphasis());
    if(!optimum.valid)return optimum;
    auto roomSafe=[&](const Formation& f){
        return !w.effects||departures(s,w,plan,{f.ids.begin(),f.ids.begin()+f.size}).conflict.empty();
    };
    bool mates=plan.keepsBreeders(optimum);
    if(mates&&roomSafe(optimum))return optimum;
    auto explain=[&](const Formation& best){
        plan.departureNote=mates?"装箱会影响房间属性。":!keepsPairs(plan.sharedTargets,optimum)?
            "原队伍会让同猫组合失去最后一组可配亲本。":!keepsPairs(plan.lines,optimum)?
            "原队伍会带走关注目标的最后一组可配亲本。":"原队伍会让单项 7 失去最后一组可配亲本。";
        plan.departureNote+=best.size==4?"已调整队伍。":"暂不补满。";
    };
    if(choices.size()<=48){
        auto best=checkCombinations(s,w,plan,choices,traits);
        explain(best);
        return best;
    }
    // Every different full team must omit at least one proposed non-fixed
    // member. Even an unrelated swap can free a compensating aura.
    Formation best;
    std::set<std::set<Id>> visited;
    std::vector<std::set<Id>> queue(1);
    for(size_t j=0;j<queue.size();++j){
        auto candidate=j?selectTeam(choices,plan.team,plan.cats,traits,queue[j],plan.emphasis()):optimum;
        if(!candidate.valid||!candidate.betterThan(best))continue;
        std::set<Id> conflict;
        bool compatible=plan.keepsBreeders(candidate,&conflict);
        if(compatible&&roomSafe(candidate)){best=candidate;continue;}
        for(int i=candidate.size-1;i>=int(plan.team.size())&&visited.size()<64;--i){
            auto id=candidate.ids[i];
            if(!compatible&&!conflict.count(id))continue;
            auto next=queue[j];next.insert(id);
            if(visited.insert(next).second)queue.push_back(std::move(next));
        }
    }
    explain(best);
    plan.departureNote+=" 候选超过 48 只，只检查部分替代组合。";
    return best.valid?best:selectTeam({},plan.team,plan.cats,{},{},plan.emphasis());
}
