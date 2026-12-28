// Two independent fair parent choices per locus. Exact numerator over 4^7
// for a single child, then a single grandchild, at zero stimulation.
inline int neutralTwoStep(int x,int y,int z){
    if((x|y|z)!=127)return 0;
    int value=1;
    for(int bit=1;bit<128;bit<<=1)
        value*=int(bool(x&bit))+int(bool(y&bit))+2*int(bool(z&bit));
    return value;
}
inline void twoStep(Today& plan,const std::vector<Pair>& pairs,const std::vector<const Cat*>& adults,
                    const Profiles& profiles,const Options& cfg,Kinship& kin){
    if(!plan.pair.a||plan.pair.cover==7||plan.missing||!plan.priority.empty())return;
    std::map<Id,int> masks;
    std::map<int,std::vector<Id>> byMask;
    for(auto c:adults){
        auto& g=profiles.at(c->id);
        int mask=masks[c->id]=sevenMask(*c);
        if(mask&&!cfg.roomPins().count(c->id)&&!(g.lover>=0&&g.affection>=1))byMask[mask].push_back(c->id);
    }
    // The future parent must supply at least one locus missing from the
    // entire first pair. It can never be either member of that pair.
    std::tuple<int,int,int,int,double,double,double,Id,Id,Id> best;
    for(auto& pair:pairs){
        int x=masks.at(pair.a),y=masks.at(pair.b);
        for(auto& [z,ids]:byMask){
            int product=neutralTwoStep(x,y,z);
            if(!product||product<plan.throughTwo)continue;
            for(auto id:ids){
                auto risk=[&](Id a,Id b){double f=kin.estimate(a,b);return f>=0?f:1.;};
                int old=profiles.at(id).aging==2;
                double cross=.5*(risk(pair.a,id)+risk(pair.b,id));
                auto rank=std::make_tuple(-product,old,-pair.cover,-pair.fixed,cross,risk(pair.a,pair.b),
                                          -pair.litter,pair.a,pair.b,id);
                if(plan.nextMate&&rank>=best)continue;
                best=rank;plan.nextMate=id;plan.throughTwo=product;
                plan.neededFromChild=127^z;plan.pair=pair;
            }
        }
    }
    if(plan.nextMate){
        auto& v=plan.cats.at(plan.nextMate);
        if(v.role.empty()||v.role=="唯一单项 7")v.role="下代补项";
    }
}
// Per chosen pair, not per night. A one-sided 7 must win its draw.
inline double fullYield(const Pair& p,const Capacity& cap){
    if(!p.measured()||p.cover!=7||cap.sum.suppress>.99||cap.net()<=-10)return 0;
    double b=cap.sum.stim/100.,pick=(1.+std::max(0.,b))/(2.+std::abs(b));
    return p.attempts(cap.net())*p.litter*std::pow(pick,7-p.fixed);
}

// In the two-room trial do not dilute the first productive skill match.
// If a match stalls, or another carrier is already breedable, allow a
// second line beside it without displacing either selected parent.
inline bool expansionWindow(const Options& cfg,const Today& plan){
    if(!cfg.grow||!cfg.parallel||cfg.autoTeam||!cfg.uses.empty()||
       !plan.companion.empty()||!plan.secondGoal.empty()||plan.stable)return false;
    if(plan.priority.empty())return true;
    auto it=plan.lines.find(plan.priority);
    return cfg.skillFallback&&cfg.mateSkill.empty()&&plan.priority==cfg.focus&&
        (cfg.focus.rfind("P/",0)==0||cfg.focus.rfind("A/",0)==0)&&
        plan.pair.carriers&&it!=plan.lines.end()&&
        (it->second.partners.size()>=2||plan.dry>=3);
}

// Keep the primary and a second independent pair together when there is
// only one open room. Check every cross, since the engine picks the mates.
inline bool growHouse(const RoomSnapshot& s,const World& w,const Options& cfg,
                      Kinship& kin,Today& a){
    if(!expansionWindow(cfg,a)||w.rooms.size()!=2||
       !a.safe||!a.complete||a.relief||a.nursery.empty()||!a.secondary.empty()||
       a.explorer||!a.backup.a||
       !w.resources||w.food<a.housed+4||!w.defenseKnown||w.defense()||a.remains||
       !a.pair.measured()||!a.backup.measured())return false;
    auto dest=a.nursery;
    auto caps=a.projected;
    auto& main=caps.at(dest);
    if(main.count!=2||main.sum.suppress>.99)return false;
    // Preserve a productive, seven-covering pair. For a stalled or very
    // unlikely match, allow a second pair to refresh the breeding stock.
    if(a.pair.cover==7&&a.pair.attempts(main.net())>=.02&&a.dry<3)return false;
    std::set<Id> pool{a.pair.a,a.pair.b,a.backup.a,a.backup.b};
    if(pool.size()!=4||pool.count(a.nextMate))return false;
    for(auto id:pool){
        if(cfg.roomPins().count(id)||!a.cats.count(id)||a.cats.at(id).dead||!w.aura.count(id))return false;
        for(auto other:pool)if(id<other){
            double f=kin.estimate(id,other);
            if(f<0||f>=.125)return false;
        }
    }
    for(auto id:{a.backup.a,a.backup.b}){
        auto& src=a.cats.at(id).target;
        if(src==dest||!caps.count(src)||caps.at(src).sum.suppress<=.99)return false;
        caps.at(src).adjust(w.aura.at(id),-1);
        main.adjust(w.aura.at(id),1);
    }
    int free=0;
    for(auto& [key,cap]:caps){
        if(cap.count<0||!compatible(cap,true)||cap.net()<0)return false;
        free+=roomPlaces(cap,true)-cap.count;
    }
    if(main.net()<2||main.sum.suppress>.99||a.backup.attempts(main.net())<.05||
       free<4+returnCount(s,w))return false;
    for(auto id:{a.backup.a,a.backup.b})a.cats.at(id).target=dest;
    a.shifts=0;
    for(auto& c:s.cats)if(a.cats.at(c.id).target!=c.location_key)++a.shifts;
    a.projected=std::move(caps);
    a.stage="两组扩群";a.problem="两组同房，按实际出生家谱核对亲本";
    a.groupRoom=dest;a.nursery.clear();a.relief=true;
    return true;
}

// A full suppressed room cannot take all non-parents. Rebuild the open
// room every morning, especially when yesterday's kittens become eligible.
inline bool shareNursery(const RoomSnapshot& s,const Profiles& profiles,const World& w,
                         const Options& cfg,Kinship& kin,Today& a){
    if(!cfg.grow||cfg.autoTeam||!cfg.uses.empty()||!cfg.roomPins().empty()||a.remains||
       !a.complete||a.explorer||!a.pair.a||a.pair.kin||!a.pair.measured()||
       !w.effects||w.rooms.size()!=2||!w.resources||w.food<a.housed||
       !w.defenseKnown||w.defense()||returnCount(s,w))return false;
    std::string open,rest;
    for(auto& [key,r]:w.rooms){
        if(r.sum.suppress==0)open=key;
        if(r.sum.suppress>=1)rest=key;
    }
    if(open.empty()||rest.empty())return false;
    auto caps=w.rooms;
    auto& n=caps.at(open);auto& floor=caps.at(rest);
    std::vector<const Cat*> occupants,others;
    for(auto& c:s.cats)if(home(c.location_key)){
        if(!caps.count(c.location_key)||!w.aura.count(c.id)||!profiles.count(c.id)||
           !profiles.at(c.id).complete||!c.active||c.record_only||!c.details.valid||
           profiles.at(c.id).dead||!a.cats.count(c.id))return false;
        auto& aura=w.aura.at(c.id);
        bool parent=c.id==a.pair.a||c.id==a.pair.b;
        (parent?occupants:others).push_back(&c);
        caps.at(c.location_key).adjust(aura,-1);
        caps.at(parent?open:rest).adjust(aura,1);
    }
    if(occupants.size()!=2||n.count!=2||int(others.size())!=floor.count||
       floor.net()>=0||!nurseryOK(n,true))return false;
    // Prefer kittens or ineligible residents. For each additional adult
    // inspect all possible crosses, never just the recommended pair.
    while(floor.net()<0){
        const Cat* chosen=nullptr;
        std::tuple<int,int,int,Id> best{};
        for(auto c:others){
            if(std::find(occupants.begin(),occupants.end(),c)!=occupants.end())continue;
            auto& g=profiles.at(c->id);
            auto side=floor,top=n;
            side.adjust(w.aura.at(c->id),-1);top.adjust(w.aura.at(c->id),1);
            if(side.net()<=floor.net()||side.sum.suppress<1||top.sum.suppress!=0||
               !compatible(top,true)||top.net()<0)continue;
            bool ok=true;int crosses=0;
            if(eligible(*c,g))for(auto other:occupants){
                auto& mate=profiles.at(other->id);
                if(!eligible(*other,mate)||!matchesPair(*c,g,*other,mate))continue;
                auto f=kin.estimate(c->id,other->id);
                if(closeKin(*c,*other)||f<0||f>=.125||
                   mateWeight(*c,g,*other,mate)<0||mateWeight(*other,mate,*c,g)<0){ok=false;break;}
                ++crosses;
            }
            auto score=std::make_tuple(crosses,int(c->location_key!=open),int(c->details.age>1),c->id);
            if(ok&&(!chosen||score<best)){chosen=c;best=score;}
        }
        if(!chosen)return false;
        occupants.push_back(chosen);
        floor.adjust(w.aura.at(chosen->id),-1);n.adjust(w.aura.at(chosen->id),1);
    }
    if(!compatible(floor,true)||!compatible(n,true)||n.net()<0||floor.net()<0||
       n.count+floor.count!=a.housed||n.sum.suppress!=0||floor.sum.suppress<1)return false;
    a.shifts=0;
    for(auto& c:s.cats)if(home(c.location_key)){
        auto& to=a.cats.at(c.id).target;
        to=std::find(occupants.begin(),occupants.end(),&c)!=occupants.end()?open:rest;
        a.shifts+=to!=c.location_key;
    }
    a.projected=std::move(caps);a.safe=a.relief=true;
    a.groupRoom=open;a.nursery.clear();a.secondary.clear();
    a.stage="满房分流";a.problem="禁繁房已满，按今日年龄逐对检查开放房，明早重新分配";
    return true;
}

// D295 expansion: an isolated pair occupied two of four available beds,
// while both neighbouring rooms were still far over capacity. Work from
// the proposed layout, so we can relieve both neighbours in the same batch.
inline bool shareOverflow(const RoomSnapshot& s,const World& w,const Options& cfg,Today& a){
    if(!cfg.rush||!cfg.uses.empty()||!a.safe||!a.complete||a.explorer||a.remains||a.holdBox||
       a.nursery.empty()||!a.secondary.empty()||!a.nests.empty()||a.successor||
       !w.effects||!w.resources||w.food<a.housed||w.defense()||!w.defenseKnown||
       !a.projected.count(a.nursery)||worstShortfall(a.projected)<=0||
       (a.projected.size()<3&&worstShortfall(a.projected)<4))return false;
    auto& nest=a.projected.at(a.nursery);
    if(!nurseryOK(nest,true))return false;
    bool changed=false;
    for(int step=0;step<64;++step){
        double gain=.001;Id id=0;
        for(auto& c:s.cats)if(home(c.location_key)&&w.aura.count(c.id)&&a.cats.count(c.id)){
            auto& v=a.cats.at(c.id);
            if(!c.active||c.record_only||v.reserve||v.dead||cfg.roomPins().count(c.id)||
               c.id==a.pair.a||c.id==a.pair.b||c.id==a.backup.a||c.id==a.backup.b||
               !a.projected.count(v.target)||v.target==a.nursery)continue;
            const auto& src=a.projected.at(v.target);
            if(src.net()>=0)continue;
            auto left=src,right=nest;
            left.adjust(w.aura.at(c.id),-1);right.adjust(w.aura.at(c.id),1);
            if(!compatible(right,true)||right.sum.suppress!=0||right.net()<0||
               left.net()<=src.net()||left.sum.health<src.sum.health||left.sum.risk>src.sum.risk||
               left.sum.evolution>src.sum.evolution||left.sum.suppress!=src.sum.suppress)continue;
            double benefit=src.stress()-left.stress();
            if(benefit>gain){id=c.id;gain=benefit;}
        }
        if(!id)break;
        auto& target=a.cats.at(id).target;
        a.projected.at(target).adjust(w.aura.at(id),-1);
        nest.adjust(w.aura.at(id),1);target=a.nursery;changed=true;
    }
    if(!changed)return false;
    a.shifts=0;
    for(auto& c:s.cats)if(home(c.location_key)&&a.cats.at(c.id).target!=c.location_key)++a.shifts;
    a.groupRoom=a.nursery;a.nursery.clear();a.relief=true;
    a.stage="拥挤分流";
    a.problem="先用新增空位分流，亲本混住。请送走冗余猫或增加舒适，复核后再过夜。";
    return true;
}
