// Synthetic house only. No reads or writes to the player's save.
void testPxPreview(){
    using namespace mewkit;
    RoomSnapshot s; World w; Profiles g; Options cfg;
    s.valid=s.in_house=true;s.game_day=41;s.cat_database=1;
    w.slot="fixture";w.food=99;w.resources=w.effects=w.defenseKnown=true;w.box="box:0";
    cfg.autoRooms=cfg.rush=cfg.newBlood=cfg.autoCull=cfg.autoAdmit=cfg.complement=cfg.autoBatch=true;
    cfg.minRoster=0;
    for(int j=0;j<2;++j){
        CatLocation loc;loc.kind=LocationKind::Room;
        loc.key=j?"room:Attic":"room:Floor1_Large";loc.component=j+1;
        s.locations.push_back(loc);
        auto& room=w.rooms[loc.key];room.count=4;room.sum.comfort=4;room.sum.stim=j*7;
        for(int i=0;i<4;++i){
            Cat c;c.id=1+i+4*j;c.component=100+c.id;c.location_key=loc.key;c.location=j+1;
            c.active=c.details.valid=c.parents.valid=true;c.details.age=4;c.details.sex=i%2;
            c.details.inbreeding=0;c.details.genetic.fill(6);c.details.real.fill(6);
            auto& v=g[c.id];v.complete=v.gearKnown=true;v.seed=300+c.id;
            v.libido=v.fertility=1;v.preferenceSex=2;v.mateCharm=6;
            w.family[c.id]={};w.canBox.insert(c.id);w.aura[c.id]={};s.cats.push_back(c);
        }
    }
    px::PlayerPreview preview;
    auto initial=planHouse(s,g,w,cfg,{});
    CHECK(initial.complete);
#ifdef _WIN32
    testPxState(s,g,w,cfg,initial);
#ifdef MK_PX_LIVE
    testPxLive(s,g,w,cfg);
    testPx2(s,g,w,cfg);
#endif
#endif
    auto incomplete=s;
    Cat outside;outside.id=99;outside.location=99;outside.location_key="pipe:0";
    incomplete.cats.push_back(outside);
    CHECK(preview.observe(incomplete,g,w,cfg,{},initial,"first").empty());
    CHECK(preview.day==-1);
    CHECK(!preview.observe(s,g,w,cfg,{},initial,"first").empty());
    CHECK(preview.history.stage()==px::Stage::Opening);
    CHECK(preview.observe(s,g,w,cfg,{},initial,"first").empty());
    s.cats[0].details.genetic.fill(7);
    CHECK(!preview.observe(s,g,w,cfg,{},initial,"first-seven").empty());
    CHECK(preview.history.stage()==px::Stage::Transition);
    s.cats[1].details.genetic.fill(7);
    auto missing=w;missing.family.erase(2);
    CHECK(!px::observeRoster(s,g,missing,{}).established);
    CHECK(!preview.observe(s,g,w,cfg,{},initial,"first-pair").empty());
    CHECK(preview.history.stage()==px::Stage::Established);
    cfg.locked.insert(8);
    g[2].keys.insert(px::twin);cfg.focus=px::twin;
    auto live=planHouse(s,g,w,cfg,{});
    auto before=live;
    auto test=px::calculate(s,g,w,cfg,{},preview.history);
    CHECK(test.plan.pure&&test.plan.safe&&test.plan.pureKeep.count(8));
    CHECK(std::find(test.plan.team.begin(),test.plan.team.end(),8)==test.plan.team.end());
    CHECK(!preview.observe(s,g,w,cfg,{},live,"locked").empty());
    CHECK(w.decision==nullptr&&w.transmittedParts.empty()&&cfg.locked.count(8));
    CHECK(before.team==live.team&&before.pureKeep==live.pureKeep&&
          px::plannedPairs(before)==px::plannedPairs(live));
    for(const auto& item:before.cats)CHECK(item.second.target==live.cats.at(item.first).target);
    s.cats[1].details.genetic.fill(6);
    preview.observe(s,g,w,cfg,{},live,"lost");
    CHECK(preview.history.established);
    --s.game_day;
    preview.observe(s,g,w,cfg,{},live,"rewind");
    CHECK(preview.history.stage()==px::Stage::Transition);
    s.cats[0].details.genetic.fill(6);
    s.cat_database=2;
    preview.observe(s,g,w,cfg,{},live,"other");
    CHECK(preview.history.stage()==px::Stage::Opening);
    std::cout<<"shared preview OK\n";
}
