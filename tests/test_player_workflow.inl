// Stand-ins only for host dependencies. The generated includes come from the
// same click state, ready checks, player cycle and batch setup as the DLL.
#include "cleaning.hpp"
#include "cat_actions.hpp"
#include "campaign.hpp"
#include "ledger.hpp"
#include "replace_file.hpp"
namespace roomcats {
std::vector<NpcChoice> CatNpcChoices(const RoomSnapshot&,std::uint64_t){
    return {{6,"Organ Grinder",true,"",false}};
}
bool QueueCatAction(const RoomSnapshot&,std::uint64_t id,CatActionKind kind,int npc,const std::string& marker){
    CHECK(id==2&&kind==CatActionKind::Donate&&npc==6&&marker=="remains:302");
    return true;
}
bool HasPendingCatMove(){return false;}
std::vector<MoveChoice> CatMoveChoices(const RoomSnapshot& s,std::uint64_t){
    std::vector<MoveChoice> result;
    for(auto& place:s.locations)result.push_back({place,true,false,{}});
    return result;
}
}
namespace mewkit::overnight {
struct {
    bool held=false,mutationProbe=false;
    bool awaitingReview(int)const{return false;}
    bool finished()const{return false;}
} run;
}
namespace uiTest {
using MKId=Id;
using MKStats=World;
using MKPlan=Today;
using workflow::Timeout;
ULONGLONG tickNow=10,g_last_poll=0;
#define GetTickCount64() tickNow
#define MK_PANEL_TEST
RoomSnapshot g_snapshot;
Options preferences;
Profiles profiles;
World world;
Today today;
BoxForecast mkAfter;
px::PlayerStudy mkStudy;
Id profileDb=1;
unsigned profileMenu=1;
std::string slotName,watchError,mkPendingGuests;
bool mkPrefsValid=true,mkReview=false,mkStop=false;
int mkPage=0;
struct {bool preparing=false;} mkOriginCard;
struct {bool failed=false,rewound=false;int latest=0;std::string slot;bool paused(){return rewound;}} mkDate;
struct {std::set<std::string> goals;} watch;
void Log(const std::string&){}
bool mkLiveOnly(){return slotName.empty();}
int saved=0;
void MKSave(){++saved;}
#include "fixture_click.inl"
enum class MKBatch {None,Team,Admit,Rooms};
MKBatch executing=MKBatch::None,proposal=MKBatch::None;
Roster mk;
std::map<Id,std::string> expected;
std::map<std::string,Capacity> predicted;
struct {
    int admitDay=-1;
    bool rooms=false,team=false,admit=false;
    std::string slot,note,fingerprint;
    Id owner=1;unsigned generation=1;
    ULONGLONG updated=0,stableSince=0;
    void pause(const std::string& why){clickRun.end(why);}
} controller;
struct {
    Id owner=0,id=0,seed=0;
    int day=-1,npc=-1;
    std::string slot;
    ULONGLONG deadline=0;
    bool done=false,failed=false;
} mkRemains;
std::string mkSaveBase;
std::filesystem::path MKSettings(){return "settings.txt";}
#include "player_house.inl"
struct {void add(int,const std::string&) {}} mkJournal;
struct {
    bool armed=false,pending=false,interrupted=false;
    std::string note;
    struct {struct {int npc=0;} offer;} receipt;
    void stop(const std::string&){armed=false;}
} delivery;
#include "player_px_flow.inl"
#include "fixture_ready.inl"
#include "fixture_batch.inl"
bool mkDefenseSwitch(){return false;}
std::string mkTeam(const std::vector<Id>& ids){return std::to_string(ids.size());}
std::string mkFingerprint(){return clickRun.live.proof();}
#include "remains.inl"
bool mkDeliveryBlocked=false;
std::string mkDeliveryStatus;
int surplusCalls=0;
bool mkSurplus(ULONGLONG){++surplusCalls;return false;}
bool acknowledge=false;
void mkDeliveryCheck(){if(acknowledge)delivery.pending=false;}
void mkUpdate(bool){
    if(mkUsesLivePlan())mkLiveUpdate();
    else {today={};today.complete=true;}
}
bool mkArrangeFurniture(ULONGLONG){
    if(preferences.furnish&&!clickRun.furnished)clickRun.furnished=true;
    return false; // Actual solver, scans and per-step receipts tested in click().
}
bool mkPrepare(MKBatch kind){
    if(!mkBuild(kind,mk,g_snapshot,world,today))return false;
    proposal=kind;return true;
}
bool mkBegin(bool){
    executing=proposal;auto sources=mk.autoSources;
    CHECK(mk.start(g_snapshot));
#include "fixture_setup.inl"
    return true;
}
void tick(bool open=false){
    tickNow+=1000;
    auto& ctl=controller;auto& s=g_snapshot;
#include "fixture_cycle.inl"
}
#undef MK_PANEL_TEST
#undef GetTickCount64

void observe(){
    mkStudy.slot=slotName;mkStudy.menu=profileMenu;mkStudy.owner=profileDb;
    mkStudy.status=px::Observation::Ready;mkStudy.facts={};
    CHECK(px::rosterFacts(g_snapshot,profiles,[](Id,std::array<Id,2>&){return false;},mkStudy.facts));
    px::advanceRecord(mkStudy.record,mkStudy.facts,g_snapshot.game_day);
}
void reset(int rooms,int phase){
    clickRun={};mkLastRooms={};mkStudy={};mk={};world={};profiles.clear();
    preferences={};preferences.minRoster=0;preferences.allowBorrow=false;
    controller={};mkDate={};delivery={};acknowledge=false;
    clean::state.reset();clean::state.bind(profileDb);clean::menuGeneration=profileMenu;
    g_snapshot={};auto& s=g_snapshot;
    s.valid=s.in_house=true;s.game_day=41;s.cat_database=profileDb;s.scene=10;
    slotName=mkDate.slot=controller.slot=world.slot="steamcampaign01-"+std::string(16,'d');
    world.food=99;world.effects=world.resources=world.defenseKnown=true;world.box="box:0";
    const char* names[]={"Floor1_Large","Attic","Floor1_Small","Floor2_Large","Floor2_Small"};
    for(int i=0;i<rooms;++i){
        CatLocation loc;loc.kind=LocationKind::Room;loc.component=i+1;
        loc.key=std::string("room:")+names[i];s.locations.push_back(loc);
        auto& cap=world.rooms[loc.key];cap.sum.comfort=4;cap.sum.stim=i*7;
    }
    CatLocation box;box.key=world.box;box.kind=LocationKind::Box;box.component=99;s.locations.push_back(box);
    for(int i=0;i<8;++i){
        Cat c;c.id=i+1;c.component=100+c.id;c.location_key=s.locations[i/4].key;c.location=1+i/4;
        c.active=c.details.valid=c.parents.valid=true;c.details.age=4;c.details.sex=i%2;
        c.details.inbreeding=0;c.details.genetic.fill(i<phase?7:6);c.details.real.fill(6);
        auto& v=profiles[c.id];v.complete=v.gearKnown=true;v.seed=300+c.id;
        v.libido=v.fertility=1;v.preferenceSex=2;v.mateCharm=6;
        if(phase==3&&i==0)v.keys.insert(px::twin);
        world.family[c.id]={};world.canBox.insert(c.id);world.aura[c.id]={};
        ++world.rooms.at(c.location_key).count;s.cats.push_back(c);
    }
    mk.observe(s);mkStudy.record.twins=phase==3;observe();
}
void enqueue(bool box){
    clickRun={};auto& r=clickRun;
    r.mode=box?PlayerClick::Box:PlayerClick::Arrange;
    r.requested=r.choices();r.starting=true;
    r.slot=slotName;r.db=profileDb;r.scene=g_snapshot.scene;r.generation=g_snapshot.generation;
    r.menu=profileMenu;r.day=g_snapshot.game_day;r.expires=tickNow+6000;
}
void start(bool box){
    enqueue(box);
    CHECK(mkPlayerReady(false));
}
std::string message(){return workflow::status(clickRun,delivery.pending,false,preferences.confirmGive);}
void run();
}

namespace uiTest {
void finish(){
    CHECK(mk.running);
    // Simulate the native destination reads, then use the real finish branch.
    for(const auto& [id,step]:mk.plans){
        for(auto& c:g_snapshot.cats)if(c.id==id){
            c.location_key=step.target;c.location=findPlace(g_snapshot,step.target)->component;
        }
        mk.history.push_back(step);
        clickRun.flow.moved(mk.history.size(),tickNow);
        CHECK(message().find(std::to_string(mk.history.size())+" / "+std::to_string(mk.total))!=std::string::npos);
    }
    bool ok=true;
    mk.plans.clear();mk.running=false;
    world.rooms=predicted;observe();
    controller.note="已核对，请手动出发";
#include "fixture_finish.inl"
}
void blockedRoom(){
    reset(2,0);
    auto& room=world.rooms.at("room:Floor1_Large");
    world.rooms.at("room:Attic").sum.comfort=0;
    auto idol=item(4,"special_fightidol");
    idol.room="Floor1_Large";idol.grid=1;idol.actor=104;idol.x=-10;idol.y=-11;
    auto couch=item(5,"special_comfortidol");
    couch.room=idol.room;couch.grid=1;couch.actor=105;couch.x=-7;couch.y=-11;
    f::Job job;job.items={idol,couch};
    room.sum.comfort=5;
    room.sum.add(decor::catalog().at(idol.key).value);
    CHECK(roomPlaces(room,false)==0);
    CHECK(pf::blocker(idol,world,mkStudy.record.history));
    CHECK(!pf::blocker(couch,world,mkStudy.record.history));
    auto suppressed=world;
    auto blocker=idol;
    blocker.key="special_suppressoridol";
    suppressed.rooms.at("room:Floor1_Large").sum.add(decor::catalog().at(blocker.key).value);
    CHECK(pf::blocker(blocker,suppressed,mkStudy.record.history));
    auto rare=item(11,"set_sewer_sink");rare.room=idol.room;rare.flags=2;
    auto unhealthy=world;unhealthy.rooms.at("room:"+rare.room).sum.health=-2;
    CHECK(pf::blocker(rare,unhealthy,mkStudy.record.history));
    auto stock=idol;stock.room.clear();
    CHECK(!pf::blocker(stock,world,mkStudy.record.history));
    preferences.rush=preferences.phased=preferences.newBlood=preferences.complement=true;
    std::string warning;
    auto replay=pf::repair(g_snapshot,profiles,world,mkStudy,preferences,job,warning);
    CHECK(replay.mode=="repair"&&warning=="混沌雕像");
    CHECK(replay.steps.size()==1&&replay.steps[0].id==4&&replay.steps[0].room.empty());
    CHECK(pf::equal(replay.finalRows.at(5),couch)&&roomPlaces(room,false)==0);
    CHECK(pf::repair(g_snapshot,profiles,world,mkStudy,preferences,{},warning).steps.empty());
    for(auto& cat:g_snapshot.cats)cat.details.sex=0;
    observe();
    CHECK(pf::repair(g_snapshot,profiles,world,mkStudy,preferences,job,warning).steps.empty());
    start(false);clickRun.flow.planned();clickRun.pf.plan=replay;clickRun.pf.ready=true;
    clickRun.flow.blockers="混沌雕像";
    CHECK(message().find("正在收起混沌雕像")!=std::string::npos);
    clickRun.flow.repaired=true;clickRun.flow.complete=true;clickRun.end("布置完成");
    CHECK(message().find("已收起影响繁育的混沌雕像")!=std::string::npos);
    std::cout<<"Blocked room: remove fight idol only, preview, warning and unrelated failures OK\n";
}
void returnLocks(){
    reset(2,0);
    profiles[1].retired=profiles[2].retired=true;
    profiles[2].dead=true;
    CHECK(preferences.autoLockRetired&&playerHouse.protectRetired(g_snapshot));
    CHECK(preferences.locked==std::set<Id>{1});
    preferences.autoLockRetired=false;
    profiles[3].retired=true;
    CHECK(!playerHouse.protectRetired(g_snapshot)&&preferences.locked==std::set<Id>{1});
    playerHouse.setLock(1,false);
    preferences.autoLockRetired=true;
    CHECK(playerHouse.protectRetired(g_snapshot)&&preferences.locked==std::set<Id>{3});
}
void lockedRemains(){
    reset(2,0);
    preferences.locked={1,2};
    preferences.autoRooms=preferences.autoRemains=true;
    start(false);clickRun.cleaned=true;
    CHECK(!mkClearRemains(tickNow)&&!mkRemains.id);
    profiles[2].dead=true;
    CHECK(mkClearRemains(tickNow)&&mkRemains.id==2&&mkRemains.npc==6);
    CHECK(preferences.locked.count(1)&&preferences.locked.count(2));
    mkRemains={};
}
void receiptChecks(){
    reset(4,2);
    auto& task=world.tasks[2];
    task={"tink_max_repeating_quick",1,10,true,true,true,false};
    // Real files in the fixture's private working directory. A refused first
    // submission leaves no file. Later refusals must preserve all earlier receipts.
    const auto dir=std::filesystem::current_path()/"rejected-receipts";
    CHECK(std::filesystem::create_directory(dir));
    Receipt r;
    r.capture(g_snapshot,world,{100,2},999);
    CHECK(ledger::write(dir,r,false));
    auto other=r;other.seed++;
    CHECK(!ledger::withdrawRejected(dir,other));
    CHECK(ledger::read(dir,r.slot,r.day).state==ledger::Status::Pending);
    CHECK(ledger::withdrawRejected(dir,r));
    CHECK(ledger::read(dir,r.slot,r.day).state==ledger::Status::Empty);
    CHECK(ledger::write(dir,r,false)&&ledger::write(dir,r,true));
    CHECK(!ledger::withdrawRejected(dir,r));
    r.capture(g_snapshot,world,{101,8},888);
    CHECK(ledger::write(dir,r,false));
    r.sent=true;CHECK(!ledger::withdrawRejected(dir,r));r.sent=false;
    CHECK(ledger::withdrawRejected(dir,r));
    auto prior=ledger::readDay(dir,r.slot,r.day);
    CHECK(prior.entries.size()==1&&prior.last().state==ledger::Status::Verified&&prior.has(100));
    CHECK(ledger::write(dir,r,false)&&ledger::write(dir,r,true));
    auto first=ledger::row({100,2},task,false,999);
    auto complete=first+ledger::row({100,2},task,true,999);
    auto two=ledger::parseDay(complete+"pending 101 8 discard 0 888\nverified 101 8 discard 0 888\n");
    CHECK(two.entries.size()==2&&two.blocking(g_snapshot,world)==&two.entries.front());
    task.points++;
    CHECK(!two.blocked(g_snapshot,world));
    g_snapshot.cats.emplace_back().id=100;
    CHECK(two.blocking(g_snapshot,world)==&two.entries.front());
    g_snapshot.cats.pop_back();
    for(const auto& raw:{first,complete+complete,first+"verified"})
        CHECK(ledger::parseDay(raw).blocked(g_snapshot,world));
}
void playerRegressions(){
    using px::LiveStatus;
    auto house=[](int rooms,int count){
        reset(rooms,8);
        preferences.rush=preferences.phased=preferences.newBlood=preferences.complement=true;
        preferences.minRoster=12;preferences.pureExtra=3;preferences.pureParty=2;
        for(auto& [key,cap]:world.rooms){cap.count=0;cap.sum.comfort=5;}
        auto& s=g_snapshot;
        for(int i=0;i<count;++i){
            if(i>=8){
                auto c=s.cats[i%8];c.id=i+1;c.component=100+c.id;
                profiles[c.id]=profiles.at(1);profiles[c.id].seed=300+c.id;
                world.family[c.id]={};world.aura[c.id]={};world.canBox.insert(c.id);
                s.cats.push_back(c);
            }
            auto& c=s.cats[i];auto& loc=s.locations[(i/4)%rooms];
            c.location_key=loc.key;c.location=loc.component;
            ++world.rooms.at(loc.key).count;
        }
        world.crossed=true;
        mkStudy.record.history.active=rooms>=4;
    };
    auto& s=g_snapshot;auto& h=mkStudy.record.history;
    auto plan=[&](px::LivePlan& live,bool box=false){
        observe();
        return live.update(mkStudy,s,profiles,world,preferences,profileMenu,false,!box,today,box);
    };
    for(bool goal:{false,true}){
        house(4,37);
        if(goal){h.targets.goals={{2,759}};profiles[2].pfParts[2]=759;profiles[2].keys.insert(px::twin);}
        px::LivePlan live;
        CHECK(plan(live)==LiveStatus::Ready&&!today.safe&&!today.shifts&&today.team.empty());
        live.pin();
        CHECK(std::any_of(s.cats.begin(),s.cats.end(),[&](auto& c){return live.mayRelease(c.id,today,preferences);}));
        CHECK(!goal||!live.mayRelease(2,today,preferences));
        live.afterDelivery();
        --world.rooms.at(s.cats.back().location_key).count;s.cats.pop_back();
        CHECK(plan(live)==LiveStatus::Ready&&today.safe);
    }
    house(3,16);h.targets.goals={{2,759}};
    profiles[8].keys.insert("D/EternalYouth");profiles[8].slots=1;
    preferences.locked.insert(8);s.cats.back().details.genetic.fill(1);
    for(Id id:{8,16}){profiles[id].pfParts[2]=759;profiles[id].keys.insert(px::twin);}
    px::LivePlan keep;
    CHECK(plan(keep)==LiveStatus::Ready&&today.pureKeep.count(16));
    CHECK(!px2::preserves(s,profiles,h.targets.goals,{8},false));
    for(bool loans:{false,true}){
        house(4,12);preferences.allowBorrow=loans;
        px::LivePlan trip;
        CHECK(plan(trip,true)==LiveStatus::Ready);
        std::set<Id> parents;
        for(auto& [key,p]:px::plannedPairs(today))parents.insert(p.begin(),p.end());
        world.canBox={*parents.begin()};
        for(auto& c:s.cats)if(!parents.count(c.id)){world.canBox.insert(c.id);break;}
        CHECK(plan(trip,true)==LiveStatus::Ready&&today.team.size()==1);
        auto first=today.team.front();
        px::dispatch(s,profiles,world,px::PlayerGoal(mkStudy,preferences),today,mkAfter);
        if(loans)CHECK(today.playerExact&&today.team.size()==2&&today.team.front()==first&&today.borrowed.size()==1);
        else CHECK(!today.playerExact&&today.team.empty()&&mkAfter.issue.find("1 / 2")!=std::string::npos);
    }
    for(bool active:{false,true}){
        house(4,8);h.active=active;preferences.pureParty=1;
        for(auto& c:s.cats)c.details.sex=0;
        h.targets.goals={{2,759}};profiles[1].pfParts[2]=759;profiles[1].keys.insert(px::twin);
        px::LivePlan trip;
        CHECK(plan(trip,true)==LiveStatus::Ready);
        px::dispatch(s,profiles,world,px::PlayerGoal(mkStudy,preferences),today,mkAfter);
        CHECK(today.playerExact&&today.team.size()==1&&today.team.front()!=1);
    }
    house(2,8);world.food=world.limit=180;
    px::LivePlan setup;
    CHECK(plan(setup)==LiveStatus::Ready);
    setup.pin();setup.liftedFood=180;
    for(int cap:{140,100,140,180}){
        world.food=world.limit=cap;
        CHECK(plan(setup)==LiveStatus::Ready);
    }
    world.food--;
    CHECK(plan(setup)==LiveStatus::Changed);
    std::cout<<"Overflow, permanent kittens, mixed loans, no-pair dispatch and cabinet limits OK\n";
}
void playerChecks(){
    playerRegressions();
    receiptChecks();
    reset(4,2);
    PlayerHouse legacy;
    legacy.load();
    // HOUSE3 stored a per-cat arrival day between the lock and current flags.
    std::ofstream(legacy.path)<<"HOUSE3 1 12 3 3 1 1 1 2\n"
        <<"1 301 0 41 1 0\n2 302 1 41 1 0\nEND\n";
    legacy.load();
    CHECK(!legacy.failed&&legacy.cats.size()==2);
    CHECK(legacy.restore(g_snapshot)&&preferences.locked==std::set<Id>{2});
    CHECK(!preferences.admitted(g_snapshot.game_day,1));
    legacy.save(g_snapshot);
    PlayerHouse reread;reread.load();
    CHECK(!reread.failed&&reread.cats.at(legacy.tag(2)).locked);
    start(false);
    clickRun.giveWarning="猫咪 1 · 永久幼猫";
    delivery.pending=acknowledge=true;
    tick();
    CHECK(clickRun.flow.deliveryNote.find("已投送 · 猫咪 1 · 永久幼猫")!=std::string::npos);
    CHECK(clickRun.giveWarning.empty()&&clickRun.given==1);
    for(int change=0;change<6;change++){
        reset(4,2);auto key=slotName;
        slotName=mkDate.slot=controller.slot=world.slot="";
        enqueue(change==2||change==4);CHECK(!mkPlayerReady(false)&&clickRun.mode);
        tickNow+=1000;slotName=mkDate.slot=controller.slot=world.slot=key;
        if(change==1)preferences.confirmGive=false;
        if(change==2)preferences.pureParty=1;
        if(change==3)preferences.furnish=false;
        if(change==4)preferences.furnish=preferences.confirmGive=false;
        if(change==5)preferences.allowBorrow=true;
        const bool proceed=change==0||change>=4;
        CHECK(mkPlayerReady(false)==proceed);
        CHECK(bool(clickRun.mode)==proceed);
        if(!proceed)CHECK(message().find("设置已更新")!=std::string::npos);
    }
    for(int i=0;i<2;i++){
        reset(4,2);
        if(i){world.boss="boss";world.countdown=0;}
        else profiles[2].dead=true;
        start(true);for(int j=0;j<15&&clickRun.mode;j++)tick();
        CHECK(!clickRun.mode&&message().find(i?"守家":"遗体")!=std::string::npos);
    }
    for(int i=0;i<4;i++){
        reset(4,2);surplusCalls=0;mkDeliveryBlocked=true;mkDeliveryStatus="NPC #3";
        if(i==1)world.effects=false;
        if(i==2)world.defenseKnown=false;
        if(i==3)world.resources=false;
        start(false);tick();clean::state.completed++;clean::state.once=false;
        for(int j=0;j<30&&clickRun.mode;j++){tick();if(mk.running)finish();}
        CHECK(!clickRun.mode&&surplusCalls==0);
        const char* why[]={"NPC #3","房间效果","守家状态","口粮"};
        CHECK(message().find(why[i])!=std::string::npos);
        CHECK(clickRun.flow.complete==(i==0));
        if(!i)CHECK(clickRun.flow.shifted>0);
        mkDeliveryBlocked=false;mkDeliveryStatus.clear();
    }
    for(int i=0;i<5;i++){
        reset(4,2);start(false);clickRun.cleaned=clickRun.guestsDone=true;
        tick();CHECK(clickRun.liveStatus==MKLiveStatus::Ready);clickRun.live.pin();
        if(i!=1)clickRun.live.storageFood=world.food;
        world.food+=(i==2?-1:1);
        if(i==3)preferences.locked.insert(1);
        if(i==4)clickRun.furnished=true;
        mkLiveUpdate();
        CHECK(clickRun.liveStatus==(i?MKLiveStatus::Changed:MKLiveStatus::Ready));
        if(!i){world.food++;mkLiveUpdate();CHECK(clickRun.liveStatus==MKLiveStatus::Changed);}
    }
    reset(2,0);
    preferences.pureParty=1;world.food=0;
    start(true);
    for(int j=0;j<12&&clickRun.mode&&!clickRun.waiting;++j)tick();
    CHECK(clickRun.waiting&&!mk.running&&clickRun.prompt.find("食物不足")!=std::string::npos);
    clickRun.waiting=false;clickRun.approved=true;
    for(int j=0;j<12&&clickRun.mode&&!mk.running;++j)tick();
    CHECK(mk.running&&executing==MKBatch::Team);
    finish();CHECK(clickRun.flow.boxed==1&&world.food==0);
    std::cout<<"Player checks: legacy arrivals, queued preferences, food warning, dispatch, missing data, receipts and cabinet refill OK\n";
}
void run(){
    using namespace workflow;
    playerChecks();
    returnLocks();
    lockedRemains();
    blockedRoom();
    int arranged=0,boxes=0,shortages=0;
    int sent[4]={},absent[4]={};
    for(int rooms=2;rooms<=5;rooms++)for(int phase=0;phase<4;phase++)
    for(int n=1;n<=4;++n)for(int furniture=0;furniture<2;furniture++)for(int confirm=0;confirm<2;confirm++){
        reset(rooms,phase);
        preferences.pureParty=n;preferences.furnish=furniture;preferences.confirmGive=confirm;
        start(false);tick();CHECK(clickRun.cleaning&&clean::state.once);
        clean::state.total+=3;clean::state.completed++;clean::state.once=false;
        for(int j=0;j<20&&clickRun.mode;++j){
            tick();
            if(mk.running){CHECK(executing==MKBatch::Rooms);finish();}
        }
        if(!clickRun.flow.complete)std::cerr<<"arrange "<<rooms<<" "<<phase<<" "<<clickRun.result<<"\n";
        CHECK(!clickRun.mode&&clickRun.flow.complete&&clickRun.furnished==bool(furniture));
        CHECK(mkRecent.visible(slotName,profileDb,profileMenu)&&mkRecent.text.find("清便 3")!=std::string::npos);
        CHECK(!mkRecent.visible("other",profileDb,profileMenu)&&!mkRecent.visible(slotName,2,profileMenu));
        CHECK(!mkRecent.visible(slotName,profileDb,2));
        ++arranged;
        const auto expectedTeam=mkLastRooms.fixed.team;
        CHECK(mkLastRooms.pinned);
        start(true);
        for(int j=0;j<12&&clickRun.mode;++j){
            tick();
            if(clickRun.waiting){
                tickNow+=300000;tick();CHECK(clickRun.waiting&&clickRun.mode);
                clickRun.waiting=false;clickRun.approved=true;clickRun.flow.progress(tickNow);
            }
            if(mk.running){CHECK(executing==MKBatch::Team&&today.team==expectedTeam);finish();}
        }
        CHECK(!clickRun.mode&&clickRun.flow.complete==(expectedTeam.size()==n));
        if(clickRun.flow.complete){
            CHECK(clickRun.flow.boxed==preferences.pureParty&&clickRun.result.find("已入箱")!=std::string::npos);
            ++boxes;++sent[rooms-2];
        }else{
            CHECK(!clickRun.flow.boxed&&clickRun.result.find("可安全出征")!=std::string::npos);
            ++shortages;++absent[rooms-2];
        }
    }
    std::cout<<"K: "<<arranged<<" arrangements, "<<boxes<<" boxed, "<<shortages<<" declined\n";
    CHECK(arranged==256&&boxes+shortages==256);
    for(int i=0;i<4;i++)std::cout<<"rooms="<<i+2<<" full="<<sent[i]<<" protected="<<absent[i]<<"\n";
    Run time;time.begin(false,1);time.planning(10);time.planning(30000);
    CHECK(time.timeout(30009,false,false)==Timeout::None&&time.timeout(30010,false,false)==Timeout::Solver);
    time.planned();time.progress(40000);
    CHECK(time.timeout(200000,true,false)==Timeout::None&&time.timeout(200000,false,true)==Timeout::None);
    CHECK(time.timeout(160000,false,false)==Timeout::Idle);
    CHECK(!time.missing(10)&&!time.missing(10009)&&time.missing(10010));
    time.batch(Stage::Rooms,3);time.moved(1,30);time.moved(1,40);time.moved(4,50);
    CHECK(time.shifted==1&&time.deadline==120030);
    time.batch(Stage::Guests,2);time.moved(2,60);CHECK(time.admitted==2);
    reset(2,0);start(false);
    clickRun.flow.planning(tickNow);tickNow+=30001;tick();
    CHECK(!clickRun.mode&&message().find("规划超时")!=std::string::npos);
    start(false);clickRun.waiting=true;clickRun.inspectId=3;clickRun.proof="old";clickRun.discard=true;
    tickNow+=300000;tick();CHECK(clickRun.waiting);
    clickRun.end("已取消");CHECK(!clickRun.waiting&&!clickRun.approved&&clickRun.proof.empty());
    start(false);CHECK(!clickRun.discard&&!clickRun.pf.started()&&clickRun.flow.stage==Stage::Clean);
    tick();CHECK(clean::state.once);tick(true);CHECK(!clickRun.mode&&!clean::state.once);
    start(false);clickRun.flow.planned();clickRun.pf.ready=true;clickRun.pf.plan.whole=true;
    clickRun.pf.plan.steps.resize(295);clickRun.pf.cursor=43;clickRun.moved.insert(1);
    CHECK(message().find("全屋重排家具 · 43 / 295")!=std::string::npos);
    clickRun.end("停止");CHECK(message().find("43 / 295")!=std::string::npos);
    start(false);CHECK(!clickRun.pf.ready&&!clickRun.pf.cursor&&clickRun.moved.empty());
    clickRun.flow.skip("保留原布局");clickRun.end("完成");CHECK(message().find("保留原布局")!=std::string::npos);
    start(false);delivery.pending=true;tickNow+=150000;tick();CHECK(clickRun.mode&&delivery.pending);
    acknowledge=true;tick();CHECK(clickRun.given==1&&!delivery.pending);
    tick();CHECK(clickRun.given==1);
    delivery.interrupted=true;delivery.note="未确认";tick();CHECK(!clickRun.mode&&clickRun.given==1);
    start(false);++g_snapshot.game_day;tick();CHECK(!clickRun.mode);
    reset(2,3);start(false);++clean::menuGeneration;tick();CHECK(!clickRun.mode);
    Today team;team.team={1,2,3};profiles[3].keys.insert("M/head/700");
    auto quality=teamQuality(g_snapshot,profiles,team);
    CHECK(quality.find("双头 1")!=std::string::npos&&quality.find("其他高质量全 7 1")!=std::string::npos);
    CHECK(quality.find("其余队员 1")!=std::string::npos);
    std::cout<<"L: timeouts, consent, cancellation, fresh click, receipts, slot isolation and quality OK\n";
}
}
