// Compare the real click adapter with a direct, independent core call.
void testDispatch(RoomSnapshot base,Profiles plain,World w,Options cfg){
    int total=0,exact=0,shortage=0,loans=0,declined=0;
    cfg.allowBorrow=false;cfg.autoRooms=cfg.autoCull=cfg.autoTeam=false;
    mkLastRooms={};
    for(int phase=0;phase<3;++phase)for(int trait=0;trait<4;++trait)
    for(int n=1;n<=4;++n)for(int extra=0;extra<=4;++extra){
        auto s=base;auto g=plain;
        cfg.pureParty=n;cfg.pureExtra=extra;
        for(int i=0;i<phase;i++)s.cats[i].details.genetic.fill(7);
        if(trait>=2)g[2].keys.insert(twin);
        PlayerStudy h;h.record.twins=trait!=0;
        observe(h,s,g,w);
        if(trait==3){h.record.seen=39;h.record.inherited=40;}
        CHECK(int(h.record.progress().stage())==phase);
        auto rules=cfg;rules.autoAdmit=false;
        auto state=w;std::set<std::string> targets;
        if(trait>=2){rules.focus=twin;targets.insert(twin);}
        if(trait==3)state.transmittedParts.insert(twin);
        const auto direct=calculate(s,g,state,rules,targets,h.record.progress()).plan;
        mkStudy=h;profiles=g;g_snapshot=s;world=w;preferences=cfg;
        clickRun={};clickRun.mode=PlayerClick::Box;
        mkLiveUpdate();
        CHECK(clickRun.liveStatus==LiveStatus::Ready);
        CHECK(direct.pure&&today.pureKeep==direct.pureKeep&&plannedPairs(today)==plannedPairs(direct));
        CHECK(clickRun.live.fixed.team==direct.team&&today.borrowed.empty());
        CHECK(today.playerExact==(int(direct.team.size())==n));
        if(today.playerExact){
            CHECK(today.team==direct.team);
            Roster batch;batch.observe(s);
            clickRun.approved=playerConsent(today,cfg,w);
            CHECK(mkBuild(MKBatch::Team,batch,s,w,today));
            CHECK(int(batch.plans.size())==n);
            for(auto id:direct.team)CHECK(batch.plans.at(id).target==w.box);
            ++exact;
        }else{
            CHECK(today.team.empty()&&!mkAfter.issue.empty());
            Roster batch;batch.observe(s);
            CHECK(!mkBuild(MKBatch::Team,batch,s,w,today)&&batch.plans.empty());
            ++shortage;
        }
        preferences.allowBorrow=true;
        clickRun={};clickRun.mode=PlayerClick::Box;
        mkLiveUpdate();
        CHECK(clickRun.liveStatus==LiveStatus::Ready&&clickRun.live.fixed.team==direct.team);
        if(int(direct.team.size())==n){
            CHECK(today.playerExact&&today.borrowed.empty()&&today.team==direct.team);
        }else if(today.playerExact){
            auto combined=direct.team;
            combined.insert(combined.end(),today.borrowed.begin(),today.borrowed.end());
            CHECK(combined==today.team&&int(combined.size())==n&&!today.borrowed.empty());
            std::set<Id> named;
            for(const auto& [key,pair]:plannedPairs(direct))named.insert(pair.begin(),pair.end());
            for(auto id:today.borrowed)CHECK(named.count(id)&&!(trait>=2&&id==2));
            Roster b;b.observe(s);
            CHECK(playerConsent(today,preferences,w)&&!mkBuild(MKBatch::Team,b,s,w,today)&&b.plans.empty());
            clickRun.approved=true;
            CHECK(mkBuild(MKBatch::Team,b,s,w,today)&&int(b.plans.size())==n);
            ++loans;
        }else{
            CHECK(today.team.empty()&&today.borrowed.empty()&&!mkAfter.issue.empty());
            CHECK(mkAfter.issue.find("低亲缘合格全 7")!=std::string::npos);
            // The only nominated parents form the sole low-kin full pair.
            LoanGuard guard(s,g,w,direct,trait>=2);
            CHECK(phase==2&&guard.lowPairs.size()==1&&plannedPairs(direct).size()==1);
            for(Id id:{direct.pair.a,direct.pair.b}){
                std::set<Id> away(direct.team.begin(),direct.team.end());
                away.insert(id);CHECK(!guard.safe(away));
            }
            ++declined;
        }
        ++total;
    }
    std::cout<<"G: "<<total<<" pureX dispatch comparisons, "<<exact<<" full teams, "<<shortage<<" shortages\n";
    std::cout<<"G2: borrowing on, "<<exact<<" unchanged, "<<loans<<" require consent, "<<declined<<" denied\n";
    CHECK(total==240&&exact&&shortage&&loans+declined==shortage);
}

void testDispatchGuards(RoomSnapshot s,Profiles g,World w,Options cfg){
    cfg.pureParty=1;cfg.pureExtra=4;cfg.allowBorrow=false;
    PlayerStudy h;observe(h,s,g,w);
    auto fixed=PlayerGoal(h,cfg).decide(s,g,w).plan;
    CHECK(fixed.team.size()==1);
    const auto fighter=fixed.team.front();
    auto deny=[&](const RoomSnapshot& snap,const Profiles& genes,const World& current,const Options& settings){
        auto trial=fixed;BoxForecast post;
        dispatch(snap,genes,current,PlayerGoal(h,settings),trial,post);
        CHECK(!trial.playerExact&&trial.team.empty()&&!post.issue.empty());
    };
    // One normal fighter plus one parent. A loan must never replace the fighter.
    auto restricted=w;restricted.canBox={fighter,fixed.pair.a};
    auto ask=cfg;ask.allowBorrow=true;ask.pureParty=2;
    PlayerGoal loan(h,ask);auto two=loan.decide(s,g,restricted).plan;
    CHECK(two.team==fixed.team);
    BoxForecast forecast;
    dispatch(s,g,restricted,loan,two,forecast);
    CHECK(two.playerExact&&two.team.size()==2&&two.team[0]==fighter&&two.team[1]==fixed.pair.a);
    CHECK(two.borrowed.size()==1&&two.borrowed.front()==fixed.pair.a&&playerConsent(two,ask,w));
    CHECK(forecast.safe&&forecast.added==2&&forecast.residents==6);
    auto blocked=g;blocked.at(fighter).retired=true;deny(s,blocked,w,cfg);
    blocked=g;blocked.at(fighter).injuries=1;deny(s,blocked,w,cfg);
    blocked=g;blocked.at(fighter).worn.push_back("fixture");deny(s,blocked,w,cfg);
    blocked=g;blocked.at(fighter).gearKnown=false;deny(s,blocked,w,cfg);
    auto locked=cfg;locked.locked.insert(fighter);deny(s,g,w,locked);
    auto unavailable=w;unavailable.canBox.erase(fighter);deny(s,g,unavailable,cfg);
    auto danger=w;danger.boss="fixture";danger.countdown=1;deny(s,g,danger,cfg);
    auto occupied=s;occupied.cats.back().location_key=w.box;deny(occupied,g,w,cfg);
    auto unsafe=w;unsafe.aura.at(fighter).health=4;deny(s,g,unsafe,cfg);
    auto floor=cfg;floor.minRoster=fixed.housed+1;
    auto trial=fixed;BoxForecast post;
    dispatch(s,g,w,PlayerGoal(h,floor),trial,post);
    CHECK(trial.playerExact&&playerConsent(trial,floor,w));
    for(int food:{0,1,fixed.housed-1}){
        auto shortage=w;shortage.food=food;
        PlayerGoal goal(h,cfg);
        auto boxPlan=goal.decide(s,g,shortage,true).plan;
        dispatch(s,g,shortage,goal,boxPlan,post);
        CHECK(boxPlan.playerExact&&boxPlan.team==fixed.team&&playerConsent(boxPlan,cfg,shortage));
        CHECK(shortage.food==food);
        auto homePlan=goal.decide(s,g,shortage,false).plan;
        auto expected=cfg;expected.autoAdmit=false;
        CHECK(homePlan.pureKeep==calculate(s,g,shortage,expected,{},h.record.progress()).plan.pureKeep);
    }
    auto again=[&](){
        mkStudy=h;preferences=cfg;profiles=g;world=w;g_snapshot=s;
        clickRun={};clickRun.mode=PlayerClick::Box;mkLastRooms={};mkLiveUpdate();
        CHECK(today.playerExact&&today.team==fixed.team);
        clickRun.live.pin();clickRun.approved=true;clickRun.proof=mkFingerprint();
    };
    again();profiles.at(fighter).worn.push_back("fixture");mkLiveUpdate();
    CHECK(clickRun.liveStatus!=LiveStatus::Ready&&!today.complete);
    again();world.rooms.begin()->second.sum.comfort++;mkLiveUpdate();
    CHECK(clickRun.liveStatus!=LiveStatus::Ready&&!today.complete);
    again();preferences.pureParty++;mkLiveUpdate();
    CHECK(clickRun.liveStatus!=LiveStatus::Ready&&!today.complete);
    again();++g_snapshot.game_day;mkLiveUpdate();
    CHECK(clickRun.liveStatus!=LiveStatus::Ready&&!today.complete);
    again();profiles.at(fighter).seed++;mkLiveUpdate();
    CHECK(clickRun.liveStatus!=LiveStatus::Ready&&!today.complete);
    std::cout<<"H: permission, equipment, room, age, roster floor, stale click and box guards OK\n";

    cfg.allowBorrow=true;
    auto mixed=g;
    const auto source=fixed.pair.a;
    mixed[source].keys.insert(twin);
    h.record.twins=true;observe(h,s,mixed,w);
    auto only=w;only.canBox={source};
    trial=PlayerGoal(h,cfg).decide(s,mixed,only).plan;
    dispatch(s,mixed,only,PlayerGoal(h,cfg),trial,post);
    CHECK(!trial.playerExact&&trial.team.empty());
    auto survivors=fixed;survivors.pureKeep.clear();
    for(auto& c:s.cats)survivors.pureKeep.insert(c.id);
    CHECK(!LoanGuard(s,mixed,w,survivors,true).safe({source}));
    for(auto& [id,v]:mixed)if(id!=source){v.keys.insert(twin);v.aging=1;}
    CHECK(!LoanGuard(s,mixed,w,survivors,true).safe({source}));
    mixed[source].aging=1;
    CHECK(LoanGuard(s,mixed,w,survivors,true).safe({source}));
    auto sparse=s;
    sparse.cats[0].details.genetic[3]=7;
    CHECK(!LoanGuard(sparse,g,w,survivors,false).safe({1}));
    sparse.cats[0].details.genetic.fill(7);sparse.cats[1].details.genetic.fill(7);
    CHECK(!LoanGuard(sparse,g,w,survivors,false).safe({1}));
    // Three healthy full sevens, but only the middle cat can mate with the other two.
    sparse.cats[2].details.genetic.fill(7);
    CHECK(!LoanGuard(sparse,g,w,survivors,false).safe({2}));
    CHECK(LoanGuard(sparse,g,w,survivors,false).safe({1}));
    auto rich=s;
    for(auto& c:rich.cats)c.details.genetic.fill(7);
    auto young=mixed;
    for(auto& [id,v]:young)v.aging=0;
    h.record.inherited=40;observe(h,rich,young,w);
    cfg.pureParty=3;cfg.minRoster=8;cfg.allowBorrow=false;
    auto goal=PlayerGoal(h,cfg);trial=goal.decide(rich,young,w).plan;
    CHECK(trial.pure&&trial.team.size()==3);
    auto selected=trial.team;
    dispatch(rich,young,w,goal,trial,post);
    CHECK(trial.playerExact&&trial.team==selected&&trial.borrowed.empty());
    auto lastYoung=young;
    for(auto& [id,v]:lastYoung)if(id!=selected.front())v.aging=1;
    observe(h,rich,lastYoung,w);
    auto protectedDecision=PlayerGoal(h,cfg).decide(rich,lastYoung,w);
    auto kept=protectedDecision.plan;
    const auto protectedId=selected.front();
    CHECK(kept.pureKeep.count(protectedId));
    CHECK(std::find(kept.team.begin(),kept.team.end(),protectedId)==kept.team.end());
    cfg.allowBorrow=true;
    dispatch(rich,lastYoung,w,PlayerGoal(h,cfg),kept,post);
    CHECK(std::find(kept.team.begin(),kept.team.end(),protectedId)==kept.team.end());
    auto kid=rich;
    for(auto& c:kid.cats)if(c.id==selected.front())c.details.age=1;
    trial=goal.decide(kid,young,w).plan;
    CHECK(std::find(trial.team.begin(),trial.team.end(),selected.front())==trial.team.end());
    std::cout<<"I: sole carrier, last young donor, aging, coverage, qualified pair, graduates and kitten OK\n";
}
