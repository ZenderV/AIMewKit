// Stand-ins for the UI, never for the planner, batch checks or consent policy.
namespace mewkit::clean {struct {Id load()const{return 1;}} menuGeneration;}
namespace fixture {
using namespace mewkit;
using namespace mewkit::px;
using MKId=Id;
using MKStats=World;
using MKPlan=Today;
enum class MKBatch { None, Rooms, Team, Admit };
MKBatch executing=MKBatch::Rooms;
Roster mk;
std::map<Id,std::string> expected;
struct {
    bool failed=false;
    bool protectRetired(const RoomSnapshot&){return false;}
} playerHouse;
bool mkLiveOnly(){return false;}
struct {bool preparing=false;bool trial()const{return false;}} mkOriginCard;
struct PlayerClick {
    enum Mode {Arrange,Box} mode=Arrange;
    bool approved=false,waiting=false,cleaned=true,discard=false,inspectPending=false;
    bool guestsDone=true,placed=false,initialize=false,furnished=false;
    Id inspectId=0,liveWait=0;
    LivePlan live;
    LiveStatus liveStatus=LiveStatus::Waiting;
    std::string proof,prompt,giveWarning;
    std::set<Id> declined;
    bool current(const RoomSnapshot& s)const{return s.valid&&!s.suspended;}
    bool inspecting(Id id)const{return id==inspectId;}
    void resetPrompt(){approved=waiting=false;}
    void end(const std::string& msg){prompt=msg;}
} clickRun;
struct {
    bool rooms=false,team=false,admit=false;
    Id stableSince=0;
    bool paused=false;
    void pause(const std::string&){paused=true;}
} controller;
RoomSnapshot g_snapshot;
Options preferences;
Today today;
World world;
Profiles profiles;
struct MKDelivery {static Id identity(Id id){return profiles.at(id).seed;}};
using MKLiveStatus=LiveStatus;
Watch watch;
PlayerStudy mkStudy;
BoxForecast mkAfter;
std::string slotName,watchError;
bool mkPrefsValid=true;
struct {bool paused()const{return false;}} mkDate;
std::string mkName(Id id){return std::to_string(id);}
std::string mkFingerprint(){return clickRun.live.proof();}
void Log(const std::string&){}
#define MK_PANEL_TEST
#include "player_checks.inl"
#undef MK_PANEL_TEST
World mkWorld(const RoomSnapshot&,bool){return world;}
std::filesystem::path MKSettings(){return {};}
void MKSave(){CHECK(false);}
struct {
    void bind(const std::filesystem::path&,const std::string&){}
    void restorePure(World&,const Profiles&,int,bool){}
} mkNights;
#include "player_px_flow.inl"

void observe(PlayerStudy& h,const RoomSnapshot& s,const Profiles& g,const World& w){
    auto reader=[](Id,std::array<Id,2>&){return false;};
    h.owner=s.cat_database;h.menu=1;h.slot=w.slot;h.status=Observation::Ready;
    h.facts={};
    CHECK(rosterFacts(s,g,reader,h.facts));
    advanceRecord(h.record,h.facts,s.game_day);
}

#include "test_px_dispatch.inl"

void testOldHouse(RoomSnapshot base,Profiles plain,World real,Options cfg){
    cfg.pureParty=1;cfg.minRoster=0;
    int cases=0;
    for(int day:{3,63,1011})for(int fault=0;fault<8;++fault){
        auto s=base;auto g=plain;auto w=real;
        s.game_day=day;
        auto& c=s.cats.back();
        auto id=c.id;
        switch(fault){
            case 0:g.erase(id);break;
            case 1:c.details.valid=false;break;
            case 2:g.at(id).complete=false;break;
            case 3:g.at(id).gearKnown=false;break;
            case 4:g.at(id).seed=0;break;
            case 5:c.parents.valid=false;w.family.erase(id);break;
            case 6:c.details.age=-1;break;
            case 7:--w.rooms.at(c.location_key).count;c.location_key=w.box;c.location=11;g.erase(id);break;
        }
        const bool box=fault==7;
        PlayerStudy h;observe(h,s,g,w);
        PlanningHouse view(s,g,w);
        CHECK(view.skipped.size()==1&&view.skipped.count(id));
        CHECK(view.world.food==w.food-int(!box));
        if(!box)CHECK(roomPlaces(view.world.rooms.at(c.location_key),false)==7);
        auto prep=propose(view.cats,g,view.world,cfg,{});
        view.restore(s,prep);
        CHECK(prep.complete&&prep.cats.at(id).target==c.location_key);
        LivePlan live;Today a;
        CHECK(live.update(h,s,g,w,cfg,1,false,false,a)==LiveStatus::Ready);
        CHECK(a.pure&&a.safe&&a.complete&&a.housed==8-int(box));
        CHECK(a.cats.at(id).target==c.location_key&&a.pair.a!=id&&a.pair.b!=id);
        int total=0;
        for(auto& [k,r]:a.projected){total+=r.count;CHECK(!r.stationary&&r.count<=roomPlaces(r,false));}
        CHECK(total==a.housed);
        live.pin();
        CHECK(!live.mayRelease(id,a,cfg));
        if(a.shifts){
            Roster moves;moves.observe(s);
            CHECK(mkBuild(MKBatch::Rooms,moves,s,w,a)&&!moves.plans.count(id));
        }
        auto ids=mewkit_surplus::candidates(s,g,w,cfg,a,{});
        CHECK(std::find(ids.begin(),ids.end(),id)==ids.end());
        if(!box){
            LivePlan trip;BoxForecast after;
            CHECK(trip.update(h,s,g,w,cfg,1,false,false,a,true)==LiveStatus::Ready);
            dispatch(s,g,w,PlayerGoal(h,cfg),a,after);
            CHECK(a.playerExact&&a.team.size()==1&&a.team.front()!=id);
            CHECK(after.issue.empty()&&after.residents==7&&after.added==1);
        }
        auto ok=base;ok.game_day=day;
        observe(h,ok,plain,real);
        CHECK(live.update(h,ok,plain,real,cfg,1,false,false,a)==LiveStatus::Changed);
        live.afterDelivery();
        CHECK(live.update(h,ok,plain,real,cfg,1,false,false,a)==LiveStatus::Ready);
        CHECK(h.facts.frame.cats.count(id));
        ++cases;
    }
    // Missing data on a surplus day must not suppress every other offer.
    auto scarce=real;scarce.food=4;
    auto partial=plain;partial.erase(8);
    PlayerStudy owner;observe(owner,base,partial,scarce);
    LivePlan view;Today limited;
    CHECK(view.update(owner,base,partial,scarce,cfg,1,false,false,limited)==LiveStatus::Ready);
    auto surplus=mewkit_surplus::candidates(base,partial,scarce,cfg,limited,{});
    CHECK(!surplus.empty()&&std::find(surplus.begin(),surplus.end(),8)==surplus.end());
    std::cout<<"Old saves: "<<cases<<" partial records, occupancy, dispatch and recovery OK\n";
}

void run(RoomSnapshot s,Profiles g,World w,Options cfg){
    s.scene=10;w.slot="steamcampaign01-"+std::string(16,'a');slotName=w.slot;
    cfg.minRoster=0;
    CatLocation box;box.key=w.box;box.kind=LocationKind::Box;box.component=11;
    s.locations.push_back(box);
    testOldHouse(s,g,w,cfg);
    auto base=s;
    auto plain=g;
    int compared=0;
    for(int phase=0;phase<3;++phase)for(int trait=0;trait<4;++trait)for(int n=1;n<=4;++n){
        s=base;g=plain;
        cfg.pureParty=n;cfg.pureExtra=n;
        for(int i=0;i<phase;i++)s.cats[i].details.genetic.fill(7);
        if(trait>=2)g[2].keys.insert(twin);
        PlayerStudy h;h.record.twins=trait!=0;
        observe(h,s,g,w);
        if(trait==3){h.record.seen=39;h.record.inherited=40;}
        CHECK(int(h.record.progress().stage())==phase);
        auto expectedCfg=cfg;expectedCfg.autoAdmit=false;
        auto expectedWorld=w;
        std::set<std::string> targets;
        if(trait>=2){expectedCfg.focus=twin;targets.insert(twin);}
        if(trait==3)expectedWorld.transmittedParts.insert(twin);
        auto direct=calculate(s,g,expectedWorld,expectedCfg,targets,h.record.progress()).plan;
        LivePlan frozen;Today result;
        CHECK(frozen.update(h,s,g,w,cfg,1,false,false,result)==LiveStatus::Ready);
        CHECK(direct.complete&&direct.pure&&direct.safe&&result.pureKeep==direct.pureKeep);
        CHECK(plannedPairs(result)==plannedPairs(direct)&&result.shifts==direct.shifts);
        for(const auto& [id,v]:direct.cats)CHECK(v.target==result.cats.at(id).target);
        if(trait==2)CHECK(result.pureKeep.count(2));
        frozen.pin();
        for(Id id:result.pureKeep)CHECK(!frozen.mayRelease(id,result,cfg));
        ++compared;
    }
    std::cout<<"A/B/C: "<<compared<<" direct pureX comparisons matched\n";
    s=base;g=plain;cfg.pureParty=cfg.pureExtra=3;
    preferences=cfg;profiles=g;world=w;g_snapshot=s;
    observe(mkStudy,s,g,w);
    clickRun.guestsDone=false;CHECK(!mkUsesLivePlan());
    clickRun.guestsDone=true;CHECK(mkUsesLivePlan());
    mkLiveUpdate();CHECK(clickRun.liveStatus==LiveStatus::Ready&&today.pure&&today.safe);
    clickRun.live.pin();
    auto locked=today;
    CHECK(locked.shifts>0);
    world.rooms.at(locked.nursery).sum.stim+=12;
    mkLiveUpdate();
    CHECK(clickRun.liveStatus==LiveStatus::Ready&&plannedPairs(today)==plannedPairs(locked));
    CHECK(today.projected.at(locked.nursery).sum.stim==locked.projected.at(locked.nursery).sum.stim+12);
    Roster moves;moves.observe(s);
    CHECK(mkBuild(MKBatch::Rooms,moves,s,world,today));
    CHECK(int(moves.plans.size())==locked.shifts);
    for(auto& [id,step]:moves.plans)CHECK(step.target==locked.cats.at(id).target);
    mk=moves;expected=moves.autoSources;
    CHECK(mkChecked(s));
    auto partial=s;
    auto first=moves.plans.begin()->second;
    for(auto& cat:partial.cats)if(cat.id==first.id)cat.location_key=first.target;
    CHECK(!mkChecked(partial));
    mk.waiting=first.id;mk.ack=true;CHECK(mkChecked(partial));
    mk.ack=false;mk.confirmed[first.id]=first.target;CHECK(mkChecked(partial));
    partial.cats.pop_back();CHECK(!mkChecked(partial));
    clickRun.furnished=true;
    world.rooms.at(locked.nursery).sum.suppress=1;mkLiveUpdate();
    CHECK(clickRun.liveStatus==LiveStatus::Unsafe&&!today.complete);
    world=w;
    auto missing=w;missing.aura.erase(1);
    Today result;
    auto update=[&](const RoomSnapshot& scene,const Profiles& genes,const World& state,const Options& rules,Id menu=1){
        return clickRun.live.update(mkStudy,scene,genes,state,rules,menu,false,false,result);
    };
    CHECK(update(s,g,missing,cfg)==LiveStatus::Waiting&&!result.complete);
    CHECK(update(s,g,w,cfg,2)!=LiveStatus::Ready);
    auto other=w;other.slot="steamcampaign02-"+std::string(16,'b');
    CHECK(update(s,g,other,cfg)!=LiveStatus::Ready);
    other=w;other.rooms.erase(locked.nursery);CHECK(update(s,g,other,cfg)!=LiveStatus::Ready);
    auto rules=cfg;rules.locked.insert(1);CHECK(update(s,g,w,rules)==LiveStatus::Changed);
    auto changed=g;changed[1].seed++;CHECK(update(s,changed,w,cfg)!=LiveStatus::Ready);
    auto manual=s;manual.cats[0].location_key=s.cats.back().location_key;
    CHECK(update(manual,g,w,cfg)!=LiveStatus::Ready);
    auto move=[&](auto& cat){
        cat.location_key=locked.cats.at(cat.id).target;
        cat.location=findRoom(g_snapshot,cat.location_key)->component;
    };
    for(auto& cat:g_snapshot.cats)move(cat);
    world.rooms=locked.projected;
    observe(mkStudy,g_snapshot,g,world);
    clickRun.placed=true;mkLiveUpdate();
    CHECK(clickRun.liveStatus==LiveStatus::Ready&&today.shifts==0&&plannedPairs(today)==plannedPairs(locked));
    mkLastRooms=clickRun.live;
    mkLastRooms.boxKey=dispatchKey(g_snapshot,g,world);
    std::cout<<"D: live batches, recheck, changed conditions and completed moves OK\n";
    auto& pinned=clickRun.live;
    pinned.afterDelivery();CHECK(!pinned.pinned&&pinned.fixed.pureKeep.empty());
    CHECK(!pinned.mayRelease(1,today,cfg));
    // Put the host under food pressure to exercise actual surplus candidates.
    clickRun.placed=false;world.food=4;mkLiveUpdate();CHECK(clickRun.liveStatus==LiveStatus::Ready);
    pinned.pin();
    auto surplus=mewkit_surplus::candidates(g_snapshot,g,world,cfg,today,{});
    CHECK(!surplus.empty());
    for(auto id:surplus)CHECK(!today.pureKeep.count(id));
    auto id=surplus.front();
    const auto& cat=*findCat(g_snapshot,id);
    CHECK(pinned.mayRelease(id,today,cfg));
    // Same-day arrivals and former room bonuses do not bypass the current plan.
    CHECK(locked.pureKeep.count(id));
    auto released=[&](const Profiles& genes,const World& site){
        auto ids=mewkit_surplus::candidates(g_snapshot,genes,site,cfg,today,{});
        return std::find(ids.begin(),ids.end(),id)!=ids.end();
    };
    auto gain=world;
    auto& cap=gain.rooms.at(cat.location_key);
    cap.count=3;cap.sum.comfort=8;cap.sum.health=13;
    gain.aura.at(id).comfort=2;
    CHECK(released(g,gain));
    gain.aura.at(id).comfort=9;CHECK(!released(g,gain));
    gain.aura.at(id).comfort=0;gain.aura.at(id).health=15;CHECK(!released(g,gain));
    auto arrival=g;
    auto& entrant=arrival.at(id);
    entrant.classifyFounder(1,true);
    CHECK(released(arrival,world)&&playerReleaseWarning(cat,entrant).empty());
    auto named=cat;named.name="Bigfoot";
    CHECK(playerReleaseWarning(named,entrant)=="特殊来猫");
    CHECK(!branch_policy::fixedResident(named,entrant,world,cfg));
    entrant.appearance={1,1,44,1,1,1009};
    CHECK(playerReleaseWarning(cat,entrant)=="特殊来猫"&&released(arrival,world));
    entrant.worn={"fixture"};CHECK(!released(arrival,world));
    entrant.worn.clear();
    for(int type=0;type<3;++type){
        entrant=g.at(id);
        if(type==0)entrant.classifyFounder(1,false);
        if(type==1)entrant.keys.insert("D/EternalYouth");
        if(type==2)entrant.banned=true;
        CHECK(released(arrival,world));
        profiles.at(id)=entrant;
        const char* labels[]={"特殊来猫","永久幼猫","禁育"};
        for(int npc:{0,8}){
            CHECK(!mkGiveConsent(id,entrant.seed,npc)&&clickRun.waiting);
            CHECK(clickRun.giveWarning.find(labels[type])!=std::string::npos);
            clickRun.resetPrompt();
        }
        preferences.confirmGive=false;
        CHECK(mkGiveConsent(id,entrant.seed,0)&&!clickRun.giveWarning.empty());
        preferences.confirmGive=true;
    }
    profiles.at(id)=g.at(id);
    CHECK(mkPlayerCanGive(g_snapshot,id,g.at(id).seed));
    CHECK(!mkPlayerCanGive(g_snapshot,id,g.at(id).seed+1));
    for(Id held:today.pureKeep)CHECK(!mkPlayerCanGive(g_snapshot,held,g.at(held).seed));
    profiles.at(id).seed++;
    CHECK(!mkPlayerCanGive(g_snapshot,id,profiles.at(id).seed));
    profiles.at(id).seed--;
    auto invalid=today;invalid.pureKeep.insert(id);
    CHECK(!pinned.mayRelease(id,invalid,cfg));
    auto low=cfg;low.minRoster=today.housed;
    CHECK(!pinned.mayRelease(id,today,low));
    rules=cfg;rules.locked.insert(id);CHECK(!pinned.mayRelease(id,today,rules));
    CHECK(surplus.size()>=2);
    for(auto candidate:surplus){
        auto seed=g.at(candidate).seed;
        CHECK(mkPlayerCanGive(g_snapshot,candidate,seed));
        clickRun.declined.insert(candidate);
        CHECK(!mkPlayerCanGive(g_snapshot,candidate,seed));
        CHECK(!mkGiveConsent(candidate,seed,0)&&!clickRun.waiting);
        CHECK(!mkGiveConsent(candidate,seed,8)&&!clickRun.waiting);
    }
    clickRun.declined.clear();
    CHECK(!mkGiveConsent(id,g.at(id).seed,0)&&clickRun.waiting);
    CHECK(clickRun.giveWarning.empty());
    clickRun.approved=true;world.tasks[0].points++;
    CHECK(!mkGiveConsent(id,g.at(id).seed,0)&&controller.paused);
    clickRun.resetPrompt();preferences.confirmGive=false;
    CHECK(mkGiveConsent(id,g.at(id).seed,0));
    CHECK(!mkGiveConsent(id,g.at(id).seed,8)&&clickRun.waiting&&clickRun.discard);
    clickRun.approved=true;
    CHECK(mkGiveConsent(id,g.at(id).seed,8)&&!clickRun.approved);
    CHECK(!mkGiveConsent(id,g.at(id).seed,8));
    auto reduced=g_snapshot;
    auto site=world;
    auto& cats=reduced.cats;
    for(const auto& c:cats)if(c.id==id)site.rooms.at(c.location_key).adjust(site.aura.at(id),-1);
    cats.erase(std::remove_if(cats.begin(),cats.end(),[&](auto& c){return c.id==id;}),cats.end());
    auto nextStudy=mkStudy;observe(nextStudy,reduced,g,site);
    pinned.afterDelivery();
    CHECK(pinned.update(nextStudy,reduced,g,site,cfg,1,false,false,result)==LiveStatus::Ready);
    CHECK(result.housed==today.housed-1&&!result.cats.count(id));
    pinned.pin();
    for(Id kept:result.pureKeep)CHECK(!pinned.mayRelease(kept,result,cfg));
    std::cout<<"E: surplus protection, recipient change and single-use discard confirmation OK\n";
    preferences=cfg;world=w;world.rooms=locked.projected;
    clickRun={};clickRun.mode=PlayerClick::Box;
    mkLiveUpdate();
    CHECK(clickRun.placed&&plannedPairs(today)==plannedPairs(locked));
    CHECK(clickRun.live.fixed.team==locked.team);
    auto parent=locked.pair.a;
    auto limited=w;limited.canBox={parent};cfg.pureParty=1;cfg.allowBorrow=false;
    PlayerStudy loanStudy;observe(loanStudy,s,g,limited);
    auto loanBase=PlayerGoal(loanStudy,cfg).decide(s,g,limited).plan;
    auto offer=loanBase;BoxForecast post;
    dispatch(s,g,limited,PlayerGoal(loanStudy,cfg),offer,post);
    CHECK(!offer.playerExact&&offer.team.empty());
    cfg.allowBorrow=true;offer=loanBase;
    dispatch(s,g,limited,PlayerGoal(loanStudy,cfg),offer,post);
    CHECK(offer.playerExact&&offer.borrowed.size()==1&&playerConsent(offer,cfg,w));
    preferences=cfg;profiles=g;world=limited;g_snapshot=s;mkStudy=loanStudy;mkLastRooms={};
    clickRun={};clickRun.mode=PlayerClick::Box;mkLiveUpdate();
    CHECK(today.playerExact&&today.borrowed==offer.team);
    clickRun.live.pin();
    Roster loan;loan.observe(s);
    clickRun.waiting=true;
    CHECK(!mkBuild(MKBatch::Team,loan,s,world,today)&&loan.plans.empty());
    clickRun.resetPrompt();
    CHECK(!mkBuild(MKBatch::Team,loan,s,world,today)&&loan.plans.empty());
    clickRun.approved=true;clickRun.proof=mkFingerprint();
    CHECK(mkBuild(MKBatch::Team,loan,s,world,today)&&loan.plans.size()==1&&loan.plans.count(parent));
    world.canBox.clear();mkLiveUpdate();
    CHECK(clickRun.liveStatus==LiveStatus::Changed&&!today.complete);
    auto solo=s;
    for(auto& c:solo.cats)c.details.sex=0;
    PlayerStudy only;observe(only,solo,g,w);
    LivePlan soloPlan;
    CHECK(soloPlan.update(only,solo,g,w,cfg,1,false,false,result)==LiveStatus::NoPlan);
    CHECK(soloPlan.update(only,solo,g,w,cfg,1,false,false,result,true)==LiveStatus::Ready);
    CHECK(!result.pair.a);
    dispatch(solo,g,w,PlayerGoal(only,cfg),result,post);
    CHECK(result.playerExact&&result.team.size()==1&&result.borrowed.empty());
    auto defense=w;defense.boss="fixture";defense.countdown=0;
    CHECK(soloPlan.update(only,solo,g,defense,cfg,1,false,false,result,true)!=LiveStatus::Ready);
    std::cout<<"F: pinned crew, parent consent and defense OK\n";
    testDispatch(base,plain,w,cfg);
    testDispatchGuards(base,plain,w,cfg);
}
}
void testPxLive(mewkit::RoomSnapshot s,mewkit::Profiles g,mewkit::World w,mewkit::Options cfg){
    fixture::run(s,g,w,cfg);
}
