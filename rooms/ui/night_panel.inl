// Called after mkCycle. Only a staged development slot with an explicit
// run request can advance. All normal campaigns retain manual bedtime.
#include "night_control.hpp"
namespace {
void mkAutoMorning(bool open){
    using namespace mewkit::overnight;
    namespace lab=mewkit::lab;
    if(!lab::staged)return;
    auto now=GetTickCount64();
    if(!control.tick(run,lab::workspace,now)){
        run.step=Step::Stopped;
        control.reason="state-io";
    }
    using Pantry=int(__cdecl*)(int);
    auto mod=GetModuleHandleW(L"MewKitPantry.dll");
    auto pantry=mod?reinterpret_cast<Pantry>(GetProcAddress(mod,"MKPantryControl")):nullptr;
    if(run.finished()){
        static bool halted=false;
        if(!halted){
            if(pantry)pantry(0);
            mewkit::clean::state.automatic=false;
            Log("MK_AUTO house paused day="+std::to_string(run.day.load()));
            halted=true;
        }
        return;
    }
    static bool checked=false;
    auto stop=[](const char* why){
        run.step=Step::Stopped;
        control.reason=why;
        for(auto& c:control.reason)if(c==' ')c='-';
        Log(std::string("MK_AUTO stopped ")+why+" day="+std::to_string(run.day.load()));
    };
    bool pendingReward=delivery.pending&&!delivery.armed;
    if(!pendingReward){run.rewardNpc=-1;run.quickReward=0;}
    if(auto reason=run.haltCause(now,open,lab::fault,(GetAsyncKeyState(VK_ESCAPE)&0x8000)!=0,pendingReward)){
        auto start=run.since.load();
        Log(std::string("MK_HALT cause=")+reason+" day="+std::to_string(run.day.load())+
            " elapsed_ms="+std::to_string(now>=start?now-start:0)+
            " pending="+std::to_string(pendingReward?delivery.receipt.offer.cat:0)+
            " autoCull="+std::to_string(preferences.autoCull));
        stop(reason);return;
    }
    if(!lab::matched||lab::fault||!g_has_house||!g_snapshot.valid||g_snapshot.suspended||
       !g_snapshot.in_house||!g_snapshot.cat_database||profileDb!=g_snapshot.cat_database||
       slotName.empty()||slotName!=lab::profile||mkDate.paused())return;
    auto day=g_snapshot.game_day;
    if(!checked){
        checked=true;
        std::ifstream cfg(lab::workspace/"autoplay.txt");
        if(!cfg||!run.init(cfg,slotName,day,now))return;
#ifdef MK_TURBO_BETA
        if(std::filesystem::exists(lab::workspace/"turbo.txt")){
            std::ifstream mode(lab::workspace/"turbo.txt");
            if(!control.init(mode,run,slotName,now)){stop("invalid-turbo");return;}
            Log("MK_TURBO start day="+std::to_string(day)+" stepped="+std::to_string(int(run.held.load())));
        }
#endif
        Log("MK_AUTO start day="+std::to_string(day)+" to="+(run.untilSeven()?"FULL7":std::to_string(run.last.load())));
        if(open){stop("panel open");return;}
    }
    if(!run.active())return;
    if(day<run.day||day>run.day+1||(day!=run.day&&run.step!=Step::Events)){stop("date gap");return;}
    if(run.held)return;
    if(day==run.day&&run.step!=Step::House)return;
    if(!watchError.empty()||!controller.rooms||controller.team||!preferences.autoClean||
       !controller.admit||(delivery.pending&&!preferences.autoCull)||delivery.armed||mkOriginCard.preparing){
        stop("unexpected automation settings");return;
    }
    if(delivery.pending||mkRemains.id||mk.running||!mk.same(g_snapshot)||!mk.selected.empty()||!mk.plans.empty()||
       executing!=MKBatch::None||roomcats::HasPendingCatAction()||roomcats::HasPendingCatMove()||
       roomcats::NewbornBatchActive()||mewkit::pipeOccupant(g_snapshot))return;
    if(day!=run.day){
        static mewkit::campaign::Reader reader;
        mewkit::campaign::Morning visit;
        auto file=lab::workspace/"saves"/"steamcampaign02.sav";
        if(reader.read(file,"steamcampaign02",&visit)!=slotName||visit.day!=day)return;
        if(!snapshot(lab::workspace,reader,slotName,day)||!run.accept(day,now)){
            stop("morning snapshot");return;
        }
        Log("MK_AUTO saved day="+std::to_string(day)+" pages="+std::to_string(run.events.load()));
        if(run.step==Step::Complete){Log("MK_AUTO complete");return;}
        if(!run.seekBirth())control.boundary(run);
        if(run.held){if(pantry)pantry(0);return;}
    }
    if(!pantry||pantry(1)!=1){stop("pantry unavailable");return;}
    auto& ctl=controller;
    if(run.seekBirth()&&today.complete&&ctl.updated&&now-ctl.updated<=2000&&
       ctl.stableSince&&now-ctl.stableSince>=(run.fast()?500:1000)&&world.slot==slotName){
        for(auto& c:g_snapshot.cats){
            if(!c.active||c.record_only||!c.details.valid||!c.parents.valid||
               !mewkit::home(c.location_key)||!profiles.count(c.id)||!profiles.at(c.id).complete||
               profiles.at(c.id).dead)continue;
            auto a=c.parents.ids[0],b=c.parents.ids[1];
            if(!run.qualifies(c.id,c.details.age,mewkit::genetic7(c)==7,a,b))continue;
            run.winner=c.id;run.step=Step::Complete;
            Log("MK_AUTO full7 day="+std::to_string(day)+" child="+std::to_string(c.id)+
                " parents="+std::to_string(a)+","+std::to_string(b));
            Log("MK_AUTO complete");return;
        }
        if(run.finiteStock&&day==run.last){
            run.step=Step::Complete;
            Log("MK_AUTO complete");return;
        }
        run.reviewedDay=day;
        control.boundary(run);
        if(run.held){pantry(0);return;}
    }
    if(run.awaitingReview(day))return;
    if(!ctl.updated||now-ctl.updated>2000||!ctl.stableSince||now-ctl.stableSince<(run.fast()?1250:4500)||
       !today.complete||world.slot!=slotName||!world.effects||!world.resources||!world.defenseKnown||
       today.housed<2||world.food<today.housed||world.food!=world.limit||today.holdBox||
       (!run.mutationProbe&&((today.incoming&&ctl.admitDay!=day)||(today.safe&&today.shifts&&ctl.roomDay!=day))))return;
    if(world.defense()){stop("defense due");return;}
    if(GetAsyncKeyState(VK_LBUTTON)&0x8000||GetAsyncKeyState(VK_RBUTTON)&0x8000)return;
    // Re-read native room effects after the final move, never projected positions.
    auto live=mkWorld(g_snapshot,false);
    if(live.slot!=slotName||!live.resources||live.food!=world.food||live.limit!=world.limit){
        stop("house changed before night");return;
    }
    if(ctl.rooms&&mewkit::expandedToday(preferences,live,day))return;
    auto gate=mewkit::bedtime::gate(g_snapshot,profiles,live,today,preferences,ctl.roomDay==day,run.mutationProbe);
    if(run.mutationProbe&&gate.ready())Log("MK_AUTO probe day="+std::to_string(day)+
        " floor=7 evolution=20 suppressed=1 attic="+std::to_string(today.housed-7));
    Log("MK_AUTO check day="+std::to_string(day)+" reason="+gate.reason+
        " actual="+(gate.actual.empty()?"none":gate.actual)+" plan="+today.problem);
    if(!gate.ready()){
        if(gate.reason=="room_risk"){
            auto ids=mewkit_surplus::candidates(g_snapshot,profiles,live,preferences,today,watch.goals);
            std::string info="MK_CAPACITY housed="+std::to_string(today.housed)+
                " eligible="+std::to_string(live.canBox.size())+" candidates=";
            for(auto id:ids)info+=std::to_string(id)+",";
            for(auto& c:g_snapshot.cats)if(mewkit::home(c.location_key)&&today.cats.count(c.id))
                info+=" #"+std::to_string(c.id)+"="+today.cats.at(c.id).role;
            Log(info);
        }
        stop(gate.reason.c_str());return;
    }
    if(run.seekBirth()){
        run.previous.clear();
        for(auto& c:g_snapshot.cats)run.previous[c.id]=
            mewkit::home(c.location_key)&&profiles.count(c.id)&&!profiles.at(c.id).dead?c.location_key:"";
    }
#ifdef MK_LIVE_CREW
    run.returnCount=0;
    if(run.fast()&&day>=15&&(day+1-11)%5==0&&std::filesystem::exists(lab::workspace/"live-crew.txt")){
        if(!lab::matched||!today.purePreview||today.pureExtras.size()>4||
           today.pureExtras.size()>size_t(preferences.pureExtra)){stop("invalid pure reserves");return;}
        for(auto id:today.pureExtras){
            auto it=profiles.find(id);
            if(it==profiles.end()||!it->second.seed||it->second.retired||it->second.dead||
               preferences.locked.count(id)||!live.canBox.count(id)||!today.pureKeep.count(id)){
                stop("reserve changed");return;
            }
            run.returnTeam[run.returnCount++]={id,it->second.seed};
        }
    }
#endif
    if(run.ask(day,g_snapshot.scene,now)){
        std::string open="MK_HOUSE day="+std::to_string(day);
        for(auto& [key,cap]:live.rooms)open+=" "+key+"="+std::to_string(cap.count);
        Log(open);
        Log("MK_AUTO request day="+std::to_string(day)+" housed="+std::to_string(today.housed)+
            " food="+std::to_string(world.food)+" safe="+std::to_string(today.safe)+
            " pair="+std::to_string(today.pair.a)+","+std::to_string(today.pair.b));
    }
}
}
