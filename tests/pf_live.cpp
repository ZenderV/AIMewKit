// No game process or host DLL. Use the standalone solver from this build.
#include <sstream>
#include <iostream>
#include <array>
#include <algorithm>
#include <functional>
#include <limits>
#include <cmath>
#include <vector>
#include "player_pf.hpp"
#include "player_status.hpp"
using namespace mewkit;
namespace f=mewkit::furniture;
using Solver=const char*(*)(const char*);
Solver solver;
extern "C" const char* aimewkit_puref(const char* text) noexcept{return solver(text);}
#define CHECK(x) do{if(!(x))throw std::runtime_error("line "+std::to_string(__LINE__)+" " #x);}while(false)
template<class F> void rejects(F fn){
    try{fn();}catch(...){return;}
    throw std::runtime_error("expected rejection");
}
std::string file(const std::string& name){
    std::ifstream in(name,std::ios::binary);
    CHECK(in.good());return {std::istreambuf_iterator<char>(in),{}};
}
f::Item item(Id id,std::string key){
    f::Item i;i.id=id;i.key=key;i.record=id+1000;return i;
}

size_t longest=0,wholePlans=0,longPlans=0;
size_t replay(const std::string& input,const std::string& response){
    auto home=puref::parse(input.c_str());
    f::Job job;std::set<Id> added;Id id=0;RoomSnapshot s;
    for(auto& room:home.rooms){
        CatLocation loc;loc.key="room:"+room.name;loc.kind=LocationKind::Room;loc.component=s.locations.size()+1;
        s.locations.push_back(loc);
        for(auto& p:room.pieces){
            auto i=item(++id,home.catalog[p.id].name);auto def=pf::definition(i.key);
            i.room=room.name;i.grid=loc.component;i.actor=i.record+1;
            i.x=p.at%room.stride()-def.left;i.y=p.at/room.stride()-def.bottom;
            job.items.push_back(i);
        }
    }
    for(size_t i=0;i<home.catalog.size();i++)for(int j=0;j<home.stock[i];++j){
        job.items.push_back(item(++id,home.catalog[i].name));
        if(j<home.delivery[i])added.insert(id);
    }
    World world;
    for(auto& l:s.locations)world.rooms[l.key]={};
    auto fits=[&](const f::Job& current){
        std::vector<decor::Piece> placed;
        for(auto& i:current.items)if(!i.room.empty())
            placed.push_back({"room:"+i.room,i.key,false,i.x,i.y});
        decor::Layout board;
        return board.load(world,placed);
    };
    CHECK(fits(job));
    pf::Run run;run.ready=true;run.expected.rows=pf::index(job);
    run.plan=pf::preflight(input,response,job,added);
    workflow::Run flow;workflow::Tick clock=1;
    flow.begin(false,clock);flow.planned();
    longest=std::max(longest,run.plan.steps.size());
    wholePlans+=run.plan.whole;
    longPlans+=run.plan.steps.size()>100;
    while(!run.complete()){
        clock+=2000;
        CHECK(flow.timeout(clock,false,false)==workflow::Timeout::None);
        job.cells.clear();job.grid=0;job.room.clear();
        run.prepare(job,s);
        auto next=job;
        auto& i=next.items.at(job.index);
        if(job.grid){
            CHECK(job.cells.size()==1&&job.cells[0]==std::make_pair(job.x,job.y));
            i.x=job.x;i.y=job.y;i.actor=i.record+1;
        }else i.actor=0;
        i.grid=job.grid;i.room=job.room;
        std::reverse(next.items.begin(),next.items.end());
        CHECK(f::reconcile(job,next)==f::Outcome::Placed);
        CHECK(fits(next));
        job=std::move(next);run.accepted();flow.progress(clock);
        CHECK(pf::same(pf::index(job),run.expected.rows));
    }
    CHECK(pf::same(pf::index(job),run.plan.finalRows));
    return run.plan.steps.size();
}

// Feed synthetic scans into the actual host control flow. No game hooks.
World click(const RoomSnapshot& s,const Profiles& profiles,World world,Today today,
           f::Job scan,px::PlayerStudy mkStudy,std::string slotName,bool initialize=false){
    struct {
        px::LivePlan live;
        pf::Run pf;
        workflow::Run flow;
        bool checkFurniture=false,retriedDecor=false,initialize=false,furnished=false;
        std::set<Id> moved;
        std::string decorKey;
        Id scanSince=0;
        bool current(const RoomSnapshot& s)const{return s.valid;}
    } run;
    struct {bool paused(){return false;}} mkDate;
    struct {Id updated=0,stableSince=0;} controller;
    auto MKSettings=[](){return std::filesystem::current_path()/"local.ini";};
    auto Log=[](auto){};
    bool stopped=false;
    auto stop=[&](auto){return stopped=true;};
    auto skipRest=[](auto){throw std::runtime_error("unexpected skip");return true;};
    auto settling=[](){return false;};
    Id now=1,g_last_poll=0,profileMenu=3;
    run.live.pinned=true;run.live.fixed=today;
    mkStudy.status=px::Observation::Ready;mkStudy.slot=slotName;
    mkStudy.record.day=s.game_day;mkStudy.menu=profileMenu;mkStudy.owner=s.cat_database;
    auto path=pf::ledgerFile(MKSettings().parent_path(),slotName);
    auto tick=[&](f::Job next)->bool{
#include "player_pf_apply.inl"
    };
    if(initialize){
        // Start with a matching ledger. Only this click may force a full reset.
        pf::Ledger old{slotName,pf::stageFor(s,world,mkStudy),s.game_day,int(world.rooms.size()),pf::index(scan)};
        CHECK(same_day::write(path,old.encode()));
        run.initialize=true;run.flow.begin(false,now);
        int lifts=0,puts=0,over=0;
        auto placed=[](const auto& i){return !i.room.empty();};
        const auto original=std::count_if(scan.items.begin(),scan.items.end(),placed);
        for(int t=0;t<500&&!run.furnished;++t){
            while(pf::worker.busy())Sleep(1);
            if(!run.live.project(s,world,today))++over;
            tick(scan);
            CHECK(!stopped);
            if(!run.checkFurniture)continue;
            auto& req=f::job;
            auto& i=scan.items.at(req.index);
            CHECK(i.id==req.items[req.index].id&&f::phase==f::Queued);
            auto stats=decor::Piece{"",i.key,bool(i.flags&2)}.stats();
            if(req.room.empty()){
                CHECK(!i.room.empty()&&!puts);
                world.rooms.at("room:"+i.room).sum.add(stats,-1);
                if(i.key=="special_foodbox"){
                    CHECK(run.live.liftedFood==140);
                    world.food=world.limit=100;
                }
                ++lifts;
            }else{
                CHECK(i.room.empty()&&lifts==original);
                world.rooms.at("room:"+req.room).sum.add(stats);
                ++puts;
            }
            i.room=req.room;i.grid=req.grid;i.actor=req.grid?i.record+1:0;i.x=req.x;i.y=req.y;
            std::reverse(scan.items.begin(),scan.items.end());
            f::phase=f::Applied;now+=500;
        }
        CHECK(run.furnished&&lifts==original&&run.live.project(s,world,today));
        CHECK(pf::same(pf::previous(path,old).rows,pf::index(scan),false));
        CHECK(std::none_of(scan.items.begin(),scan.items.end(),pf::storedBox));
        run.pf={};run.initialize=run.furnished=false;
        CHECK(!tick(scan)&&run.furnished&&!run.pf.started());
        std::cout<<"setup: lifted="<<lifts<<" placed="<<puts<<" drawer="<<scan.items.size()-puts
                 <<" temporary capacity gaps="<<over<<" unchanged second click OK\n";
        return world;
    }
    if(std::any_of(scan.items.begin(),scan.items.end(),pf::storedBox)){
        // An old cabinet in an otherwise unchanged ledger must still trigger.
        pf::Ledger old{slotName,pf::stageFor(s,world,mkStudy),s.game_day,int(world.rooms.size()),pf::index(scan)};
        CHECK(same_day::write(path,old.encode()));
        int placed=0;
        for(int pass=0;pass<2;++pass){
            run={};run.live.pinned=true;run.live.fixed=today;run.flow.begin(false,now);
            for(int t=0;t<40&&!run.furnished;++t){
                while(pf::worker.busy())Sleep(1);
                CHECK(run.live.project(s,world,today));
                tick(scan);
                CHECK(!stopped);
                if(!run.checkFurniture)continue;
                auto& req=f::job;
                auto& box=scan.items.at(req.index);
                CHECK(pass==0&&pf::storedBox(box)&&!req.room.empty()&&req.grid);
                CHECK(run.live.storageFood==world.food);
                box.room=req.room;box.grid=req.grid;box.actor=box.record+1;box.x=req.x;box.y=req.y;
                ++placed;
                std::reverse(scan.items.begin(),scan.items.end());
                f::phase=f::Applied;now+=500;
            }
            CHECK(run.furnished);
        }
        CHECK(placed==10&&std::none_of(scan.items.begin(),scan.items.end(),pf::storedBox));
        CHECK(pf::same(pf::previous(path,old).rows,pf::index(scan),false));
        return world;
    }
    if(mkStudy.record.history.active){
        auto& h=mkStudy.record.history;
        const bool compensate=std::any_of(scan.items.begin(),scan.items.end(),[](auto& i){return i.key=="special_healthidol";});
        auto arrange=[&](int delta){
            run={};run.live.pinned=true;run.live.fixed=today;run.flow.begin(false,now);
            int moves=0;
            for(int t=0;t<30&&!run.furnished;++t){
                while(pf::worker.busy())Sleep(1);
                CHECK(run.live.project(s,world,today));
                tick(scan);
                CHECK(!stopped);
                if(!run.checkFurniture)continue;
                auto& request=f::job;
                auto& piece=scan.items.at(request.index);
                CHECK(request.items[request.index].id==piece.id);
                CHECK(piece.id==2||(compensate&&piece.key=="special_healthidol"&&delta>0&&moves==0));
                CHECK(request.room.empty()==(delta<0));
                auto key="room:"+(delta>0?request.room:piece.room);
                auto& room=world.rooms.at(key);
                room.sum.add(decor::Piece{"",piece.key,bool(piece.flags&2)}.stats(),delta);
                room.tenRoom=room.sum.evolution>0?-1:0;
                piece.grid=request.grid;piece.room=request.room;
                piece.x=request.x;piece.y=request.y;piece.actor=piece.grid?110:0;
                std::reverse(scan.items.begin(),scan.items.end());
                ++moves;
                f::phase=f::Applied;now+=500;
            }
            CHECK(run.furnished);
            return moves;
        };
        CHECK(arrange(1)==(compensate?2:1));
        CHECK(run.pf.lab.owned.rows.size()==1&&run.pf.lab.owned.rows.count(2));
        CHECK(arrange(1)==0);
        h.explore=false;++h.targets.generation;
        CHECK(arrange(-1)==1);
        CHECK(run.pf.lab.owned.rows.empty());
        CHECK(arrange(-1)==0);
        h.explore=true;++h.targets.generation;
        // After withdrawal the health idol is part of the main room's
        // reserved baseline. Reopening must respect that baseline too.
        CHECK(arrange(1)==(compensate?0:1));
        std::cout<<"PF3 verified host receipts, duplicate review, stop and reopen OK\n";
        return world;
    }
    CHECK(tick(scan)&&run.pf.started()&&run.flow.solveUntil==now+30000);
    while(pf::worker.busy())Sleep(1);
    auto changed=scan;changed.items.front().flags=2;
    CHECK(tick(changed)&&stopped&&!run.checkFurniture&&!std::filesystem::exists(path));
    run.pf={};stopped=false;
    CHECK(tick(scan));
    while(pf::worker.busy())Sleep(1);
    CHECK(tick(scan)&&!stopped&&run.checkFurniture&&f::phase==f::Queued);
    auto beforeRetry=run.flow.deadline;now+=1000;
    f::phase=f::Rejected;f::error=12;
    CHECK(tick(scan)&&run.retriedDecor&&run.flow.deadline==beforeRetry&&f::phase==f::Queued&&f::error==0);
    while(!run.furnished){
        CHECK(!stopped&&f::phase==f::Queued&&run.checkFurniture&&!std::filesystem::exists(path));
        const auto& j=f::job;
        auto& i=scan.items.at(j.index);
        CHECK(i.id==j.items[j.index].id&&!j.room.empty());
        i.room=j.room;i.grid=j.grid;i.actor=i.record+1;i.x=j.x;i.y=j.y;
        world.rooms.at("room:"+i.room).sum.add(decor::catalog().at(i.key).value);
        std::reverse(scan.items.begin(),scan.items.end());
        f::phase=f::Applied;now+=1000;
        bool pending=tick(scan);
        CHECK(!stopped&&pending==!run.furnished&&run.flow.deadline==now+120000);
    }
    CHECK(!run.moved.empty()&&run.pf.complete()&&std::filesystem::exists(path));
    run.pf={};run.furnished=false;
    CHECK(!tick(scan)&&run.furnished&&!run.pf.started());
    std::cout<<"player click, stale request, retry, completion and unchanged inventory passed\n";
    return world;
}

// Run the actual player adapters in sequence, replacing only observations and
// the native action queue. The donor is removed only after a simulated receipt.
void integratedHouse(){
    RoomSnapshot s;Profiles g;World w;Options cfg;
    s.scene=10;s.valid=s.in_house=true;s.cat_database=1;s.game_day=41;
    w.slot="steamcampaign02-"+std::string(16,'e');w.box="box:0";
    w.food=6;w.resources=w.effects=w.defenseKnown=true;
    cfg.autoRooms=cfg.rush=cfg.newBlood=cfg.autoCull=cfg.complement=cfg.autoBatch=true;
    cfg.minRoster=0;cfg.allowBorrow=false;cfg.pureParty=1;cfg.pureExtra=3;
    for(int i=0;i<2;++i){
        CatLocation loc;loc.kind=LocationKind::Room;loc.component=i+1;
        loc.key=i?"room:Attic":"room:Floor1_Large";s.locations.push_back(loc);
        auto& cap=w.rooms[loc.key];cap.sum.comfort=4;cap.count=4;cap.sum.stim=i*7;
        for(int k=0;k<4;k++){
            Cat c;c.id=1+i*4+k;c.component=80+c.id;c.location_key=loc.key;c.location=loc.component;
            c.active=c.details.valid=c.parents.valid=true;c.details.age=4;c.details.sex=k%2;
            c.details.inbreeding=0;c.details.genetic.fill(6);c.details.real.fill(6);
            auto& v=g[c.id];v.complete=v.gearKnown=true;v.seed=500+c.id;
            v.libido=v.fertility=1;v.preferenceSex=2;v.mateCharm=6;
            w.family[c.id]={};w.canBox.insert(c.id);w.aura[c.id]={};s.cats.push_back(c);
        }
    }
    CatLocation box;box.key=w.box;box.kind=LocationKind::Box;box.component=99;s.locations.push_back(box);
    px::PlayerStudy h;h.owner=s.cat_database;h.menu=3;h.slot=w.slot;h.status=px::Observation::Ready;
    auto observe=[&]{
        h.facts={};
        CHECK(px::rosterFacts(s,g,[](Id,std::array<Id,2>&){return false;},h.facts));
        px::advanceRecord(h.record,h.facts,s.game_day);
    };
    observe();px::LivePlan plan;Today a;
    CHECK(plan.update(h,s,g,w,cfg,3,false,false,a)==px::LiveStatus::Ready);
    plan.pin();
    const auto pairs=px::plannedPairs(a);
    f::Job job;
    for(Id i=1;i<=3;i++)job.items.push_back(item(10+i,"set_spider_candelabra"));
    w=click(s,g,w,a,job,h,w.slot);
    CHECK(plan.project(s,w,a)&&px::plannedPairs(a)==pairs&&a.shifts>0);
    for(auto& c:s.cats){
        c.location_key=a.cats.at(c.id).target;
        c.location=findRoom(s,c.location_key)->component;
    }
    w.rooms=a.projected;observe();
    CHECK(plan.update(h,s,g,w,cfg,3,true,false,a)==px::LiveStatus::Ready&&!a.shifts);
    CHECK(px::plannedPairs(a)==pairs);
    auto it=std::find_if(s.cats.begin(),s.cats.end(),[&](const Cat& c){
        return plan.mayRelease(c.id,a,cfg);
    });
    CHECK(it!=s.cats.end());
    Id gone=it->id;
    w.rooms.at(it->location_key).adjust(w.aura.at(gone),-1);
    s.cats.erase(it);w.canBox.erase(gone);w.aura.erase(gone);g.erase(gone);
    plan.afterDelivery();observe();cfg.autoRooms=cfg.autoCull=false;
    CHECK(plan.update(h,s,g,w,cfg,3,false,false,a,true)==px::LiveStatus::Ready);
    CHECK(!a.cats.count(gone)&&!a.pureKeep.count(gone));
    BoxForecast post;
    const auto expected=px::PlayerGoal(h,cfg).decide(s,g,w).plan.team;
    px::dispatch(s,g,w,px::PlayerGoal(h,cfg),a,post);
    CHECK(a.playerExact&&a.team==expected&&a.team.size()==1&&a.team.front()!=gone);
    CHECK(post.added==1&&post.residents==6&&post.safe);
    std::cout<<"J: pureX, pureF, room moves, donation receipt and fresh dispatch forecast OK\n";
}

#include "test_pf_exploration.inl"
#include "test_pf_storage.inl"
void fixture(){
    RoomSnapshot s;Profiles genes;World w;Today a;
    s.scene=1;s.cat_database=2;s.valid=s.in_house=true;s.game_day=10;
    w.effects=w.resources=w.defenseKnown=true;
    a.complete=a.safe=a.pure=true;a.housed=2;a.nursery="room:Floor1_Large";a.pair.a=1;a.pair.b=2;
    for(auto key:{"room:Floor1_Large","room:Attic"}){
        CatLocation l;l.key=key;l.component=s.locations.size()+1;l.kind=LocationKind::Room;
        s.locations.push_back(l);w.rooms[key]={};
    }
    for(int i=1;i<=2;i++){
        Cat c;c.id=i;c.component=20+i;c.location_key=a.nursery;c.location=1;
        c.active=c.details.valid=c.parents.valid=true;c.details.age=2+i;c.details.genetic.fill(7);
        c.details.sex=i-1;c.details.sexuality=.1;
        auto& g=genes[i];g.seed=500+i;g.complete=true;g.libido=.75;g.preferenceSex=i-1;
        g.aggression=.14;g.mateCharm=7;g.fertility=1.1;
        if(i==1){g.pfParts[2]=759;g.keys.insert(px::twin);g.rival=2;g.hostility=.3;}
        s.cats.push_back(c);w.family[i]={};w.aura[i]={};a.cats[i].target=a.nursery;
    }
    w.rooms.at(a.nursery).count=2;a.projected=w.rooms;
    px::PlayerStudy h;h.record.twins=true;h.facts.carriers=1;
    CHECK(pf::stageFor(s,w,h)=="single");
    h.record.twins=false;CHECK(pf::stageFor(s,w,h)=="grow");
    h.record.pair=10;CHECK(pf::stageFor(s,w,h)=="stable");
    auto large=w;large.rooms["room:Floor1_Small"]={};h.record.pair=-1;
    CHECK(pf::stageFor(s,large,h)=="seven");
    CHECK(decor::emptyBoard("room:Attic",2).width==20&&decor::emptyBoard("room:Attic",3).width==37);
    f::Job job;
    const auto name="set_spider_candelabra";
    for(Id i=1;i<=3;i++)job.items.push_back(item(i,name));
    {
        // An extended room can hold placements outside the original board.
        // Its furniture is not an instruction to move or discard any cat.
        decor::Layout grid;
        CHECK(!grid.load(w,{{a.nursery,"object_bed",false,26,-9}}));
        CHECK(grid.load(w,{{a.nursery,"object_bed",false,-9,-9}}));
    }
    exploration(s,genes,w,a);
    storageCases(s,genes,w,a);
    {
        auto partial=s;
        auto unknown=s.cats.back();
        unknown.id=3;unknown.component=23;unknown.details.valid=false;
        partial.cats.push_back(unknown);
        auto projected=a;
        auto actual=w;
        actual.aura[3].negativeHealth=2;
        ++actual.rooms.at(a.nursery).count;
        projected.projected=actual.rooms;
        projected.housed=3;
        projected.cats[3].target=a.nursery;
        projected.pureKeep={1,2,3};
        auto model=puref::parse(pf::packet(partial,genes,actual,projected,job,"single",{}).c_str());
        CHECK(model.rooms[0].count==3&&model.rooms[0].negativeHealth==2);
        projected.cats[3].target="room:Attic";
        rejects([&]{pf::packet(partial,genes,actual,projected,job,"single",{});});
    }
    auto packet=pf::packet(s,genes,w,a,job,"single",{1,2,3});
    auto mixed=w;
    mixed.aura.at(1).observe("Health",3);
    mixed.aura.at(1).observe("Health",-3);
    mixed.aura.at(2).observe("PreventKittens",1);
    auto observed=puref::parse(pf::packet(s,genes,mixed,a,job,"single",{}).c_str());
    CHECK(observed.rooms[0].negativeHealth==3&&observed.rooms[0].rank==-1);
    std::ofstream("player.packet",std::ios::binary)<<packet;
    auto ticket=pf::worker.start(packet);
    CHECK(ticket);
    while(pf::worker.busy())Sleep(1);
    rejects([&]{pf::worker.take(ticket+1);});
    auto output=pf::worker.take(ticket);
    std::ofstream("player.answer",std::ios::binary)<<output;
    CHECK(replay(packet,output)>0);
    auto plan=pf::preflight(packet,output,job,{1,2,3});
    px::LivePlan locked;locked.fixed=a;
    CHECK(pf::safeAfter(pf::index(job),plan.finalRows,s,w,locked));
    rejects([&]{pf::preflight(packet,output+"Attic missing 1 1\n",job,{});});
    rejects([&]{pf::preflight(packet,output+"Attic set_spider_candelabra 999 999\n",job,{});});
    rejects([&]{pf::preflight(packet,"error failed",job,{});});
    rejects([&]{pf::preflight(packet,output+"Attic set_spider_candelabra 999\n",job,{});});
    // The physical record changes when a different copy of the same item is touched.
    auto changed=job;
    changed.items[1].flags=2;CHECK(f::reconcile(job,changed)==f::Outcome::Conflict);
    changed=job;changed.items.pop_back();CHECK(f::reconcile(job,changed)==f::Outcome::Conflict);
    changed=job;changed.day++;CHECK(f::reconcile(job,changed)==f::Outcome::Conflict);
    changed=job;changed.owner++;CHECK(f::reconcile(job,changed)==f::Outcome::Conflict);
    changed=job;changed.items.push_back(job.items[0]);rejects([&]{pf::index(changed);});
    CHECK(f::resolve(f::Outcome::Unchanged,7,false)!=f::Action::Accept);
    CHECK(f::resolve(f::Outcome::Conflict,0,false)==f::Action::Stop);
    auto key="steamcampaign01-"+std::string(16,'c');
    click(s,genes,w,a,job,h,key);
    auto legacy=job;
    auto& outside=legacy.items.front();
    outside.room="Attic";outside.grid=2;outside.actor=outside.record+1;outside.x=35;
    outside.flags=2; // Same key as two ordinary copies in the drawer.
    auto house=w;
    house.rooms.at("room:Attic").sum.add(decor::Piece{"",outside.key,true}.stats());
    house.food=house.limit=140;
    legacy.items.push_back(item(4,"special_foodbox"));
    auto& cabinet=legacy.items.back();
    cabinet.room="Floor1_Large";cabinet.grid=1;cabinet.actor=cabinet.record+1;
    legacy.items.push_back(item(5,"special_foodbox"));
    click(s,genes,house,a,legacy,h,key,true);
    auto path=pf::ledgerFile(std::filesystem::current_path(),key);
    auto placed=pf::Ledger::decode(same_day::read(path),key);
    CHECK(placed.rows.at(1).flags==2&&!placed.rows.at(1).room.empty());
    CHECK(!placed.rows.at(2).flags&&!placed.rows.at(3).flags);
    pf::Ledger now{key,"single",10,2,pf::index(job)};
    CHECK(now.added({}).size()==3);
    auto old=pf::Ledger::decode(now.encode(),key);
    CHECK(!now.due(old)&&now.added(old).empty());
    old.rows.at(2).room="Attic";CHECK(now.due(old)&&now.added(old).empty());
    old.rows.erase(2);CHECK(now.added(old)==std::set<Id>{2});
    now.rows.at(2).flags=2;CHECK(now.added(old)==std::set<Id>{2});
    rejects([&]{pf::Ledger::decode(now.encode(),key+"x");});
    rejects([&]{pf::Ledger::decode(now.encode()+"x",key);});
    auto previous=now;previous.byQuality=false;
    CHECK(same_day::write(path,previous.encode()));
    auto upgrading=pf::previous(path,now);
    CHECK(now.due(upgrading)&&now.added(upgrading)==std::set<Id>{2});
    CHECK(same_day::write(path,now.encode()));
    CHECK(!now.due(pf::previous(path,now)));
    now.day=9;
    CHECK(pf::previous(path,now).rows.empty());
    auto extra=item(9,"special_birthcontrol");job.items.push_back(extra);
    auto special=puref::parse(pf::packet(s,genes,w,a,job,"single",{}).c_str());
    CHECK(!special.catalog.back().mobile());
    std::cout<<"player PF2, inventory, replay, coordinate mapping, conflict and lock tests passed\n";
}
#include "test_player_workflow.inl"
int main(int argc,char** argv){
    try{
        if(argc==2){
            int n=std::stoi(argv[1]);size_t steps=0;
            for(int j=0;j<n;++j){
                try{steps+=replay(file(std::to_string(j)+".in"),file(std::to_string(j)+".out"));}
                catch(...){std::cerr<<"sample "<<j<<"\n";throw;}
            }
            std::cout<<"archive replay "<<n<<" households "<<steps<<" verified moves, whole="<<wholePlans<<" over100="<<longPlans<<" longest="<<longest<<"\n";
            return 0;
        }
        auto dll=LoadLibraryW(L".\\puref.dll");CHECK(dll);
        solver=reinterpret_cast<Solver>(GetProcAddress(dll,"aimewkit_puref"));CHECK(solver);
        fixture();integratedHouse();uiTest::run();return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
