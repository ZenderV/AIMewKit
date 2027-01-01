inline double burden(const std::map<std::string,Capacity>& rooms){
    double sum=0;for(auto& [key,cap]:rooms)sum+=cap.stress();return sum;
}
inline double worstShortfall(const std::map<std::string,Capacity>& rooms){
    double gap=0;
    for(auto& [key,cap]:rooms)if(cap.count)gap=std::max(gap,-cap.net());
    return gap;
}
inline bool nurseryOK(const Capacity& n,bool disease,int remains=0){
    // Only live residents compete for a mate. Native occupied slots and
    // their effects still count towards comfort, health and capacity.
    return n.count==2+remains&&n.sum.suppress==0&&n.sum.risk<=0&&n.sum.evolution==0&&
           n.sum.health>=0&&(!disease||n.sum.health<=10)&&n.net()>=0;
}
inline bool compatible(const Capacity& cap,bool disease){
    return cap.sum.risk<=0&&(cap.sum.evolution==0||(cap.tenRoom&&cap.sum.evolution>0))&&cap.sum.health>=0&&(!disease||cap.sum.health<=10);
}
inline int roomPlaces(const Capacity& cap,bool preserve){
    if(cap.count<0||!compatible(cap,preserve)||!std::isfinite(cap.sum.comfort)||cap.sum.comfort<0)return 0;
    return std::max(0,4+int(std::floor(std::min(10000.,cap.sum.comfort)))-cap.stationary);
}
inline int returnCount(const RoomSnapshot& s,const World& w){
    if(w.box.empty())return 0;
    return int(std::count_if(s.cats.begin(),s.cats.end(),[&](auto& c){return c.location_key==w.box;}));
}
inline bool relieve(const RoomSnapshot& s,const World&w,const Options&cfg,Today& a){
    auto caps=w.rooms;
    std::map<Id,std::string> moves;
    for(int step=0;step<64;++step){
        double best=.01;
        Id pick=0;std::string from,to;
        for(auto& c:s.cats){
            auto& src=c.location_key;
            if(!caps.count(src)||!w.aura.count(c.id)||moves.count(c.id)||cfg.roomPins().count(c.id)||
               a.cats.at(c.id).reserve||caps.at(src).net()>=0)continue;
            auto left=caps.at(src);left.adjust(w.aura.at(c.id),-1);
            for(auto& [dst,before]:caps)if(dst!=src&&!breedingUse(roomUse(cfg.uses,dst))){
                auto right=before;right.adjust(w.aura.at(c.id),1);
                if(!compatible(right,false))continue;
                if(right.net()<0||left.sum.health<caps.at(src).sum.health||
                   left.sum.risk>caps.at(src).sum.risk||left.sum.evolution>caps.at(src).sum.evolution||
                   left.net()<=caps.at(src).net())continue;
                auto gain=caps.at(src).stress()+before.stress()-left.stress()-right.stress();
                if(gain>best){best=gain;pick=c.id;from=src;to=dst;}
            }
        }
        if(!pick)break;
        caps.at(from).adjust(w.aura.at(pick),-1);caps.at(to).adjust(w.aura.at(pick),1);
        moves[pick]=to;
    }
    if(moves.empty())return false;
    for(auto& c:s.cats)a.cats.at(c.id).target=moves.count(c.id)?moves.at(c.id):c.location_key;
    a.projected=caps;a.shifts=int(moves.size());a.nursery.clear();a.relief=a.safe=true;
    a.problem="独立繁育房条件不足，先分散拥挤住户，保留主亲本原位";
    return true;
}
inline void crowdingFallback(const RoomSnapshot& s,const World& w,const Options& cfg,Today& a){
    if(!a.complete||!w.effects||w.rooms.size()<2||a.relief||worstShortfall(w.rooms)<4)return;
    const auto& alternative=a.safe?a.projected:w.rooms;
    if(worstShortfall(alternative)<4)return;
    // Only use spare non-negative capacity. Leave the protected animals in
    // place, and give up isolation only for a strictly better household plan.
    auto shared=a;
    if(!relieve(s,w,cfg,shared)||worstShortfall(shared.projected)>=worstShortfall(alternative)||
       burden(shared.projected)>=burden(alternative)-.001)return;
    shared.secondary.clear();
    shared.problem="严重拥挤，优先利用空位分流。亲本留在原房，可能与其他猫配对。";
    a=std::move(shared);
}
// Compare each legal nursery with its spillover costs. Keep other cats in place
// unless an occupant must move or relieving a crowded room strictly reduces stress.
inline void allocate(const RoomSnapshot&s,const World&w,const Options&cfg,Today& plan,int reserveBeds=0,bool fallback=true,bool keepRemains=false){
    const auto& p=plan.pair;
    const bool disease=plan.cats.at(p.a).preserveDisease||plan.cats.at(p.b).preserveDisease;
    double best=-1e100;
    const auto initial=burden(w.rooms);
    for(auto& [dest,initialRoom]:w.rooms){
        if(!allowNursery(cfg.uses,dest,reserveBeds>0))continue;
        auto caps=w.rooms;
        std::map<Id,std::string> position;
        std::vector<Id> spill;
        int remains=0;
        bool valid=true;
        for(auto& c:s.cats)if(home(c.location_key)){
            auto& here=c.location_key;
            bool parent=c.id==p.a||c.id==p.b;
            if(plan.cats.at(c.id).dead){
                if(parent||!caps.count(here)||(!keepRemains&&here==dest)){valid=false;break;}
                position[c.id]=here;
                if(c.active&&!c.record_only){
                    if(!w.aura.count(c.id)){valid=false;break;}
                    if(here==dest)++remains;
                }
                continue;
            }
            if(!caps.count(here)||!w.aura.count(c.id)){valid=false;break;}
            if(!parent&&here!=dest){position[c.id]=here;continue;}
            if(cfg.roomPins().count(c.id)&&parent!=(here==dest)){valid=false;break;}
            caps.at(here).adjust(w.aura.at(c.id),-1);
            if(parent){caps.at(dest).adjust(w.aura.at(c.id),1);position[c.id]=dest;}
            else spill.push_back(c.id);
        }
        if(!valid||!nurseryOK(caps.at(dest),disease,remains))continue;
        std::sort(spill.begin(),spill.end(),[&](Id a,Id b){
            auto x=w.aura.at(a).comfort,y=w.aura.at(b).comfort;
            return x!=y?x>y:a<b;
        });
        for(auto id:spill){
            double cost=1e100;std::string pick;
            for(auto& [key,cap]:caps)if(key!=dest){
                auto next=cap;next.adjust(w.aura.at(id),1);
                if(!compatible(next,plan.cats.at(id).preserveDisease))continue;
                double v=100*(next.stress()-cap.stress())+next.count-.4*std::min(5.,next.net())-2*(next.sum.suppress>0);
                if(v<cost){cost=v;pick=key;}
            }
            if(pick.empty()){valid=false;break;}
            caps.at(pick).adjust(w.aura.at(id),1);position[id]=pick;
        }
        if(!valid)continue;
        for(auto& [id,key]:position){
            if(key==dest||cfg.roomPins().count(id)||plan.cats.at(id).dead||caps.at(key).net()>=0)continue;
            auto reduced=caps.at(key);reduced.adjust(w.aura.at(id),-1);
            double gain=.01;std::string pick;
            for(auto& [to,cap]:caps)if(to!=key&&to!=dest){
                auto plus=cap;plus.adjust(w.aura.at(id),1);
                if(!compatible(plus,plan.cats.at(id).preserveDisease))continue;
                double g=caps.at(key).stress()+cap.stress()-reduced.stress()-plus.stress();
                if(g>gain){gain=g;pick=to;}
            }
            if(!pick.empty()){
                caps.at(key)=reduced;caps.at(pick).adjust(w.aura.at(id),1);key=pick;
            }
        }
        int moves=0;
        for(auto& c:s.cats)if(position.count(c.id)&&position.at(c.id)!=c.location_key)++moves;
        auto& n=caps.at(dest);
        // The second nursery is optional. Compare *every* legal room before
        // giving up. Fixed effects include the auras after moving the cats.
        if(reserveBeds){
            if(n.sum.stim<0)continue;
            std::set<std::string> preserve;
            for(auto& [id,key]:position)if(plan.cats.at(id).preserveDisease)preserve.insert(key);
            int spare=0;
            for(auto& [key,cap]:caps)if(key!=dest)
                spare+=roomPlaces(cap,preserve.count(key))-cap.count;
            if(spare<reserveBeds){
                int gap=reserveBeds-spare;
                if(!plan.parallelGap||gap<plan.parallelGap)plan.parallelGap=gap;
                continue;
            }
        }
        double harm=burden(caps);
        double score=(harm<=initial+.001?1e8:0)+std::min(32.,n.sum.stim)*2+std::min(5.,n.net())*2+
            std::min(5.,n.sum.health)-.25*moves-100*harm;
        if(score<=best)continue;
        best=score;plan.projected=caps;plan.nursery=dest;plan.shifts=moves;
        for(auto& [id,where]:position)plan.cats.at(id).target=where;
        plan.safe=harm<=initial+.001;
    }
    if(!fallback)return;
    // Retain established live-only nurseries. A room with a dead occupant
    // is a recovery option only when the ordinary primary layout failed.
    if(!plan.safe&&plan.remains&&!reserveBeds){
        auto rescue=plan;
        rescue.nursery.clear();
        allocate(s,w,cfg,rescue,0,false,true);
        if(rescue.safe){plan=std::move(rescue);return;}
    }
    if(!plan.safe&&relieve(s,w,cfg,plan))return;
    if(plan.nursery.empty()&&!cfg.uses.empty())plan.problem="指定用途下没有可用的独立繁育房，请在布置页检查用途、禁繁、拥挤和锁定";
    else if(plan.nursery.empty())plan.problem="无法安全独立安置双亲，请检查禁繁、拥挤、锁定和房间属性";
    else if(!plan.safe)plan.problem="预计会加重全屋拥挤或伤害风险，仅显示建议";
}
// In two rooms the last bed may be next to the parents. Do not push a
// ninth cat downstairs just to maintain isolation. Limit this fallback
// to one extra resident and require BOTH rooms to be safe after moving.
inline void shareLastBed(const RoomSnapshot& s,const World& w,const Options& cfg,Today& a){
    if(w.rooms.size()!=2||a.nursery.empty()||a.relief||!a.complete||!w.effects||roomUse(cfg.uses,a.nursery)==RoomUse::Main||
       !w.resources||w.food<a.housed||!a.pair.a||!a.pair.b||!a.secondary.empty()||
       worstShortfall(a.projected)<=0||worstShortfall(a.projected)>1)return;
    auto pairRoom=a.nursery;
    auto other=w.rooms.begin()->first;
    if(other==pairRoom)other=w.rooms.rbegin()->first;
    if(a.projected.at(pairRoom).count!=2||a.projected.at(other).net()>=0)return;
    Id pick=0;
    std::tuple<bool,bool,int,Id> best{};
    std::map<std::string,Capacity> result;
    for(auto& c:s.cats){
        auto& v=a.cats.at(c.id);
        if(v.target!=other||v.dead||cfg.roomPins().count(c.id)||!w.aura.count(c.id)||
           c.id==a.pair.a||c.id==a.pair.b)continue;
        auto caps=a.projected;
        auto& n=caps.at(pairRoom);auto& rest=caps.at(other);
        rest.adjust(w.aura.at(c.id),-1);n.adjust(w.aura.at(c.id),1);
        if(n.sum.suppress!=0||!compatible(n,true)||!compatible(rest,true)||n.net()<0||rest.net()<0)continue;
        int shifts=a.shifts+(c.location_key==pairRoom?-1:1);
        // When already comfortable, never rearrange cats for a mixed pairing.
        if(shifts&&worstShortfall(w.rooms)<=0)continue;
        auto score=std::make_tuple(c.details.age>1,v.reserve,shifts,c.id);
        if(!pick||score<best){pick=c.id;best=score;result=std::move(caps);}
    }
    if(!pick)return;
    a.cats.at(pick).target=pairRoom;a.projected=std::move(result);
    a.shifts=std::get<2>(best);a.safe=a.relief=true;a.nursery.clear();
    a.problem="临时混住，双亲房多住一只，可能干扰配对。另一间补 1 点舒适后可重算隔离方案。";
}
// The second pair may use only the capacity remaining after the main pair.
// Reuse the same native room projection without allowing spill into the first nursery.
inline void secondNursery(const RoomSnapshot& s,const World& w,const Options& cfg,Today& plan){
    if(!cfg.parallel||!plan.safe||plan.relief||plan.nursery.empty()||w.rooms.size()<3||
       !plan.backup.a||plan.backup.cover<7||!w.resources||w.food<plan.housed+4||
       !w.defenseKnown||w.defense()||burden(plan.projected)>.001)return;
    auto left=s;auto free=w;
    free.rooms=plan.projected;free.rooms.erase(plan.nursery);
    for(auto& c:left.cats)c.location_key=plan.cats.at(c.id).target;
    left.cats.erase(std::remove_if(left.cats.begin(),left.cats.end(),[&](auto& c){
        return c.location_key==plan.nursery;
    }),left.cats.end());
    Today alternate;alternate.cats=plan.cats;alternate.pair=plan.backup;
    allocate(left,free,cfg,alternate,2+returnCount(s,w),false);
    if(!alternate.safe||alternate.relief||alternate.nursery.empty()||burden(alternate.projected)>.001||
       alternate.projected.at(alternate.nursery).sum.stim<0){
        plan.parallelGap=alternate.parallelGap;
        if(!plan.parallelGap){
            int occupied=0,negative=0,noBreed=0,other=0;
            for(auto& [key,cap]:free.rooms){
                if(!allowNursery(cfg.uses,key,true))continue;
                bool blocked=false;
                for(auto& c:left.cats)if(c.location_key==key&&c.id!=plan.backup.a&&c.id!=plan.backup.b&&
                    (cfg.roomPins().count(c.id)||plan.cats.at(c.id).dead)){blocked=true;break;}
                if(blocked)++occupied;
                else if(cap.sum.suppress!=0)++noBreed;
                else if(cap.sum.stim<0)++negative;
                else ++other;
            }
            plan.parallelNote=cfg.uses.empty()?"副房试排未通过。主房以外按当前状态统计":
                "副房试排未通过。按指定用途可尝试 "+std::to_string(occupied+noBreed+negative+other)+" 间";
            if(occupied)plan.parallelNote+="，锁定或死亡占位 "+std::to_string(occupied)+" 间";
            if(noBreed)plan.parallelNote+="，禁繁 "+std::to_string(noBreed)+" 间";
            if(negative)plan.parallelNote+="，负刺激 "+std::to_string(negative)+" 间";
            if(other)plan.parallelNote+="，其余 "+std::to_string(other)+" 间也未能安全安置";
            plan.parallelNote+="。";
        }
        return;
    }
    for(auto& [id,v]:alternate.cats)plan.cats.at(id).target=v.target;
    plan.secondary=alternate.nursery;
    for(auto& [key,cap]:alternate.projected)plan.projected.at(key)=cap;
    plan.shifts=0;
    for(auto& c:s.cats)if(plan.cats.at(c.id).target!=c.location_key)++plan.shifts;
}
// The best single nursery can be the only room where the backup fits.
// Re-run the same two projections for the other possible main rooms. Never
// change the two pairs, relax a pin, or assume a room can hold both pairs.
inline void retryDual(const RoomSnapshot& s,const World& w,const Options& cfg,Today& plan){
    if(!plan.secondary.empty()||plan.nursery.empty()||(!plan.parallelGap&&plan.parallelNote.empty())||
       assigned(cfg.uses,RoomUse::Main)||!plan.safe||plan.relief)return;
    auto& original=plan.projected.at(plan.nursery);
    auto acceptance=[](const Pair& p,const Capacity& room){
        return p.measured()?p.attempts(room.net()):room.net();
    };
    const auto mainRate=acceptance(plan.pair,original);
    // Preserve stimulation for unfinished sevens and active inheritance goals.
    bool needStim=plan.pair.fixed<7||!plan.priority.empty();
    Today best;
    std::tuple<double,double,double,int> high{};
    for(auto& [key,room]:w.rooms){
        if(key==plan.nursery||!allowNursery(cfg.uses,key))continue;
        auto pin=cfg;pin.uses[key]=RoomUse::Main;
        Today alt;alt.cats=plan.cats;alt.pair=plan.pair;alt.backup=plan.backup;alt.housed=plan.housed;
        for(auto& c:s.cats)alt.cats.at(c.id).target=c.location_key;
        allocate(s,w,pin,alt,0,false);
        if(!alt.safe||alt.nursery!=key)continue;
        auto& main=alt.projected.at(key);
        auto rate=acceptance(alt.pair,main);
        // A second pair already requires non-negative stimulation. Moving
        // the main pair into a negative room to bypass that gate leads to
        // repeated swaps as parallel breeding is suspended and resumed.
        if(main.sum.stim<0||rate<mainRate||(needStim&&main.sum.stim<original.sum.stim))continue;
        secondNursery(s,w,pin,alt);
        if(alt.secondary.empty())continue;
        bool healthy=true;
        for(auto& [id,v]:alt.cats)if(!v.dead&&home(v.target)&&
            !compatible(alt.projected.at(v.target),v.preserveDisease)){healthy=false;break;}
        if(!healthy)continue;
        auto& other=alt.projected.at(alt.secondary);
        auto score=std::make_tuple(rate,acceptance(alt.backup,other),other.sum.stim,-alt.shifts);
        if(best.secondary.empty()||score>high){high=score;best=std::move(alt);}
    }
    if(best.secondary.empty())return;
    plan.nursery=std::move(best.nursery);plan.secondary=std::move(best.secondary);
    plan.projected=std::move(best.projected);plan.cats=std::move(best.cats);plan.shifts=best.shifts;
    plan.parallelNote.clear();plan.parallelGap=0;plan.alternateLayout=true;
}
