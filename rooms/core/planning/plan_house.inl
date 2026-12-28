inline Today planHouse(const RoomSnapshot& s,const Profiles& profiles,const World&w,
                     const Options& cfg,const std::set<std::string>&goals){
    Today plan;plan.projected=w.rooms;plan.uses=cfg.uses;plan.decorSource=cfg.decorSource;
    std::array<int,7> supply{};
    std::vector<const Cat*> adults,canFight,canGuard;
    std::set<Id> unique;
    std::map<Id,const Cat*> index;
    for(auto& c:s.cats){
        if(!c.id||!unique.insert(c.id).second){plan.complete=false;plan.problem="名单编号异常";return plan;}
        index[c.id]=&c;
        auto& v=plan.cats[c.id];v.target=c.location_key;
        auto it=profiles.find(c.id);
        bool housed=home(c.location_key);
        // Dead records remain attached to the native grid, sometimes for several days.
        // Keep the grid's raw count for projection, but exclude them from food and teams.
        v.dead=it!=profiles.end()&&it->second.dead;
        if(housed){if(v.dead)++plan.remains;else ++plan.housed;}
        bool box=!w.box.empty()&&c.location_key==w.box;
        if(v.dead){
            if(cfg.locked.count(c.id))v.role="遗体 · 已锁定";
            else if(!housed||!c.active||c.record_only)v.role="死亡记录 · 不在可投送房间";
            else if(cfg.autoRooms&&cfg.autoRemains)v.role="遗体 · 待核实，优先捐给 NPC";
            else v.role="遗体 · 自动处理未开启";
            v.reserve=true;if(box)plan.complete=false;continue;
        }
        if(box)plan.team.push_back(c.id);
        if(!c.active||c.record_only||!c.details.valid||it==profiles.end()||!it->second.complete){
            v.role="资料不全";v.reserve=true;if(housed||box)plan.complete=false;continue;
        }
        const auto& g=it->second;
        v.preserveDisease=watchedDisease(g,goals)||(cfg.focus.rfind("D/",0)==0&&g.has(cfg.focus));
        v.power=strength(c,g);
        v.combat=abilityProfile(c,g,&w.gear);
        if(box||!housed){v.role=box?"已入箱":"其他位置";v.reserve=true;continue;}
        if(g.aging==2)++plan.elderly;
        bool breedable=eligible(c,g);
        if(breedable&&cfg.roomPins().count(c.id))plan.lockedSevens|=sevenMask(c);
        else if(breedable){
            adults.push_back(&c);
            for(int j=0;j<7;++j)supply[j]+=c.details.genetic[j]==7;
            if(genetic7(c)==7)++plan.perfect;
        }
        if(cfg.locked.count(c.id))v.role="锁定留家";
        else if(!g.gains.empty())v.role="归来技能变化";
        else if(c.parents.valid&&!c.parents.ids[0]&&!c.parents.ids[1]&&specialVisitor(c,g))v.role="特殊来猫留家";
        else if(cfg.admitted(s.game_day,c.id))v.role="今日接纳";
        else for(auto& t:goals)if(g.has(t)){v.role="目标携带";break;}
        if(!cfg.focus.empty()&&g.has(cfg.focus)&&v.role.empty())v.role="目标携带";
        if(g.has("D/EternalYouth")&&v.role.empty())v.role="永久幼猫";
    }
    plan.supply=supply;
    for(auto n:supply)plan.missing+=n==0;
    for(auto c:adults){
        auto& v=plan.cats.at(c->id);
        for(int j=0;j<7;++j)if(supply[j]==1&&c->details.genetic[j]==7&&v.role.empty())v.role="唯一单项 7";
    }
    auto candidates=pairs(s,profiles,{},0,!cfg.rush);
    auto allowed=[&](const Pair& p){
        return home(index.at(p.a)->location_key)&&home(index.at(p.b)->location_key)&&
            !cfg.roomPins().count(p.a)&&!cfg.roomPins().count(p.b)&&profiles.at(p.a).complete&&profiles.at(p.b).complete;
    };
    candidates.erase(std::remove_if(candidates.begin(),candidates.end(),[&](auto& p){return !allowed(p);}),candidates.end());
    plan.sevens.build(candidates,index);
    for(auto& p:candidates)plan.bestCoverage=std::max(plan.bestCoverage,p.cover);
    auto separate=[&](const Pair& p,const Pair& q){
        for(auto i:{p.a,p.b})for(auto j:{q.a,q.b})if(i==j||closeKin(*index.at(i),*index.at(j)))return false;
        return true;
    };
    bool stable=false;
    size_t attempts=0;
    for(auto& p:candidates){
        if(p.fixed!=7)break;
        for(auto& q:candidates){
            if(q.fixed!=7||++attempts>150000)break;
            if(separate(p,q)){stable=true;break;}
        }
        if(stable||attempts>150000)break;
    }
    auto tracked=goals;
    if(!cfg.focus.empty())tracked.insert(cfg.focus);
    plan.lines=surveyGoals(s,w,profiles,index,tracked,candidates);
    plan.sharedTargets=surveyShared(plan.lines,profiles);
    // Versions are separate skills. Only breeding may use the alternate,
    // and only for a strictly better match on the actual eligible pairs.
    auto selected=cfg.focus,mate=cfg.mateSkill;
    if(canAlternate(cfg,goals)){
        auto& active=selected.rfind("A/",0)==0?selected:mate;
        const auto& passive=selected.rfind("P/",0)==0?selected:mate;
        auto match=[&](const std::string& want){
            int rank=0;
            for(auto& p:candidates){
                auto carriesKey=[&](const std::string& k){
                    return profiles.at(p.a).has(k)||profiles.at(p.b).has(k);
                };
                if(!carriesKey(want))continue;
                if(mate.empty()||carriesKey(passive))return 2;
                rank=1;
            }
            return rank;
        };
        if(match(cfg.alternateActive)>match(active)){
            active=cfg.alternateActive;plan.breedingAlternate=active;
        }
    }
    plan.priority=selected;
    plan.stable=stable;
    auto order=orderedGoals(plan.lines,s.game_day,stable);
    if(cfg.phased&&cfg.focus.empty()&&!order.empty())plan.priority=order.front();
    if(cfg.rush)plan.priority.clear();
    const auto& goal=plan.priority;
    Kinship kin{w.family};
    auto risk=[&](Id a,Id b){
        double f=kin.estimate(a,b);
        return f<0?101:int(std::floor(f*100+.5));
    };
    auto prioritized=candidates;
    const bool combine=!cfg.rush&&complementarySkills(cfg.focus,cfg.mateSkill)&&goals.count(cfg.focus)&&goals.count(cfg.mateSkill);
    std::string waiting;
    auto carries=[&](const Pair& p,const std::string& key){
        return int(profiles.at(p.a).has(key))+int(profiles.at(p.b).has(key));
    };
    if(combine){
        for(auto& [id,g]:profiles)if(g.has(selected)&&g.has(mate)&&g.complete&&!g.dead&&
            index.count(id)&&home(index.at(id)->location_key)&&index.at(id)->details.valid&&
            index.at(id)->active&&!index.at(id)->record_only&&index.at(id)->component&&genetic7(*index.at(id))==7)
            ++plan.combinedFull;
        for(auto& p:candidates)if(carries(p,selected)&&carries(p,mate))++plan.combinedPairs;
        if(plan.combinedPairs)plan.companion=mate;
        else {
            const auto& first=plan.lines.at(selected);
            const auto& other=plan.lines.at(mate);
            if(!other.partners.empty()&&(first.partners.empty()||other.rank()<first.rank())){
                plan.priority=mate;waiting=selected;
            }else if(!first.partners.empty())waiting=mate;
            else plan.priority.clear();
        }
    }
    // Preserve the exact single-skill request. Only today's ranking can
    // fall back, and only when no eligible pair carries the chosen skill.
    if(!cfg.rush&&cfg.skillFallback&&cfg.mateSkill.empty()&&graduateGoal(cfg,goals)&&
       plan.lines.at(selected).partners.empty()){
        plan.waitingSkill=true;plan.priority.clear();
    }
    const bool together=!plan.companion.empty();
    if(goal=="P/SKILLSHARE")prioritized.clear();
    else if(!goal.empty()){
        prioritized.clear();
        for(auto p:candidates){
            assessTarget(p,profiles.at(p.a),profiles.at(p.b),goal);
            if(p.carriers&&(!together||carries(p,plan.companion)))prioritized.push_back(p);
        }
    }
    auto ageRisk=[&](const Pair& p){
        return int(profiles.at(p.a).aging==2)+int(profiles.at(p.b).aging==2);
    };
    auto skillFit=[&](const Pair& p,const std::string& key){
        int score=skillPriority(profiles.at(p.a),key)+skillPriority(profiles.at(p.b),key);
        // The other parent's same-pool skills can compete even if that
        // parent does not carry the requested skill. Do not mix the pools.
        if(key.rfind("P/",0)==0||key.rfind("A/",0)==0)
            for(auto id:{p.a,p.b})if(!profiles.at(id).has(key))
                for(auto& [other,level]:profiles.at(id).skills)
                    if(other.size()>1&&other[0]==key[0]&&other!="P/SKILLSHARE")--score;
        return score;
    };
    // Use a common comfort baseline until room allocation. If a read is
    // incomplete, fall back for the whole cohort to keep ordering consistent.
    const bool measured=std::all_of(candidates.begin(),candidates.end(),[](auto& p){return p.measured();});
    auto expected=[&](const Pair& p){return measured?p.attempts(0)*p.litter:p.litter;};
    // After a second eligible source is secured, a repeated two-carrier
    // pairing must not outrank an attainable full-seven cross forever.
    const bool combineSeven=cfg.grow&&cfg.skillFallback&&cfg.phased&&measured&&
        cfg.mateSkill.empty()&&!goal.empty()&&cfg.focus==goal&&
        (goal.rfind("A/",0)==0||goal.rfind("P/",0)==0)&&
        plan.lines.count(goal)&&plan.lines.at(goal).partners.size()>=2;
    // Both pools are covered. Prefer full sevens and lower known kinship
    // before rewarding duplicate skills on closely related carriers.
    auto jointRank=[&](const Pair& p){
        if(combineSeven){
            auto f=kin.estimate(p.a,p.b);
            return std::make_tuple(int(p.cover<7),int(f<0||f>=.125),-p.cover,-p.fixed,
                                   risk(p.a,p.b),-p.carriers);
        }
        if(!together)return std::make_tuple(0,0,0,0,0,0);
        int x=skillFit(p,goal),y=skillFit(p,plan.companion);
        return std::make_tuple(-p.cover,-p.fixed,risk(p.a,p.b),-p.carriers-carries(p,plan.companion),-std::min(x,y),-x-y);
    };
    // Final tie-break only. Never replace the configured priority or
    // infer that the individual traits will be inherited as a unit.
    std::map<Id,int> grouped;
    if(cfg.phased&&stable&&!goal.empty())for(auto& [keys,line]:plan.sharedTargets){
        if(!std::binary_search(keys.begin(),keys.end(),goal)||
           (together&&!std::binary_search(keys.begin(),keys.end(),plan.companion)))continue;
        for(auto& [id,mates]:line.partners)grouped[id]=std::max(grouped[id],int(keys.size()));
    }
    auto bundleSize=[&](Id id){return grouped.count(id)?grouped.at(id):0;};
    auto weight=[&](const Pair& p){
        auto q=stable&&cfg.phased?compareParts(profiles.at(p.a),profiles.at(p.b),tracked):PartFit{};
        int skill=skillFit(p,goal);
        return std::make_tuple(jointRank(p),-p.draw,together?0:-p.carriers,-p.cover,-p.fixed,-q.goals,together?0:-skill,risk(p.a,p.b),
                               q.goalConflicts,-q.score,ageRisk(p),-expected(p),-p.litter,
                               -std::max(bundleSize(p.a),bundleSize(p.b)),p.a,p.b);
    };
    if(!prioritized.empty())plan.pair=*std::min_element(prioritized.begin(),prioritized.end(),
        [&](auto& x,auto& y){return weight(x)<weight(y);});
    // A dry run is evidence for trying a different partner, not infertility.
    auto dry=[&](const Pair& p){
        auto it=w.dryPairs.find({p.a,p.b});return it==w.dryPairs.end()?0:it->second;
    };
    // #67 x #88: only one eligible skill donor, <1% conditional success.
    // Four-cat nights cannot establish a dry streak for a particular pair.
    // Before a second donor exists, compare actual legal two-cat layouts.
    if(cfg.grow&&cfg.phased&&cfg.skillFallback&&cfg.mateSkill.empty()&&
       cfg.focus==goal&&!goal.empty()&&tracked.size()==1&&measured&&
       (goal.rfind("P/",0)==0||goal.rfind("A/",0)==0)&&
       plan.lines.count(goal)&&plan.lines.at(goal).partners.size()==1&&plan.pair.a&&
       plan.complete&&w.rooms.size()==2&&w.effects&&w.resources&&w.food>=plan.housed){
        const auto old=plan.pair;
        auto opportunity=[&](const Pair& p){
            Today t;t.cats=plan.cats;t.pair=p;
            allocate(s,w,cfg,t,0,false);
            if(!t.safe||t.nursery.empty()||burden(t.projected)>.001)return -1.;
            auto& room=t.projected.at(t.nursery);
            if(room.count!=2||room.sum.suppress>0)return -1.;
            for(auto& [id,v]:t.cats)if(!v.dead&&home(v.target)&&
               !compatible(t.projected.at(v.target),v.preserveDisease))return -1.;
            // Relative effort only. Penalize extra skills competing in the
            // same pool, without assuming the game picks this target.
            int pool=0;
            for(auto id:{p.a,p.b})for(auto& [key,level]:profiles.at(id).skills)
                if(key.size()>1&&key[0]==goal[0]&&key!="P/SKILLSHARE")++pool;
            return p.attempts(room.net())*p.litter/std::max(1,pool);
        };
        const double base=opportunity(old);
        if(base>=0&&(base<.05||dry(old)>=3)){
            double best=base;
            for(auto& q:prioritized){
                double f=kin.estimate(q.a,q.b);
                if(q.kin||f<0||f>=.125||f>kin.estimate(old.a,old.b)||dry(q)>=3||
                   ageRisk(q)>ageRisk(old)||q.cover<old.cover-2||q.fixed<old.fixed-2||
                   (old.cover&&q.cover==0))continue;
                auto score=opportunity(q);
                if(score<=base||score<base*2)continue;
                if(score>best||(score==best&&weight(q)<weight(plan.pair))){
                    plan.slowSource=old;plan.pair=q;best=score;
                }
            }
        }
    }
    if(cfg.grow&&goal.empty()&&plan.complete&&measured&&plan.pair.cover==7&&
       plan.pair.fixed<7&&w.rooms.size()==2&&w.effects&&w.resources&&w.food>=plan.housed){
        // Evaluate legal projected rooms, never a room's furniture in isolation.
        // Keep the selected risk ceiling and avoid replaying a known dry spell.
        int ceiling=risk(plan.pair.a,plan.pair.b);
        double best=-1;
        for(auto& q:prioritized){
            if(q.cover!=7||dry(q)>=3||risk(q.a,q.b)>ceiling)continue;
            Today trial;trial.pair=q;trial.cats=plan.cats;
            allocate(s,w,cfg,trial,0,false);
            if(!trial.safe||trial.nursery.empty()||burden(trial.projected)>.001)continue;
            auto yield=fullYield(q,trial.projected.at(trial.nursery));
            if(yield>best||(yield==best&&weight(q)<weight(plan.pair))){
                plan.pair=q;best=yield;
            }
        }
    }
    auto kept=w.recent.held.find(goal);
    auto sharedChild=[&](Id id,Id seed){
        if(!together)return true;
        auto other=w.recent.offspring.find(plan.companion);
        return seed&&other!=w.recent.offspring.end()&&other->second.count(id)&&other->second.at(id)==seed;
    };
    int evidence=kept==w.recent.held.end()?0:kept->second;
    if(combine){
        evidence=0;
        if(together&&w.recent.offspring.count(goal))
            for(auto& [id,seed]:w.recent.offspring.at(goal))evidence+=sharedChild(id,seed);
    }
    auto retained=[&](const Pair& p){
        return p.a==w.recent.parents[0]&&p.b==w.recent.parents[1]&&p.carriers&&dry(p)<3?evidence:0;
    };
    auto protectTargets=[&](const Pair& old){
        // An equal number of goals can hide a lost target. Preserve the
        // original IDs and their skill-pool / disease scores individually.
        std::vector<std::tuple<std::string,int,double,int>> protectedGoals;
        for(const auto& key:tracked){
            if(key=="P/SKILLSHARE")continue;
            Pair base=old;
            assessTarget(base,profiles.at(old.a),profiles.at(old.b),key);
            if(base.carriers)protectedGoals.emplace_back(key,base.carriers,base.draw,skillFit(old,key));
        }
        std::vector<const TargetSet*> intact;
        for(auto& [keys,line]:plan.sharedTargets)if(line.partners.count(old.a)||line.partners.count(old.b))
            intact.push_back(&keys);
        return [&,protectedGoals=std::move(protectedGoals),intact=std::move(intact)](const Pair& q){
            for(auto keys:intact)if(!hasSet(profiles.at(q.a),*keys)&&!hasSet(profiles.at(q.b),*keys))return false;
            for(auto& [key,carriers,draw,skill]:protectedGoals){
                Pair test=q;
                assessTarget(test,profiles.at(q.a),profiles.at(q.b),key);
                if(test.carriers<carriers||test.draw<draw||skillFit(q,key)<skill)return false;
            }
            return true;
        };
    };
    if(cfg.phased&&plan.pair.fixed==7&&(dry(plan.pair)>=3||evidence)){
        const auto old=plan.pair;
        plan.dry=dry(old);
        const auto baseline=compareParts(profiles.at(old.a),profiles.at(old.b),tracked);
        auto keepsGoals=protectTargets(old);
        Pair best;
        for(auto& q:prioritized){
            if(plan.dry<3&&!retained(q))continue;
            if(dry(q)>=3||q.fixed!=7||q.draw<old.draw||q.carriers<old.carriers||
               risk(q.a,q.b)>risk(old.a,old.b)||ageRisk(q)>ageRisk(old))continue;
            const auto fit=compareParts(profiles.at(q.a),profiles.at(q.b),tracked);
            if(fit.goals<baseline.goals||fit.goalConflicts>baseline.goalConflicts||!keepsGoals(q))continue;
            if(!best.a||retained(q)>retained(best)||(retained(q)==retained(best)&&weight(q)<weight(best)))best=q;
        }
        if(best.a){
            if(plan.dry>=3){
                plan.rested=old;
                for(auto id:{old.a,old.b})if(plan.cats.at(id).role.empty())plan.cats.at(id).role="轮换留种";
            }
            plan.pair=best;plan.retainedYoung=retained(best);
        }
    }
    // While the stock still lacks sevens, a protected founder can die before
    // ever being chosen. Rescue an elderly sole supplier, or try another
    // productive pair after a confirmed dry spell. Keep the player's focus,
    // veto relatives, and test the actual room before changing the decision.
    auto endangered=[&](const Pair& p){
        int bits=0;
        for(Id id:{p.a,p.b})if(id&&profiles.at(id).aging==2){
            auto mask=sevenMask(*index.at(id));
            for(int i=0;i<7;++i)if(supply[i]==1)bits|=mask&(1<<i);
        }
        return bits;
    };
    // Having all seven traits somewhere in the house does not mean the
    // chosen pair can breed reliably. Keep rotating before full fixation.
    if(cfg.phased&&plan.pair.fixed<7&&plan.pair.a&&plan.complete&&w.effects&&w.rooms.size()>=2&&
       w.resources&&w.food>=plan.housed&&worstShortfall(w.rooms)<4){
        const auto old=plan.pair;
        const auto urgent=endangered(old);
        const bool stalled=dry(old)>=3;
        if(stalled)plan.dry=dry(old);
        bool rescue=false;
        if(plan.missing&&goal.empty())for(auto c:adults)if(profiles.at(c->id).aging==2)
            for(int i=0;i<7;++i)if(supply[i]==1&&c->details.genetic[i]==7)rescue=true;
        if(stalled||rescue){
            auto keep=protectTargets(old);
            std::vector<const Pair*> options;
            auto count=[](int bits){int n=0;for(;bits;bits&=bits-1)++n;return n;};
            for(auto& q:prioritized){
                // Compare like for like at a common room comfort. A tiny
                // measured chance may warrant giving up one locus after
                // repeated empty nights, with all tracked factors protected.
                bool retry=stalled&&measured&&old.attempts(0)<.02&&
                           q.attempts(0)>=.05&&expected(q)>=4*expected(old);
                if((q.a==old.a&&q.b==old.b)||dry(q)>=3||q.fixed<old.fixed-int(retry)||q.kin||
                   (old.measured()&&!q.measured())||risk(q.a,q.b)>risk(old.a,old.b)||
                   risk(q.a,q.b)>=25||!keep(q))continue;
                auto saved=endangered(q);
                bool adds=rescue&&count(saved)>count(urgent);
                if((urgent&saved)!=urgent||(!stalled&&!adds))continue;
                if(!adds&&ageRisk(q)>ageRisk(old))continue;
                if(q.cover<old.cover-int(adds||retry)||(q.cover==0&&old.cover>0))continue;
                if(stalled&&measured&&!adds&&old.attempts(0)<.02&&expected(q)<=expected(old))continue;
                options.push_back(&q);
            }
            auto size=std::min<size_t>(options.size(),32);
            std::partial_sort(options.begin(),options.begin()+size,options.end(),[&](auto x,auto y){
                auto a=count(endangered(*x)),b=count(endangered(*y));
                return a!=b?a>b:weight(*x)<weight(*y);
            });
            for(size_t i=0;i<size;++i){
                Today trial;trial.cats=plan.cats;trial.pair=*options[i];
                allocate(s,w,cfg,trial,0,false);
                if(!trial.safe||trial.nursery.empty()||burden(trial.projected)>.001)continue;
                bool ok=true;
                for(auto& [id,v]:trial.cats)if(!v.dead&&home(v.target)&&
                   !compatible(trial.projected.at(v.target),v.preserveDisease))ok=false;
                if(!ok)continue;
                plan.pair=trial.pair;
                if(stalled)plan.rested=old;
                for(Id id:{old.a,old.b})if(id!=plan.pair.a&&id!=plan.pair.b&&plan.cats.at(id).role.empty())
                    plan.cats.at(id).role="轮换留种";
                break;
            }
        }
    }
    // Preserve productive full-seven pairs, reserving half of each six-day
    // cycle for an unrelated mate once the only selected cross is high F.
    // This trial does not replace a player's skill, disease or mutation goal.
    bool outcross=false;
    if(cfg.grow&&cfg.newBlood&&cfg.complement&&cfg.autoAdmit&&cfg.phased&&!cfg.autoTeam&&
       tracked.empty()&&goal.empty()&&cfg.uses.empty()&&plan.perfect>=2&&measured&&
       plan.pair.fixed==7&&plan.complete&&!plan.rested.a&&w.effects&&w.rooms.size()==2&&
       w.resources&&w.food>=plan.housed+4&&w.defenseKnown&&!w.defense()&&!plan.remains&&
       kin.estimate(plan.pair.a,plan.pair.b)>=.125){
        std::vector<const Pair*> fresh;
        for(auto& q:candidates){
            if(q.kin||q.cover!=7||!q.fixed||dry(q)>=3||q.attempts(2)<.05||q.litter<=0||
               (genetic7(*index.at(q.a))!=7&&genetic7(*index.at(q.b))!=7)||
               kin.estimate(q.a,q.b)!=0)continue;
            fresh.push_back(&q);
        }
        plan.seekOutcross=fresh.empty();
        if(s.game_day%6<3&&!fresh.empty()){
            auto limit=std::min<size_t>(fresh.size(),16);
            std::partial_sort(fresh.begin(),fresh.begin()+limit,fresh.end(),
                [&](auto x,auto y){return weight(*x)<weight(*y);});
            for(size_t j=0;j<limit;++j){
                Today trial;trial.cats=plan.cats;trial.pair=*fresh[j];
                allocate(s,w,cfg,trial,0,false);
                if(!trial.safe||trial.nursery.empty()||burden(trial.projected)>.001)continue;
                bool ok=true;
                for(auto& [id,v]:trial.cats)if(!v.dead&&home(v.target)&&
                   !compatible(trial.projected.at(v.target),v.preserveDisease))ok=false;
                if(!ok)continue;
                plan.pair=trial.pair;outcross=true;break;
            }
        }
    }
    if(!cfg.rush&&!plan.rested.a){
        if(cfg.phased&&!w.dryPairs.empty()&&!plan.missing&&plan.priority.empty()&&plan.pair.cover<7){
            auto fresh=prioritized;
            fresh.erase(std::remove_if(fresh.begin(),fresh.end(),[&](const auto& p){return dry(p)>=3;}),fresh.end());
            twoStep(plan,fresh,adults,profiles,cfg,kin);
        }else twoStep(plan,prioritized,adults,profiles,cfg,kin);
    }
    // Try the breeding layout before committing reserve roles or selecting a
    // team. The normal allocator uses reserve flags only in its relief pass,
    // which must wait for the actual team and backup pair.
    if(plan.pair.a&&plan.complete&&!plan.nextMate&&w.effects&&w.rooms.size()>=2&&
       prioritized.size()>1&&(!w.resources||w.food>=plan.housed)&&worstShortfall(w.rooms)<4){
        auto tryPair=[&](const Pair& q,bool replace){
            Today trial;trial.cats=plan.cats;trial.pair=q;
            allocate(s,w,cfg,trial,0,false);
            if(!trial.safe||trial.nursery.empty())return false;
            if(replace){
                // Never introduce a hazard in another room to unlock a pair.
                for(auto& [id,v]:trial.cats)if(!v.dead&&home(v.target)){
                    auto& cap=trial.projected.at(v.target);
                    if(cap.net()<0||!compatible(cap,v.preserveDisease))return false;
                }
                plan.roomBlocked=plan.pair;plan.pair=q;
                plan.retainedYoung=retained(q);
                if(!plan.rested.a)plan.dry=dry(q);
            }
            plan.projected=std::move(trial.projected);plan.nursery=std::move(trial.nursery);
            plan.cats=std::move(trial.cats);plan.shifts=trial.shifts;plan.safe=true;
            return true;
        };
        if(!tryPair(plan.pair,false)){
            // Strip all occupants for a cheap necessary test. Locked and
            // deceased residents cannot be moved out to isolate a new pair.
            auto base=w.rooms;
            for(auto& c:s.cats)if(home(c.location_key)){
                if(!w.aura.count(c.id)||!w.rooms.count(c.location_key)){base.clear();break;}
                if(cfg.roomPins().count(c.id)||plan.cats.at(c.id).dead)base.erase(c.location_key);
                else if(base.count(c.location_key))base.at(c.location_key).adjust(w.aura.at(c.id),-1);
            }
            for(auto i=base.begin();i!=base.end();)
                if(i->second.count||!allowNursery(cfg.uses,i->first))i=base.erase(i);else ++i;
            const auto old=plan.pair;
            const double f=kin.estimate(old.a,old.b);
            const auto fit=compareParts(profiles.at(old.a),profiles.at(old.b),tracked);
            auto keepsGoals=protectTargets(old);
            auto covers=[&](const Pair& q){
                int x=sevenMask(*index.at(q.a)),y=sevenMask(*index.at(q.b));
                return (x|y)|((x&y)<<7);
            };
            int required=covers(old);
            std::vector<const Pair*> options;
            if(!base.empty())for(auto& q:prioritized){
                if((q.a==old.a&&q.b==old.b)||(covers(q)&required)!=required||ageRisk(q)>ageRisk(old)||
                   (old.measured()&&!q.measured())||(cfg.phased&&dry(q)>=3))continue;
                bool fits=false;
                for(auto& [key,empty]:base){
                    auto room=empty;
                    room.adjust(w.aura.at(q.a),1);room.adjust(w.aura.at(q.b),1);
                    if(nurseryOK(room,plan.cats.at(q.a).preserveDisease||plan.cats.at(q.b).preserveDisease)){
                        fits=true;break;
                    }
                }
                if(!fits)continue;
                auto next=kin.estimate(q.a,q.b);
                if((f>=0&&(next<0||next>f))||next>=.25||!keepsGoals(q))continue;
                auto parts=compareParts(profiles.at(q.a),profiles.at(q.b),tracked);
                if(parts.goals<fit.goals||parts.goalConflicts>fit.goalConflicts)continue;
                options.push_back(&q);
            }
            auto count=std::min<size_t>(32,options.size());
            std::partial_sort(options.begin(),options.begin()+count,options.end(),
                [&](auto x,auto y){return weight(*x)<weight(*y);});
            for(size_t i=0;i<count;++i)if(tryPair(*options[i],true))break;
            plan.limitedRecheck=!plan.roomBlocked.a&&options.size()>count;
        }
    }
    auto& p=plan.pair;
    if(plan.missing&&cfg.phased)plan.urgentSevens=endangered(p);
    plan.stage=!goal.empty()?"指定遗传":plan.missing?"补齐缺项":stable&&cfg.phased?"优质变异":p.fixed==7?"保持全 7":"巩固七项";
    if(together)plan.stage="组合选种";
    else if(!waiting.empty())plan.stage="分开保种";
    if(plan.nextMate)plan.stage="两代补齐";
    if(outcross&&!plan.nextMate&&kin.estimate(p.a,p.b)==0)plan.stage="全 7 引入新血";
    if(plan.nextMate)for(auto& c:s.cats)if(home(c.location_key)&&c.details.valid&&c.details.age<=1&&
       c.parents.valid&&c.parents.ids[0]&&c.parents.ids[1]&&
       (sevenMask(c)&plan.neededFromChild)==plan.neededFromChild){
        auto& v=plan.cats.at(c.id);
        if(v.dead||cfg.roomPins().count(c.id)||!profiles.count(c.id)||!profiles.at(c.id).complete||profiles.at(c.id).has("D/EternalYouth")||
           closeKin(*index.at(plan.nextMate),c))continue;
        plan.nextYoung.push_back(c.id);
        if(v.role.empty())v.role="补项幼猫";
    }
    if(p.a){
        plan.mainF=kin.estimate(p.a,p.b);
        for(Id id:{p.a,p.b})plan.cats.at(id).role="主亲本";
        const bool expand=w.rooms.size()==2&&expansionWindow(cfg,plan)&&
            (p.cover<7||plan.dry>=3)&&plan.mainF>=0&&plan.mainF<.125;
        // While a skill pair lacks e.g. luck, an equally independent
        // reserve can put the missing seven in the active room. This does
        // not assert that the game will choose either suggested pairing.
        const int absent=expand&&combineSeven&&tracked.size()==1&&p.cover<7?
            127&~(sevenMask(*index.at(p.a))|sevenMask(*index.at(p.b))):0;
        auto backupRank=[&](const Pair& q){
            int cross=std::max({risk(p.a,q.a),risk(p.a,q.b),risk(p.b,q.a),risk(p.b,q.b)});
            auto parts=stable&&cfg.phased?compareParts(profiles.at(q.a),profiles.at(q.b),tracked):PartFit{};
            // Ranking the best two cats in isolation can leave only related
            // crosses. Rank a usable quartet first. growHouse still checks
            // actual projected comfort, capacity and every pair's exact F.
            bool usable=expand&&q.measured()&&q.litter>0&&q.attempts(2)>=.05&&
                cross<13&&risk(q.a,q.b)<13&&q.a!=plan.nextMate&&q.b!=plan.nextMate;
            bool related=usable&&(kin.estimate(p.a,q.a)>0||kin.estimate(p.a,q.b)>0||
                                  kin.estimate(p.b,q.a)>0||kin.estimate(p.b,q.b)>0);
            int added=0;
            if(usable&&absent&&dry(q)<3){
                int bits=absent&(sevenMask(*index.at(q.a))|sevenMask(*index.at(q.b)));
                for(;bits;bits&=bits-1)++added;
            }
            return std::make_tuple(!usable,related,int(q.cover<7),-added,-q.cover,-q.fixed,!separate(p,q),risk(q.a,q.b),cfg.phased&&dry(q)>=3,cross,
                                   parts.goalConflicts,-parts.score,ageRisk(q),-expected(q),-q.litter,q.a,q.b);
        };
        for(auto& q:candidates){
            if(q.a==p.a||q.a==p.b||q.b==p.a||q.b==p.b||
               cfg.roomPins().count(q.a)||cfg.roomPins().count(q.b)||
               !home(index.at(q.a)->location_key)||!home(index.at(q.b)->location_key))continue;
            if(!plan.backup.a||backupRank(q)<backupRank(plan.backup))plan.backup=q;
        }
        if(plan.backup.a)plan.backupF=kin.estimate(plan.backup.a,plan.backup.b);
        // Only a second safe room may pursue another goal. Keep a full-7
        // pair available if the primary target already requires a compromise.
        if(!waiting.empty())order={goal,waiting};
        if(((cfg.phased&&cfg.focus.empty())||!waiting.empty())&&cfg.parallel&&order.size()>1&&w.rooms.size()>=3&&
           w.resources&&w.food>=plan.housed+4&&w.defenseKnown&&!w.defense()){
            for(size_t i=1;i<order.size()&&plan.secondGoal.empty();++i){
                auto& key=order[i];
                if(profiles.at(p.a).has(key)||profiles.at(p.b).has(key))continue;
                Pair best;
                auto rank=[&](const Pair& q){
                    auto parts=stable?compareParts(profiles.at(q.a),profiles.at(q.b),tracked):PartFit{};
                    return std::make_tuple(-q.draw,-q.carriers,-q.fixed,!separate(p,q),
                       risk(q.a,q.b),-skillFit(q,key),dry(q)>=3,
                       parts.goalConflicts,-parts.score,ageRisk(q),-expected(q),-q.litter,q.a,q.b);
                };
                for(auto q:candidates){
                    if(q.cover<7||q.a==p.a||q.a==p.b||q.b==p.a||q.b==p.b||
                       (p.fixed<7&&plan.backup.fixed==7&&q.fixed<7))continue;
                    auto& x=profiles.at(q.a);auto& y=profiles.at(q.b);
                    assessTarget(q,x,y,key);
                    if(!q.carriers)continue;
                    if(!best.a||rank(q)<rank(best))best=q;
                }
                if(best.a){
                    plan.backup=best;plan.backupF=kin.estimate(best.a,best.b);plan.secondGoal=key;
                }
            }
        }
        // If the main pair already covers every priority, give a confirmed
        // full-7 child a second nursery. Keep a separate reserve line at home.
        if(plan.retainedYoung&&cfg.parallel&&plan.secondGoal.empty()&&w.rooms.size()>=3&&
           w.resources&&w.food>=plan.housed+4&&w.defenseKnown&&!w.defense()&&
           plan.backup.a&&plan.backup.fixed==7&&w.recent.offspring.count(goal)){
            auto& kids=w.recent.offspring.at(goal);
            auto confirmed=[&](Id id){
                auto at=kids.find(id);auto& g=profiles.at(id);
                auto parents=index.at(id)->parents.ids;
                std::sort(parents.begin(),parents.end());
                return at!=kids.end()&&at->second==g.seed&&sharedChild(id,g.seed)&&
                    (!together||g.has(plan.companion))&&index.at(id)->parents.valid&&
                    parents==w.recent.parents&&g.has(goal);
            };
            std::map<Id,TargetSet> completeSets;
            for(auto& [id,seed]:kids){
                if(!index.count(id)||!profiles.count(id)||!confirmed(id)||!w.recent.before.count(id))continue;
                auto sets=birthSets(w.recent.before.at(id),tracked,goal,plan.companion);
                for(auto& [keys,owners]:sets){
                    if(!std::binary_search(keys.begin(),keys.end(),goal)||
                       (together&&!std::binary_search(keys.begin(),keys.end(),plan.companion))||
                       !hasSet(profiles.at(id),keys))continue;
                    bool intact=true;
                    for(auto& key:keys){
                        auto it=w.recent.offspring.find(key);
                        if(it==w.recent.offspring.end()||!it->second.count(id)||it->second.at(id)!=seed){intact=false;break;}
                    }
                    if(intact&&keys.size()>completeSets[id].size())completeSets[id]=keys;
                }
            }
            auto size=[&](Id id){return completeSets.count(id)?int(completeSets.at(id).size()):0;};
            Pair best;
            auto rank=[&](const Pair& q){
                auto parts=compareParts(profiles.at(q.a),profiles.at(q.b),tracked);
                return std::make_tuple(jointRank(q),-q.draw,-q.carriers,-parts.goals,parts.goalConflicts,
                    -skillFit(q,goal),risk(q.a,q.b),ageRisk(q),-std::max(size(q.a),size(q.b)),-expected(q),q.a,q.b);
            };
            for(auto q:candidates){
                if(q.fixed!=7||q.a==p.a||q.a==p.b||q.b==p.a||q.b==p.b||dry(q)>=3||
                   (!confirmed(q.a)&&!confirmed(q.b)))continue;
                double f=kin.estimate(q.a,q.b);
                if(f<0||f>=.25||(plan.backupF>=0&&f>plan.backupF)||ageRisk(q)>ageRisk(plan.backup))continue;
                assessTarget(q,profiles.at(q.a),profiles.at(q.b),goal);
                if(!best.a||rank(q)<rank(best))best=q;
            }
            if(best.a){
                if(separate(p,plan.backup))for(auto id:{plan.backup.a,plan.backup.b})
                    if(id!=best.a&&id!=best.b&&plan.cats.at(id).role.empty())plan.cats.at(id).role="独立血系留家";
                plan.successor=confirmed(best.a)&&size(best.a)>=size(best.b)?best.a:best.b;
                if(completeSets.count(plan.successor))plan.successorSet=completeSets.at(plan.successor);
                plan.backup=best;plan.backupF=kin.estimate(best.a,best.b);plan.secondGoal=goal;
            }
        }
        plan.mainParts=compareParts(profiles.at(p.a),profiles.at(p.b),tracked);
        if(plan.backup.a)plan.backupParts=compareParts(profiles.at(plan.backup.a),profiles.at(plan.backup.b),tracked);
        if(plan.backup.a)for(Id id:{plan.backup.a,plan.backup.b})if(plan.cats.at(id).role.empty())plan.cats.at(id).role="后备亲本";
    }
    for(auto& c:s.cats){
        auto& v=plan.cats.at(c.id);
#ifdef MK_PLAYER
        if(cfg.locked.count(c.id)&&home(c.location_key)&&!v.dead&&c.active&&!c.record_only&&
           profiles.count(c.id)&&profiles.at(c.id).complete&&profiles.at(c.id).retired&&
           !profiles.at(c.id).defended&&c.details.age>1&&!profiles.at(c.id).has("D/EternalYouth"))
            canGuard.push_back(&c);
#endif
        if(!v.role.empty()){v.reserve=true;continue;}
        auto& g=profiles.at(c.id);
        if(g.retired&&!g.defended&&c.details.age>1&&!g.has("D/EternalYouth"))canGuard.push_back(&c);
        if(w.canBox.count(c.id)&&!w.box.empty())canFight.push_back(&c);
    }
    auto better=[&](const Cat*a,const Cat*b){
        int x=plan.cats.at(a->id).power,y=plan.cats.at(b->id).power;
        return x!=y?x>y:a->id<b->id;
    };
    std::sort(canGuard.begin(),canGuard.end(),better);
    std::sort(canFight.begin(),canFight.end(),better);
    if(w.defenseKnown&&w.countdown>=0)plan.defenseBoss=defenseRoute(w.boss);
    if(w.defenseKnown&&!w.defense()){
        plan.defenders=selectTeam(canGuard,{},plan.cats,{},{},plan.defenseBoss?plan.defenseBoss->emphasis:0);
        for(int i=0;i<plan.defenders.size;++i){
            auto id=plan.defenders.ids[i];
            plan.guard.push_back(id);auto& v=plan.cats.at(id);v.role="守家后备";v.reserve=true;
        }
    }
    GraduatePool graduates{cfg,goals,w,profiles,index,plan,kin};
    if(cfg.fieldGraduate)graduates.prepare(candidates);
    std::map<Id,int> homeTraits;
    for(int stat=0;stat<7;++stat)if(supply[stat]>1&&supply[stat]+int(plan.team.size())<=4){
        bool covered=false;
        for(auto c:adults)if(c->details.genetic[stat]==7){
            auto& v=plan.cats.at(c->id);
            if(v.reserve||!w.canBox.count(c->id)){covered=true;break;}
        }
        if(!covered)for(auto c:adults)if(c->details.genetic[stat]==7)homeTraits[c->id]|=1<<stat;
    }
    if(w.defenseKnown&&plan.complete){
        auto& m=plan.mission;
        if(!w.defense())m=locateItem(w.gear,profiles,cfg.quest);
        plan.destination=w.defense()?plan.defenseBoss:route(m.selected?m.chapter:cfg.chapter);
        if(m.selected&&m.issue.empty()){
            auto item=lookupItem(cfg.quest);
            for(auto& [id,v]:plan.cats){
                if(v.dead||!profiles.count(id)||!profiles.at(id).gearKnown)continue;
                if(m.holder?m.holder==id:freeSlot(profiles.at(id),item->kind))v.combat.mask|=32;
            }
        }
        if(m.issue.empty()){
            plan.squad=safeSquad(s,w,plan,canFight,homeTraits);
            if(cfg.fieldGraduate)graduates.choose(s,canFight,homeTraits);
            if(m.selected){
                for(int i=0;i<plan.squad.size;++i){
                    auto id=plan.squad.ids[i];
                    if(plan.cats.at(id).combat.mask&32){m.wearer=id;break;}
                }
                if(!m.wearer)m.issue=m.holder?"佩戴者受保护、无法出征或队伍已满":"没有可用队员空出对应装备位";
            }
        }
        if(!m.issue.empty())plan.squad=selectTeam({},plan.team,plan.cats,{},{},plan.emphasis());
        for(int i=int(plan.team.size());i<plan.squad.size;++i){
            auto id=plan.squad.ids[i];auto& v=plan.cats.at(id);
            plan.team.push_back(id);v.role=id==plan.graduate?"毕业猫出征":w.defense()?"守家候选":"出征候选";v.reserve=true;
        }
    }
    // Once the four seats are known, look for a second full-seven pair
    // covering both requested skills. Keep the original reserve at home.
    if(together&&p.fixed==7&&plan.complete&&plan.secondGoal.empty()&&plan.backup.a&&
       cfg.parallel&&w.rooms.size()>=3&&w.resources&&w.food>=plan.housed+4&&
       w.effects&&w.defenseKnown&&!w.defense()){
        auto unavailable=[&](Id id){
            auto& c=*index.at(id);
            return id==p.a||id==p.b||!knownOrigin(c)||!w.rooms.count(c.location_key)||
                w.rooms.at(c.location_key).sum.evolution>0||profiles.at(id).aging==2||
                std::find(plan.team.begin(),plan.team.end(),id)!=plan.team.end()||
                std::find(plan.guard.begin(),plan.guard.end(),id)!=plan.guard.end();
        };
        Pair best;
        auto rank=[&](const Pair& q){
            return std::make_tuple(kin.estimate(q.a,q.b),jointRank(q),!separate(p,q),
                                   -expected(q),q.a,q.b);
        };
        for(auto& q:prioritized){
            if(q.fixed!=7||dry(q)>=3||unavailable(q.a)||unavailable(q.b))continue;
            auto f=kin.estimate(q.a,q.b);
            if(f<0||f>=.25||(plan.backupF>=0&&f>plan.backupF))continue;
            if(!best.a||rank(q)<rank(best))best=q;
        }
        if(best.a){
            for(auto id:{plan.backup.a,plan.backup.b}){
                auto& v=plan.cats.at(id);
                if(v.role=="后备亲本")v.role="留家候补";
            }
            plan.backup=best;plan.backupF=kin.estimate(best.a,best.b);
            plan.backupParts=compareParts(profiles.at(best.a),profiles.at(best.b),tracked);
            plan.secondGoal=goal;
            for(auto id:{best.a,best.b}){
                auto& v=plan.cats.at(id);
                if(!v.reserve||v.role=="目标携带"||v.role=="留家候补"||v.role=="毕业留种配偶")
                    v.role="后备亲本";
                v.reserve=true;
            }
        }
    }
    plan.retained=supply;
    plan.keepSevens();
    retainPartners(plan.lines,plan.team,plan.cats,index,profiles);
    retainPartners(plan.sharedTargets,plan.team,plan.cats,index,profiles,"组合唯一配偶");
    for(auto c:adults)if(std::find(plan.team.begin(),plan.team.end(),c->id)!=plan.team.end())
        for(int j=0;j<7;++j)plan.retained[j]-=c->details.genetic[j]==7;
    for(auto c:adults){
        auto& v=plan.cats.at(c->id);
        if(!v.reserve)for(int j=0;j<7;++j)if(plan.retained[j]==1&&c->details.genetic[j]==7){
            v.reserve=true;v.role="留家补缺";break;
        }
    }
    for(auto& c:s.cats){
        auto& v=plan.cats.at(c.id);
        if(v.reserve)continue;
        const auto& g=profiles.at(c.id);
        v.role=g.injuries?"恢复":c.details.age<=1?"幼猫":g.retired?(g.defended?"守家后退休":"退休"):"留家";
    }
    if(!plan.complete)plan.problem="部分猫资料未读全，停止自动执行";
    else if(goal=="P/SKILLSHARE")plan.problem="技能共享不进入普通被动遗传池，请关注同一只猫的另一项被动。";
    else if(!p.a)plan.problem="暂无合适配对，请检查目标、年龄、亲缘和锁定";
    else if(!w.effects||w.rooms.empty())plan.problem="房间效果或成员未核对，暂不移动";
    else if(w.rooms.size()==1&&plan.housed>2)plan.problem="当前只有一间房，无法隔离双亲";
    else {
        auto current=cfg;current.focus=goal;
        if(!plan.safe)allocate(s,w,current,plan);
        secondNursery(s,w,current,plan);
        retryDual(s,w,current,plan);
    }
    prioritizeChild(s,profiles,w,cfg,plan);
    shareLastBed(s,w,cfg,plan);
    crowdingFallback(s,w,cfg,plan);
    care(s,profiles,w,cfg,goals,plan);
    if(plan.explorer){
        plan.keepSevens();
        retainPartners(plan.lines,{plan.explorer},plan.cats,index,profiles);
        retainPartners(plan.sharedTargets,{plan.explorer},plan.cats,index,profiles,"组合唯一配偶");
    }
    plan.joint=jointParts(plan.lines,profiles,index);
    if(cfg.rush){
        if(!rapidLayout(s,profiles,w,cfg,candidates,kin,plan))shareOverflow(s,w,cfg,plan);
    }
    else {
        growHouse(s,w,cfg,kin,plan);
        shareNursery(s,profiles,w,cfg,kin,plan);
    }
    recommendVisitor(s,profiles,w,cfg,goals,supply,plan);
    // Admission precedes moves. When a proposed swap would fill the
    // only free room, also try placing the missing source first. The
    // inner pass has no outside candidates and cannot recurse.
    if(!plan.incoming&&cfg.rush&&cfg.autoAdmit&&cfg.autoCull&&!cfg.autoTeam&&
       // mkBegin rechecks the proposal after persisting the attempt.
       // Execution and seat release still reject a second attempt.
       (cfg.admitDay!=s.game_day||cfg.admitId==w.visitorId)&&
       w.visitorId&&w.outside.empty()&&w.visitorIssue.empty()&&
       w.rooms.size()>1&&cfg.uses.empty()&&plan.safe&&plan.shifts&&plan.missing&&
       !plan.holdBox&&!plan.remains&&!plan.explorer&&!returnCount(s,w)&&
       plan.cats.count(w.visitorId)&&w.aura.count(w.visitorId)){
        auto live=plan;live.projected=w.rooms;
        for(auto& c:s.cats)live.cats.at(c.id).target=c.location_key;
        Arrival row;row.id=w.visitorId;
        assessVisitor(s,profiles,w,cfg,goals,supply,live,w.entryRooms,row);
        if(row.gaps&&!row.room.empty()&&findRoom(s,row.room)){
            auto site=w;auto roster=s;auto rules=cfg;
            for(auto& c:roster.cats)if(c.id==row.id){
                c.location_key=row.room;c.location=findRoom(s,row.room)->component;
            }
            site.rooms.at(row.room).adjust(site.aura.at(row.id),1);
            site.visitorId=0;site.entryRooms.clear();rules.admitDay=s.game_day;rules.admitId=row.id;
            auto joined=planHouse(roster,profiles,site,rules,goals);
            if(joined.complete&&joined.safe&&joined.housed==plan.housed+1&&joined.pair.a&&
               (!plan.backup.a||joined.backup.a)&&joined.missing<plan.missing){
                row.reason+="，先接纳再分房";chooseArrival(plan,row);
            }
        }
    }
    return plan;
}
