// Rebuild a minimal breeding roster on the actual post-action snapshot.
// A returned ID is a candidate for ONE action only. No saved queue.
namespace mewkit_surplus {
using namespace mewkit;
// A single requested skill can spread to most of a household. Drop
// only the extra protection for an adult whose active matches are
// covered by two stronger relatives. Other protections still apply.
inline bool duplicateSkill(const Cat& c,const Profiles& g,const CatIndex& index,
                           const Options& cfg,const GoalLine& line,const std::string& key){
    const auto& v=g.at(c.id);
    if((key.rfind("A/",0)&&key.rfind("P/",0))||key=="P/SKILLSHARE"||
       !v.skills.count(key)||!knownOrigin(c)||!c.parents.ids[0]||v.lover>=0||
       !eligible(c,v)||!line.partners.count(c.id)||line.partners.size()<3)return false;
    std::set<Id> covered;
    int n=0;bool comparable=false;
    for(auto& [id,mates]:line.partners){
        if(id==c.id||cfg.locked.count(id)||!index.count(id)||mates.empty())continue;
        const auto& other=*index.at(id);const auto& u=g.at(id);
        if(other.details.sex!=c.details.sex||!knownOrigin(other)||!closeKin(c,other)||
           !eligible(other,u)||u.aging==2||!u.skills.count(key)||u.skills.at(key)<v.skills.at(key)||
           sevenMask(other)==sevenMask(c)||(sevenMask(c)&~sevenMask(other))||
           birthDefects(u)>birthDefects(v))continue;
        bool available=false;
        for(auto mate:mates)if(mate!=c.id&&!cfg.locked.count(mate)&&index.count(mate)){
            const auto& partner=*index.at(mate);const auto& w=g.at(mate);
            if(!eligible(partner,w)||!matchesPair(other,u,partner,w)||
               mateWeight(other,u,partner,w)<=0||mateWeight(partner,w,other,u)<=0)continue;
            available=true;covered.insert(mate);
        }
        if(available){++n;comparable|=skillPriority(u,key)>=skillPriority(v,key);}
    }
    const auto& prior=line.partners.at(c.id);
    if(n<2||!comparable||prior.empty()||!std::includes(covered.begin(),covered.end(),prior.begin(),prior.end()))return false;
    if(line.separate){
        auto remaining=line.partners;remaining.erase(c.id);
        for(auto it=remaining.begin();it!=remaining.end();){
            it->second.erase(c.id);
            if(it->second.empty())it=remaining.erase(it);else ++it;
        }
        if(!twoSources(remaining,index))return false;
    }
    return true;
}

// D18: an unrequested preview occupied the last bed while the only
// LCK 7 remained outside. Re-run the actual admission planner without
// that zero-seven cat. The real admission still needs a new snapshot.
inline bool opensMissingSeat(const RoomSnapshot& s,const Profiles& g,const World& w,
                             const Options& cfg,const Today& a,const Cat& c,
                             const std::set<std::string>& goals){
    if(!cfg.autoAdmit||cfg.admitDay==s.game_day||a.incoming||!a.safe||!a.complete||
       a.remains||a.holdBox||a.explorer||!cfg.uses.empty()||w.rooms.size()<2||
       !w.rooms.count(c.location_key)||!w.aura.count(c.id)||returnCount(s,w)||
       (!w.visitorId&&w.outside.empty()))return false;
    int covered=0;
    for(auto& v:s.cats)if(home(v.location_key))covered|=sevenMask(v);
    if(covered==127)return false;
    auto roster=s;
    auto& cats=roster.cats;
    cats.erase(std::remove_if(cats.begin(),cats.end(),[&](auto& v){return v.id==c.id;}),cats.end());
    if(cats.size()+1!=s.cats.size())return false;
    auto site=w;
    site.rooms.at(c.location_key).adjust(w.aura.at(c.id),-1);
    site.canBox.erase(c.id);site.canGive.erase(c.id);site.aura.erase(c.id);
    auto after=planHouse(roster,g,site,cfg,goals);
    auto guest=visitor(roster,after.incoming);
#ifndef MK_PANEL_TEST
    if(lab::staged)Log("MK_SEAT preview="+std::to_string(c.id)+" incoming="+std::to_string(after.incoming)+
        " safe="+std::to_string(after.safe)+" entry="+after.entry+" reason="+after.entryReason);
#endif
    return guest&&(sevenMask(*guest)&~covered)&&after.complete&&after.safe&&
        after.housed+1==a.housed&&after.pair.a&&(!a.backup.a||after.backup.a)&&
        !after.entry.empty();
}
// A predicted squad is also shown when the user never asked to prepare
// one. Do not reserve a zero-seven preview seat at the expense of housing
// when four other actual adult fighters are available. A selected mission,
// an active team or any upcoming defense still protects the whole squad.
inline bool sparePreview(const RoomSnapshot& s,const Profiles& g,const World& w,
                         const Options& cfg,const Today& a,const Cat& c,int places,
                         const std::set<std::string>& goals={}){
    if(!cfg.rush||cfg.autoTeam||!cfg.outgoing.empty()||!cfg.quest.empty()||cfg.fieldGraduate||
       !w.defenseKnown||!w.boss.empty()||a.tomorrow.due||a.mission.selected||a.housed<places||
       places<4||!home(c.location_key)||genetic7(c)!=0||!w.canBox.count(c.id)||
       !a.cats.count(c.id)||a.cats.at(c.id).role!="出征候选"||cfg.locked.count(c.id))return false;
    int fighters=0;
    for(auto& other:s.cats){
        if(other.id==c.id||!home(other.location_key)||!other.active||other.record_only||
           !other.details.valid||other.details.age<=1||cfg.locked.count(other.id)||
           !w.canBox.count(other.id)||!g.count(other.id)||!g.at(other.id).complete||g.at(other.id).dead)
            continue;
        if(++fighters>=4)return a.housed>places||opensMissingSeat(s,g,w,cfg,a,c,goals);
    }
    return false;
}
// D76-80: count the two planned couples once. Keep a route to each
// distinct six-stat combination and protect a future seven-stat cross
// before limiting the optional reserves. Never count locked parents.
inline bool rushReserve(const std::vector<Pair>& choices,const CatIndex& index,
                        const Profiles& g,const Options& cfg,const Today& a,int best,
                        std::set<Id>& keep){
    if(!a.safe||best<4||best>5||a.nursery.empty()||a.secondary.empty()||
       a.nursery==a.secondary||std::set<Id>{a.pair.a,a.pair.b,a.backup.a,a.backup.b}.size()!=4)
        return false;
    auto usable=[&](const Pair& p){
        return index.count(p.a)&&index.count(p.b)&&!cfg.locked.count(p.a)&&
            !cfg.locked.count(p.b)&&p.measured()&&p.attempts(0)>0&&p.litter>0;
    };
    int combined=0,peak=0;
    std::set<int> routes;
    for(auto& plan:{a.pair,a.backup}){
        auto it=std::find_if(choices.begin(),choices.end(),[&](const Pair& p){
            return p.a==plan.a&&p.b==plan.b&&usable(p)&&p.cover>best;
        });
        if(it==choices.end())return false;
        auto& room=plan.a==a.pair.a?a.nursery:a.secondary;
        if(a.cats.at(plan.a).target!=room||a.cats.at(plan.b).target!=room)return false;
        int mask=sevenMask(*index.at(plan.a))|sevenMask(*index.at(plan.b));
        combined|=mask;peak=std::max(peak,it->cover);
        if(it->cover==6)routes.insert(mask);
    }
    if(combined!=127||peak!=6)return false;
    std::map<int,Pair> extra;
    for(auto& p:choices)if(p.cover>=6&&usable(p)){
        if(p.cover==7)return false;
        int mask=sevenMask(*index.at(p.a))|sevenMask(*index.at(p.b));
        if(routes.count(mask))continue;
        auto& current=extra[mask];
        auto score=[](const Pair& v){return std::make_pair(v.fixed,v.attempts(0)*v.litter);};
        if(!current.a||score(p)>score(current))current=p;
    }
    for(auto& [mask,p]:extra){keep.insert(p.a);keep.insert(p.b);}
    // D81: #212 and #213 were the only LCK sources. Keeping the best
    // six-stat route alone left no fallback for that locus. Count distinct
    // contributors across usable improving pairs, not their mate counts.
    std::array<std::set<Id>,7> scarce;
    for(auto& p:choices)if(p.cover>best&&usable(p)){
        for(auto id:{p.a,p.b}){
            auto& c=*index.at(id);
            if(genetic7(c)<best-1||g.at(id).aging==2)continue;
            int added=sevenMask(c)&~sevenMask(*index.at(id==p.a?p.b:p.a));
            for(int bit=0;bit<7;++bit)if(added&(1<<bit))scarce[bit].insert(id);
        }
    }
    for(auto& ids:scarce)if(ids.size()<=2)keep.insert(ids.begin(),ids.end());
    // An age-one kitten cannot appear in choices yet.
    for(auto& [id,c]:index)if(c->details.age==1&&!cfg.locked.count(id)){
        auto& v=g.at(id);
        if(v.banned||v.has("D/EternalYouth")||!(v.fertility>0&&v.libido>0))continue;
        for(auto& [mate,d]:index){
            if(cfg.locked.count(mate)||(sevenMask(*c)|sevenMask(*d))!=127)continue;
            auto& u=g.at(mate);
            if((d->details.age==1||eligible(*d,u))&&matchesPair(*c,v,*d,u)){
                keep.insert(id);keep.insert(mate);break;
            }
        }
    }
    return true;
}
inline std::vector<Id> candidates(const RoomSnapshot& s,const Profiles& g,const World& w,
                                 const Options& cfg,const Today& a,const std::set<std::string>& goals){
#ifdef MK_PLAYER
    if(cfg.minRoster>0&&a.housed<=cfg.minRoster)return {};
#endif
    if(!cfg.autoCull||!s.valid||!s.in_house||s.suspended||!a.complete||a.remains||
       (a.holdBox&&(cfg.autoTeam||!cfg.rush||!a.safe||!cfg.quest.empty()||returnCount(s,w)>0))||
       !w.resources||!w.effects||!w.defenseKnown||w.defense()||pipeOccupant(s)||
       !a.pair.a||!a.pair.b||a.housed<3)return {};
    std::set<Id> keep=cfg.locked;
    for(auto i:{a.pair.a,a.pair.b,a.backup.a,a.backup.b,a.nextMate,a.explorer,a.graduate,a.successor})keep.insert(i);
#ifdef MK_BETA_PURE
    if(!a.pure)
#endif
    for(auto& group:{a.guard,a.homeSupport,a.nextYoung})keep.insert(group.begin(),group.end());
    if(!w.boss.empty()&&w.countdown==1){
        if(!a.tomorrow.checked)return {};
        keep.insert(a.tomorrow.team.begin(),a.tomorrow.team.end());
    }
    for(auto& [id,bits]:a.essential)keep.insert(id);
    std::vector<const Cat*> living;
    std::map<Id,const Cat*> index;
    int best=0,places=0;
    for(auto& [key,cap]:w.rooms)places+=roomPlaces(cap,false);
    std::set<std::string> watched=goals;
    if(!cfg.focus.empty())watched.insert(cfg.focus);
    if(!cfg.mateSkill.empty())watched.insert(cfg.mateSkill);
#ifdef MK_BETA_PURE
    // An automatic watch is informational until the first full seven.
    if(a.pure&&cfg.autoRooms&&cfg.focus.empty()&&a.purePart.empty()&&
       watched.size()==1&&watched.begin()->rfind("M/",0)==0)watched.clear();
#endif
    for(auto& [key,line]:a.lines)if(line.partners.size()==1){
#ifdef MK_BETA_PURE
        if(a.pure&&watched.empty()&&key.rfind("M/",0)==0)continue;
#endif
        auto& mates=line.partners.begin()->second;
        if(mates.size()==1)keep.insert(*mates.begin());
    }
    int stationary=0;
    for(auto& c:s.cats)if(home(c.location_key)){
#ifdef MK_PX_LIVE
        if(a.pureKeep.count(c.id)&&px::unreadable(c,g)){++stationary;continue;}
#endif
        if(!c.active||c.record_only||!c.details.valid||!g.count(c.id)||!a.cats.count(c.id)||
           !w.aura.count(c.id)||!w.rooms.count(c.location_key)||!index.emplace(c.id,&c).second)return {};
        auto& v=g.at(c.id);
        if(!v.complete||v.dead||!v.seed||v.seed==UINT64_MAX)return {};
#ifdef MK_PX_LIVE
        // The live planner and the final offer share one departure check.
        if(branch_policy::fixedResident(c,v,w,cfg))keep.insert(c.id);
#else
#ifdef MK_BETA_PURE
        if(a.pure){
            if(branch_policy::fixedResident(c,v,w,cfg)||(cfg.admitted(s.game_day,c.id)))
                keep.insert(c.id);
        }else
#endif
        if(!c.parents.valid||!v.gearKnown||!v.worn.empty()||v.banned||v.has("D/EternalYouth")||
           !v.gains.empty()||(!c.parents.ids[0]&&!c.parents.ids[1]&&(!v.founderMetadata||specialVisitor(c,v)))||
           (cfg.admitted(s.game_day,c.id))||a.cats.at(c.id).role=="并行亲本")
            keep.insert(c.id);
        auto cap=w.rooms.at(c.location_key);
        cap.adjust(w.aura.at(c.id),-1);
#ifdef MK_BETA_PURE
        if(cfg.labParts&&a.pure&&c.location_key==a.sampleRoom&&
           cap.sum.evolution==w.rooms.at(c.location_key).sum.evolution)cap.sum.evolution=0;
#endif
        if(cap.count&&(!compatible(cap,true)||cap.net()<w.rooms.at(c.location_key).net()))keep.insert(c.id);
#endif
        living.push_back(&c);best=std::max(best,genetic7(c));
    }
    if(int(living.size())+stationary!=a.housed)return {};
    for(auto id:a.team){
#ifdef MK_BETA_PURE
        if(a.pure&&!cfg.autoTeam&&!cfg.fieldGraduate&&cfg.quest.empty())continue;
#endif
        bool spare=index.count(id)&&sparePreview(s,g,w,cfg,a,*index.at(id),places,goals);
#ifndef MK_PANEL_TEST
        if(lab::staged&&a.housed==places&&w.visitorId&&index.count(id)&&!genetic7(*index.at(id)))
            Log("MK_SEAT candidate="+std::to_string(id)+" role="+a.cats.at(id).role+
                " protected="+std::to_string(keep.count(id))+" spare="+std::to_string(spare)+
                " visitor="+std::to_string(w.visitorId)+" status="+a.entryReason);
#endif
        if(!spare)keep.insert(id);
    }
    for(auto& key:watched)for(auto c:living)if(g.at(c->id).has(key)){
#ifdef MK_BETA_PURE
        if(a.pure&&cfg.autoRooms&&watched.size()==1&&a.purePart==key&&
           a.partBackups&&!a.pureKeep.count(c->id))continue;
#endif
        if(cfg.rush&&cfg.phased&&cfg.newBlood&&best==7&&watched.size()==1&&
           a.lines.size()==1&&a.lines.count(key)&&!keep.count(c->id)&&
           duplicateSkill(*c,g,index,cfg,a.lines.at(key),key))continue;
        keep.insert(c->id);
    }
#ifdef MK_BETA_PURE
    if(a.pure&&cfg.autoRooms){
        keep.insert(a.pureKeep.begin(),a.pureKeep.end());
        std::vector<Id> excess;
        for(auto c:living)if(!keep.count(c->id))excess.push_back(c->id);
        return excess;
    }
#endif
    auto sources=complementSources(s,g,cfg,a);
    if(sources.lead){
        keep.insert(sources.lead->id);
        for(auto& [bit,mate]:sources.mates)keep.insert(mate->id);
    }
    // Resolve equal-defect full-seven ties by pedigree before preferring
    // the older adult. This does not add a slot or affect first-seven mode.
    std::map<Id,double> origins;
    if(cfg.rush&&cfg.newBlood&&cfg.phased&&a.perfect>=3){
        Kinship kin{w.family};
        for(auto c:living)if(genetic7(*c)==7){
            double self=kin.estimate(c->id,c->id);
            origins[c->id]=self>=.5?2*self-1:1.;
        }
    }
    auto fit=[&](const Cat* c){
        auto& v=g.at(c->id);
        int defects=cfg.rush&&genetic7(*c)==7?birthDefects(v):0;
        double origin=origins.count(c->id)?origins.at(c->id):0.;
        return std::make_tuple(genetic7(*c),v.aging!=2,-defects,-origin,eligible(*c,v),v.fertility*v.libido,-c->details.age,c->id);
    };
    std::sort(living.begin(),living.end(),[&](auto x,auto y){return fit(x)>fit(y);});

    // Keep the best source at each locus, and a younger replacement if
    // the sole adult source is old. Preserve the best genotype of each sex.
    std::set<int> sexes;
    int found=0,younger=0;
    for(auto c:living){
        auto& v=g.at(c->id);
        if(!eligible(*c,v)&&c->details.age>1)continue;
        int bits=sevenMask(*c);
        if((bits&~found)||(v.aging!=2&&(bits&~younger))||sexes.count(c->details.sex)==0)
            keep.insert(c->id);
        found|=bits;if(v.aging!=2)younger|=bits;
        sexes.insert(c->details.sex);
    }
    // A useful complementary pair can contain a weak individual. Keep
    // the best disjoint opportunities without requiring all 7s in one cat.
    auto choices=pairs(s,g,{},0,!cfg.rush);
    std::set<Id> paired;
    int pairCount=0;
    const int desired=std::max(2,int(w.rooms.size()));
    bool compact=cfg.rush&&cfg.complement&&w.rooms.size()==2&&
        !cfg.autoTeam&&!cfg.fieldGraduate&&cfg.quest.empty()&&cfg.outgoing.empty()&&
        cfg.uses.empty()&&!returnCount(s,w)&&!a.explorer&&watched.empty()&&
        rushReserve(choices,index,g,cfg,a,best,keep);
    if(compact)pairCount=desired;
#ifdef MK_BETA_PURE
    // Count actual disjoint nests before reserving additional breeding pairs.
    // Locks remain protected but do not count as available replacements.
    const bool managed=branch_policy::enabled(cfg)&&cfg.autoRooms&&a.safe;
    if(cfg.comfortMax&&branch_policy::enabled(cfg)&&cfg.autoRooms&&!a.safe)return {};
    if(!compact&&managed){
        auto remember=[&](const Pair& p){
            if(!p.a||!p.b||!index.count(p.a)||!index.count(p.b)||
               paired.count(p.a)||paired.count(p.b)||cfg.locked.count(p.a)||cfg.locked.count(p.b)||
               !p.measured()||p.attempts(0)<=0||p.litter<=0||
               a.cats.at(p.a).target.empty()||a.cats.at(p.a).target!=a.cats.at(p.b).target)return;
            ++pairCount;paired.insert(p.a);paired.insert(p.b);keep.insert(p.a);keep.insert(p.b);
        };
        remember(a.pair);remember(a.backup);
        for(auto& [room,p]:a.additionalPairs)remember(p);
    }
#endif
    // Count existing full-seven couples first under pressure. A second
    // ranking of the same generation must not reserve a second household.
    if(cfg.rush&&a.perfect>=2*desired&&a.housed>places&&places>0&&w.rooms.size()>=3&&
       !cfg.autoTeam&&!cfg.fieldGraduate&&cfg.quest.empty()&&cfg.outgoing.empty()&&
       cfg.uses.empty()&&!returnCount(s,w)&&!a.explorer&&watched.empty()){
        std::set<Id> available;
        for(auto c:living)if(keep.count(c->id)&&!cfg.locked.count(c->id)&&
            std::find(a.team.begin(),a.team.end(),c->id)==a.team.end()&&
            g.at(c->id).aging!=2)available.insert(c->id);
        std::set<Id> covered;
        for(auto& p:choices){
            if(p.fixed!=7||!p.measured()||p.attempts(0)<=0||
               !available.count(p.a)||!available.count(p.b))continue;
            available.erase(p.a);available.erase(p.b);covered.insert(p.a);covered.insert(p.b);
            if(int(covered.size())==2*desired){paired=covered;pairCount=desired;break;}
        }
    }
    for(auto& p:choices){
        if(!index.count(p.a)||!index.count(p.b)||paired.count(p.a)||paired.count(p.b)||
           cfg.locked.count(p.a)||cfg.locked.count(p.b)||!p.measured()||p.attempts(0)<=0)continue;
        if(pairCount>=std::max(2,int(w.rooms.size())))break;
        ++pairCount;
        paired.insert(p.a);paired.insert(p.b);keep.insert(p.a);keep.insert(p.b);
    }
    if(!pairCount)return {};
    // A low-kinship litter needs a chance to mature even when a full
    // seven of the same sex dominates the kitten at every locus. Keep
    // one promising recruit. Reserve one mature cross separately so
    // that a weaker newborn cannot push out yesterday's best recruit.
    // D127: losing one older full seven must not also cost the first
    // kitten of the second founder. Reserve independently of how many
    // full sevens can currently breed. Keep the same two slots.
    if(cfg.rush&&cfg.newBlood&&cfg.phased&&best==7&&w.rooms.size()>1&&
       watched.size()<=1&&a.lines.size()<=1&&cfg.mateSkill.empty()){
        Kinship kin{w.family};
        using Choice=std::tuple<int,int,double,double,Id,Id>;
        Choice top{},ready{};
        for(auto c:living){
            auto& v=g.at(c->id);
            bool young=c->details.age==1;
            if((!young&&(!eligible(*c,v)||v.aging==2))||!c->parents.valid||
               cfg.locked.count(c->id)||genetic7(*c)<3||
               v.banned||v.has("D/EternalYouth")||!(v.fertility>0&&v.libido>0))continue;
            double origin=kin.estimate(c->parents.ids[0],c->parents.ids[1]);
            if(origin<0||origin>=.125)continue;
            auto& bestLine=young?top:ready;
            if(young||genetic7(*c)>=5)
                bestLine=std::max(bestLine,std::make_tuple(0,genetic7(*c),-1.,v.fertility*v.libido,c->id,Id(0)));
            for(auto adult:living){
                auto& mate=g.at(adult->id);
                if(cfg.locked.count(adult->id)||(sevenMask(*c)|sevenMask(*adult))!=127||!eligible(*adult,mate)||
                   closeKin(*c,*adult)||!matchesPair(*c,v,*adult,mate))continue;
                if(!young&&(mateWeight(*c,v,*adult,mate)<=0||mateWeight(*adult,mate,*c,v)<=0))continue;
                int fixed=genetic7(*c)+genetic7(*adult)-7;
                if(fixed<3)continue;
                auto f=kin.estimate(c->id,adult->id);
                if(f<0||f>=.25)continue;
                bestLine=std::max(bestLine,std::make_tuple(f<.125?2:1,fixed,-f,v.fertility*v.libido,c->id,adult->id));
            }
        }
        for(auto& line:{top,ready}){
            if(std::get<4>(line))keep.insert(std::get<4>(line));
            if(std::get<5>(line))keep.insert(std::get<5>(line));
        }
    }
    // Spare room is not a reason to keep a redundant genotype. Only apply
    // this to optional reserves during the first-seven rush. All necessary
    // crosses, replacements, targets and player choices above take precedence.
    auto redundant=[&](const Cat* c){
        auto& v=g.at(c->id);
        if(!cfg.rush||v.preferenceSex<0||c->details.sexuality<0||genetic7(*c)==7)return false;
        for(auto other:living){
            if(!keep.count(other->id)||cfg.locked.count(other->id)||other->details.sex!=c->details.sex||
               (sevenMask(*c)&~sevenMask(*other)))continue;
            auto& u=g.at(other->id);
            if(u.aging==2||u.banned||u.has("D/EternalYouth")||u.preferenceSex!=v.preferenceSex||
               u.lover>=0||other->details.sexuality<0||!(u.fertility>0&&u.libido>0))continue;
            if(!eligible(*other,u)&&(other->details.age!=1||c->details.age!=1))continue;
            if((c->details.sexuality>0&&other->details.sexuality<=0)||
               (c->details.sexuality<1&&other->details.sexuality>=1))continue;
            if(genetic7(*other)>genetic7(*c)||u.fertility*u.libido>=v.fertility*v.libido)return true;
        }
        return false;
    };
#ifdef MK_BETA_PURE
    if(managed){
        Id donor=0;
        if(best==6)for(auto c:living)if(!keep.count(c->id)&&lastLocusMate(s,g,cfg,a,*c)){
            donor=c->id;break;
        }
        branch_policy::reserves(living,g,w,returnCount(s,w),best==7,keep,redundant,donor,cfg.comfortMax);
    }else
#endif
    {
    // Leave enough space for the next litter, while retaining young upgrades.
    int budget=std::min(w.food,std::max(2,places-int(returnCount(s,w))-pairCount));
    // Once production is established, retain the two lines, their
    // replacements and all protected cats above. More furniture alone
    // must not cause an unlimited reserve of five or six identical litters.
    if(cfg.rush&&a.perfect>=3)budget=std::min(budget,4*pairCount);
    if(compact)budget=std::min(budget,4*pairCount+int(a.team.size()));
    int n=0;for(auto c:living)n+=keep.count(c->id);
    // Prefer the second usable last-locus donor over a duplicate five.
    // It still consumes an ordinary reserve slot and yields to crowding.
    if(n<budget&&best==6)for(auto c:living){
        if(!keep.count(c->id)&&lastLocusMate(s,g,cfg,a,*c)){
            keep.insert(c->id);++n;break;
        }
    }
    if(n<budget)for(auto c:living){
        if(n>=budget)break;
        if(keep.count(c->id)||redundant(c))continue;
        if(genetic7(*c)>=std::max(1,best-1)&&g.at(c->id).aging!=2&&
           (c->details.age<=1||eligible(*c,g.at(c->id)))){
            keep.insert(c->id);++n;
        }
    }
    }
    std::vector<Id> out;
    std::vector<Id> preview;
    for(auto it=living.rbegin();it!=living.rend();++it)if(!keep.count((*it)->id)){
        auto id=(*it)->id;
        if(a.housed==places&&std::find(a.team.begin(),a.team.end(),id)!=a.team.end())preview.push_back(id);
        else out.push_back(id);
    }
    if(out.empty()&&!preview.empty())out.push_back(preview.front());
    return out;
}

// A player-requested preview only. Reuse the surplus safeguards without
// changing the player's automatic donation or room movement settings.
struct FightPreview { std::string room;Id first=0,second=0;Capacity after; };
inline FightPreview fightPreview(const RoomSnapshot& s,const Profiles& g,const World& w,
                                 Options cfg,const Today& a,const std::set<std::string>& goals){
    FightPreview result;
    if(!a.safe||w.rooms.size()<3||w.defense()||(!w.boss.empty()&&w.countdown==1)||
       w.food<a.housed||a.perfect<2||a.explorer||cfg.autoRooms||cfg.autoTeam)return result;
    cfg.autoCull=true;
    auto spare=candidates(s,g,w,cfg,a,goals);
    std::vector<const Cat*> choices;
    for(Id id:spare){
        auto c=findCat(s,id);if(!c||!w.aura.count(id))continue;
        auto& v=g.at(id);
        if(c->details.age<=1||v.injuries||v.slots||v.retired||v.aging==2||!v.gearKnown||
           !v.worn.empty()||a.cats.at(id).reserve||v.has(cfg.focus)||cfg.locked.count(id)||
           std::find(a.team.begin(),a.team.end(),id)!=a.team.end())continue;
        if(std::any_of(goals.begin(),goals.end(),[&](auto& k){return v.has(k);}))continue;
        choices.push_back(c);
    }
    int top=-1;
    for(auto& [key,cap]:w.rooms){
        if(cap.count||!a.projected.count(key)||a.projected.at(key).count||a.nests.count(key)||key==a.nursery||key==a.secondary||
           breedingUse(roomUse(cfg.uses,key)))continue;
        for(auto x:choices)for(auto y:choices)if(x->id<y->id){
            auto next=w.rooms;
            for(auto c:{x,y}){
                next.at(c->location_key).adjust(w.aura.at(c->id),-1);
                next.at(key).adjust(w.aura.at(c->id),1);
            }
            auto& arena=next.at(key);
            if(arena.sum.health<0||arena.sum.evolution!=0||
               (arena.sum.suppress<=.99&&matchesPair(*x,g.at(x->id),*y,g.at(y->id))))continue;
            auto safe=[&](auto c){
                auto& src=next.at(c->location_key);
                return !src.count||(src.net()>=0&&compatible(src,true));
            };
            if(!safe(x)||!safe(y))continue;
            int score=(arena.sum.suppress>.99?100:0)+int(std::min(30.,arena.sum.health));
            if(score>top){result={key,x->id,y->id,arena};top=score;}
        }
    }
    return result;
}
// Native menus omit recipients still locked by the campaign. The final
// discard check in native_actions additionally polls all seven recipients.
inline int destination(const std::vector<roomcats::NpcChoice>& menu,const World& w,const Options& cfg){
    int chosen=-1;
    std::set<int> seen;
    bool discard=false,accepted=false;
    for(auto& entry:menu){
        int n=entry.npc;
        if(n<0||n>8||!seen.insert(n).second||entry.transient)return -1;
        if(!entry.enabled)continue;
        if(n==8){discard=true;continue;}
        accepted=true;
        if(n>=6||!w.tasks[n].ready()||!permits(cfg,n,w.tasks[n]))continue;
        if(chosen<0||routeRank(n,w)<routeRank(chosen,w))chosen=n;
    }
    return chosen>=0?chosen:!accepted&&discard?8:-1;
}
}
#ifdef MK_PLAYER
// Authorization is for a single cat and recipient in one stable household.
bool mkGiveConsent(MKId id,MKId seed,int npc){
    if(clickRun.mode!=PlayerClick::Arrange||!clickRun.cleaned||!clickRun.current(g_snapshot)||
       !seed||npc<0||(npc>=6&&npc!=8)||today.housed<=preferences.minRoster||
       preferences.locked.count(id)||clickRun.declined.count(id))return false;
    const auto* cat=mewkit::findCat(g_snapshot,id);
    if(!cat||!profiles.count(id))return false;
    auto warning=mewkit::playerReleaseWarning(*cat,profiles.at(id));
    clickRun.giveWarning=warning.empty()?"":mkName(id)+" · "+warning;
    const bool discard=npc==8;
    if(!discard&&!preferences.confirmGive&&!clickRun.approved&&!clickRun.waiting)return true;
    auto key=mkFingerprint()+"/give="+std::to_string(id)+","+std::to_string(seed)+","+std::to_string(npc);
    if(!discard)key+="/task="+world.tasks.at(npc).key+","+std::to_string(world.tasks.at(npc).points);
    if(clickRun.approved||clickRun.waiting){
        if(clickRun.proof!=key){controller.pause("名单或接收条件已变，已取消投送");return false;}
        if(!clickRun.approved)return false;
        if(!clickRun.inspecting(id)){controller.pause("猫咪面板已关闭或切换，已取消投送");return false;}
        clickRun.resetPrompt();return true;
    }
#ifndef MK_PANEL_TEST
    if(!roomcats::QueueCatAction(g_snapshot,id,roomcats::CatActionKind::Inspect)){
        controller.pause("无法选中待投送的猫，已取消投送");return false;
    }
#endif
    clickRun.discard=discard;
    clickRun.inspectId=id;clickRun.inspectPending=true;
    clickRun.proof=key;clickRun.waiting=true;
    clickRun.prompt=(discard?"没有 NPC 接收。是否永久丢弃活猫 "+mkName(id)+"？\n丢弃后在家 ":
        "是否将 "+mkName(id)+" 永久送给 "+mewkit::npcName(npc)+"？\n送出后在家 ")+
        std::to_string(today.housed-1)+" 只，最低留猫 "+std::to_string(preferences.minRoster)+" 只。此操作无法撤销。";
    if(!today.safe)clickRun.prompt+="\n当前分房方案尚未通过检查，送出后将重新核对。";
    Log("MK_PLAYER askGive id="+std::to_string(id)+" npc="+std::to_string(npc));
    return false;
}
// Recheck the actual actor at submission. The native action also rechecks
// the game day, scene, cat id, seed, living state and recipient before handoff.
bool mkPlayerCanGive(const roomcats::RoomSnapshot& s,MKId id,MKId seed){
#ifdef MK_PX_LIVE
    if(clickRun.liveStatus!=MKLiveStatus::Ready||!clickRun.live.mayRelease(id,today,preferences)||
       !mewkit::px::validInputs(mkStudy,s,profiles,world,mewkit::clean::menuGeneration.load())||
       clickRun.live.identity!=mewkit::px::householdKey(mkStudy,s,profiles,world,preferences)||
       !clickRun.live.located(s,clickRun.placed))return false;
#endif
    if(!clickRun.current(s)||clickRun.mode!=PlayerClick::Arrange||!clickRun.cleaned||
       !clickRun.guestsDone||!mkPrefsValid||mkDate.paused()||!seed||seed!=MKDelivery::identity(id)||
       !mewkit::findCat(s,id)||profiles.at(id).dead||preferences.locked.count(id)||
       clickRun.declined.count(id)||today.housed<=preferences.minRoster||
       (mkLiveOnly()&&playerHouse.failed))return false;
#ifndef MK_PANEL_TEST
    auto data=roomcats::FindCachedCatData(reinterpret_cast<UINT_PTR>(GetModuleHandleW(nullptr)),id);
    MKId actual=0,identity=0;unsigned char dead=1;
    if(!mkDirector(s)||!data||!mkRead(data+0xC48,actual)||actual!=id||
       !mkRead(data,identity)||identity!=seed||!mkRead(data+0x7AC,dead)||dead)return false;
#endif
    return true;
}
#endif
bool mkSurplus(ULONGLONG now){
    using namespace mewkit;
    auto& d=delivery;auto& s=g_snapshot;
#ifdef MK_PLAYER
    if(clickRun.mode!=PlayerClick::Arrange||today.housed<=preferences.minRoster)return false;
#endif
    if(!preferences.autoCull||!controller.rooms||d.pending||d.armed||mkRemains.id||
       world.slot!=slotName||d.slot!=slotName||d.owner!=s.cat_database||
#ifdef MK_PLAYER
       (!mkLiveOnly()&&slotName.empty())||
#else
       slotName.empty()||mkJournal.failed||mkReturns.failed||
#endif
       !watchError.empty()||!mk.same(s))return false;
    if(mkDeliveryBlocked){controller.pause("自动淘汰暂停，投送回执待核对");return true;}
#if !defined(MK_PANEL_TEST) || defined(MK_PLAYER)
#ifdef MK_PX_LIVE
    auto goal=mewkit::px::PlayerGoal(mkStudy,preferences);
    auto ids=mewkit_surplus::candidates(s,profiles,world,goal.cfg,today,goal.goals);
    ids.erase(std::remove_if(ids.begin(),ids.end(),[&](auto id){
        return !clickRun.live.mayRelease(id,today,preferences);
    }),ids.end());
#else
    auto ids=mewkit_surplus::candidates(s,profiles,world,preferences,today,watch.goals);
#endif
    Offer selected;
    std::tuple<int,int,int> best{};
    for(auto id:ids){
        auto menu=roomcats::CatNpcChoices(s,id);
        int npc=mewkit_surplus::destination(menu,world,preferences);
#ifdef MK_PLAYER
        if(preferences.locked.count(id)||clickRun.declined.count(id))continue;
#endif
        if(npc<0)continue;
        int options=0;
        for(auto& e:menu)if(e.enabled&&e.npc>=0&&e.npc<6)++options;
        auto rank=std::make_tuple(npc==8?10:routeRank(npc,world),options,npc);
        if(!selected.cat||rank<best){selected={id,npc};best=rank;}
    }
    if(!selected.cat){
#ifdef MK_PLAYER
        Log("MK_PLAYER surplus candidates="+std::to_string(ids.size())+" noDestination="+std::to_string(!ids.empty()));
#endif
        if(lab::staged&&preferences.rush){
            static std::string previous;
            std::string state="MK_RESERVE day="+std::to_string(s.game_day)+" residents="+std::to_string(today.housed);
            for(auto id:ids)state+=" spare="+std::to_string(id);
            for(auto& [id,v]:today.cats)if(!v.role.empty())state+=" "+std::to_string(id)+"="+v.role;
            if(state!=previous){Log(state);previous=state;}
        }
        return false;
    }
    auto id=selected.cat;auto seed=MKDelivery::identity(id);
#ifdef MK_PLAYER
    if(!mkPlayerCanGive(s,id,seed)){controller.pause("猫咪或锁定记录已变化，已保留这只猫");return true;}
    if(!mkGiveConsent(id,seed,selected.npc))return true;
#endif
    d.generation=clean::menuGeneration;
    d.witnesses.clear();
    for(auto& c:s.cats)if(home(c.location_key)&&c.parents.valid&&MKDelivery::identity(c.id))
        d.witnesses[c.id]={c.parents.ids,MKDelivery::identity(c.id)};
    controller.stableSince=controller.updated=0;
#ifndef MK_PLAYER
    auto proof=mkDonationProof(s,id);
    if(!seed||proof!=campaign::Proof::Verified){
        controller.pause("自动淘汰身份待核对 #"+std::to_string(id)+" "+campaign::explain(proof));return true;
    }
#endif
    if(mewkit_surplus::destination(roomcats::CatNpcChoices(s,id),world,preferences)!=selected.npc){
        controller.pause("接收条件已变化，已保留这只猫");return true;
    }
    d.receipt.capture(s,world,selected,seed);
    if(!mkReceiptFile(d.receipt,false)){controller.pause("未能创建投送记录，本次未送出。请检查今日回执和插件目录写入权限。");return true;}
    if(!roomcats::QueueCatAction(s,id,roomcats::CatActionKind::Donate,selected.npc,"surplus:"+std::to_string(seed))){
        controller.pause(mewkit::ledger::withdrawRejected(mkLedgerDir(),d.receipt)?
            "本次投送未提交，猫仍在家。请稍后重试。":"投送未提交，记录未能撤回。请核对今日投送记录。");
        return true;
    }
#ifdef MK_PLAYER
    clickRun.placed=false;
#endif
    d.last=s.game_day;d.pending=true;d.deadline=now+90000;
    if(d.awaitingDialogue())d.deadline=now+600000;
    auto& trial=overnight::run;
    if(trial.step==overnight::Step::House&&trial.day==s.game_day){
        trial.since=now;
        if(selected.npc!=8&&d.receipt.task.points+1==d.receipt.task.goal){
            trial.quickReward=(trial.fast()||(selected.npc==2&&d.receipt.task.key=="tink_max_repeating_quick"))?id:0;
            trial.rewardNpc=selected.npc;
            d.deadline=now+600000;
        }
    }
    controller.note="正在核实自动淘汰 #"+std::to_string(id);
    Log("MK_CULL queue day="+std::to_string(s.game_day)+" id="+std::to_string(id)+" seed="+
        std::to_string(seed)+" npc="+std::to_string(selected.npc));
    return true;
#endif
    return false;
}
