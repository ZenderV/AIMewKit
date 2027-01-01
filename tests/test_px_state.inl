// The test creates a separate directory and uses only synthetic identities.
void testPxState(mewkit::RoomSnapshot s,mewkit::Profiles g,mewkit::World w,
                 mewkit::Options cfg,const mewkit::Today& live){
    using namespace mewkit;
    using namespace mewkit::px;
    namespace fs=std::filesystem;
    auto dir=fs::temp_directory_path()/("AIMewKit-study-"+std::to_string(GetCurrentProcessId())+
                                       "-"+std::to_string(GetTickCount64()));
    CHECK(fs::create_directory(dir));
    const auto prefix="steamcampaign01-"+std::string(15,'0');
    const auto a=prefix+"1",b=prefix+"2";
    auto file=dir/("breeding-"+a+".txt");
    auto other=dir/("breeding-"+b+".txt");
    s.scene=10;
    auto start=s;
    PlayerStudy study;
    auto noParents=[](Id,std::array<Id,2>&){return false;};
    auto poll=[&](const std::string& slot,int menu=1,bool allowed=true){
        study.poll(s,g,dir,slot,menu,allowed,noParents);
    };
    auto read=[&](const std::string& slot){poll(slot);poll(slot);};
    read("");CHECK(study.status==Observation::Temporary&&!study.select(true));
    read("../invalid");CHECK(study.status==Observation::Temporary&&fs::is_empty(dir));
    s.suspended=true;read(a);CHECK(!study.ready());
    s.suspended=false;g[2].complete=false;
#ifdef MK_PX_LIVE
    read(a);CHECK(study.ready()&&!study.facts.frame.cats.count(2));
    CHECK(study.facts.frame.cats.count(1)&&fs::remove(file));study={};
#else
    read(a);CHECK(!study.ready());
#endif
    g[2].complete=true;poll(a);CHECK(!study.ready()&&fs::is_empty(dir));
    poll(a);CHECK(study.ready()&&!study.record.twins&&study.record.first<0);
    auto stamp=fs::last_write_time(file)-std::chrono::seconds(10);
    fs::last_write_time(file,stamp);
    read(a);CHECK(fs::last_write_time(file)==stamp&&!study.select(false));
    CHECK(study.select(true)&&study.record.seen<0);
    g[2].keys.insert(twin);read(a);
    CHECK(study.record.seen==41&&study.record.inherited<0&&study.record.first<0);
    s.game_day=42;s.cats[0].details.genetic.fill(7);read(a);
    CHECK(study.record.first==42&&study.record.pair<0);
    s.game_day=43;s.cats[1].details.genetic.fill(7);s.cats[1].parents.valid=false;
    read(a);CHECK(study.record.pair<0);
    s.cats[1].parents.valid=true;read(a);
    CHECK(study.record.pair==43&&study.facts.current.established);
    auto established=same_day::read(file);
    // Two qualified adults alone are insufficient: check compatibility and genealogy.
    auto late=s;
    late.cats[1].details.sex=late.cats[0].details.sex;
    RosterFacts incompatible;
    CHECK(rosterFacts(late,g,noParents,incompatible)&&!incompatible.current.established);
    late=s;
    for(int i=0;i<2;i++){
        late.cats[i].details.genetic.fill(6);
        late.cats[6+i].details.genetic.fill(7);
        late.cats[6+i].parents.ids={1,2};
    }
    RosterFacts siblings;
    CHECK(rosterFacts(late,g,noParents,siblings)&&!siblings.current.established);
    late.cats[6].id=17;late.cats[7].id=18;
    auto familyGenes=g;familyGenes[17]=g[7];familyGenes[18]=g[8];
    late.cats[6].parents.ids={11,12};late.cats[7].parents.ids={13,14};
    RosterFacts unknown,verified,cached;
    CHECK(rosterFacts(late,familyGenes,noParents,unknown)&&!unknown.current.established);
    int reads=0;
    auto ancestors=[&](Id,std::array<Id,2>& parents){parents={};++reads;return true;};
    CHECK(rosterFacts(late,familyGenes,ancestors,verified,&unknown)&&verified.current.established&&reads==4);
    CHECK(rosterFacts(late,familyGenes,ancestors,cached,&verified)&&cached.current.established&&reads==4);
    BreedingRecord prior;
    CHECK(BreedingRecord::decode(established,a,prior));
    CHECK(!BreedingRecord::decode(established,b,prior)&&!BreedingRecord::decode(established+"junk",a,prior));
    read(b);CHECK(study.ready()&&!study.record.twins&&study.record.first==43&&study.record.pair==43);
    CHECK(same_day::read(file)==established);
    CHECK(study.select(true)&&study.record.seen==43&&study.record.inherited<0);
    poll(a,2);CHECK(!study.ready());
    study={};read(a);CHECK(study.ready()&&study.record.twins&&study.record.first==42);
    PlayerPreview preview;
    w.slot=a;cfg.locked.insert(8);cfg.focus="legacy";w.transmittedParts.insert("legacy");
    auto before=live;
    auto compare=[&](){return study.compare(preview,s,g,w,cfg,live,"proposal",1);};
    CHECK(study.compare(preview,s,g,w,cfg,live,"proposal",2).empty());
    CHECK(compare().find("twins=1")!=std::string::npos&&compare().empty());
    CHECK(cfg.focus=="legacy"&&cfg.locked.count(8)&&w.transmittedParts.size()==1&&
          w.transmittedParts.count("legacy")&&w.decision==nullptr);
    CHECK(before.team==live.team&&before.pureKeep==live.pureKeep&&plannedPairs(before)==plannedPairs(live));
    for(const auto& item:before.cats)CHECK(item.second.target==live.cats.at(item.first).target);
    CHECK(same_day::read(file)==established);
    s.game_day=44;
    auto kid=s.cats.back();kid.id=9;kid.details.age=1;kid.parents.ids={1,2};
    s.cats.push_back(kid);g[9]=g[2];g[9].seed=309;
    RosterFacts morning;
    CHECK(rosterFacts(s,g,noParents,morning));
    auto rejects=[&](BreedingRecord copy,RosterFacts facts){
        advanceRecord(copy,facts,44);CHECK(copy.inherited<0);
    };
    auto change=morning;change.frame.cats.at(2).seed++;rejects(prior,change);
    change=morning;change.frame.cats.at(9).young=false;rejects(prior,change);
    change=morning;change.frame.cats.at(9).parents={1,3};rejects(prior,change);
    change=morning;change.frame.cats.at(9).parents={2,5};rejects(prior,change);
    change=morning;change.frame.day=45;rejects(prior,change);
    auto old=prior;old.recent.cats[9]=morning.frame.cats.at(9);rejects(old,morning);
    read(a);CHECK(study.record.inherited==44&&study.facts.carriers==2);
    s.cats[1].details.genetic.fill(6);g[2].keys.clear();g[9].keys.clear();++s.game_day;
    read(a);CHECK(study.record.pair==43&&!study.facts.current.established);
    CHECK(study.facts.carriers==0&&study.record.inherited==44);
    study={};read(a);CHECK(study.record.inherited==44&&study.record.pair==43);
    CHECK(study.select(false)&&study.record.first==42&&study.record.pair==43&&
          study.record.seen<0&&study.record.inherited<0);
    CHECK(compare().empty()); // Newborn details have arrived before its room effects.
    w.aura[9]={};w.family[9]=kid.parents.ids;
    auto refreshed=planHouse(s,g,w,cfg,{});
    CHECK(refreshed.complete);
    CHECK(study.compare(preview,s,g,w,cfg,refreshed,"refresh",1).find("twins=0")!=std::string::npos&&preview.history.established);
    CHECK(study.select(true)&&study.record.seen<0&&study.record.inherited<0);
    CHECK(study.compare(preview,s,g,w,cfg,refreshed,"refresh",1).find("twins=1 carriers=0")!=std::string::npos);
    auto future=same_day::read(file);
    s=start;read(a);CHECK(study.status==Observation::Rewind&&!study.select(false)&&compare().empty());
    CHECK(same_day::read(file)==future);
    CHECK(study.restart()&&study.ready()&&study.record.twins&&study.record.pair<0&&study.record.first<0);
    poll(a,1,false);CHECK(!study.ready());
    CHECK(same_day::write(other,"broken"));read(b);
    CHECK(study.status==Observation::Damaged&&!study.select(false)&&same_day::read(other)=="broken");
    study={};for(int i=0;i<2;i++)study.poll(s,g,dir/"missing",a,1,true,noParents);
    CHECK(study.status==Observation::WriteFailed);
    CHECK(fs::remove(file)&&fs::remove(other)&&fs::remove(dir));
    std::cout<<"breeding history, isolated goals, inheritance and shadow comparison OK\n";
}
