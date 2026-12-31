// Called inside the player controller. This file has no native action entry points.
using MKLiveStatus=mewkit::px::LiveStatus;
mewkit::px::LivePlan mkLastRooms;

// Read-only status. Never reuse a suggested party as an execution ticket.
struct MKAvailability {
    std::string key;
    bool full=false;
    int party=0;
    ULONGLONG next=0;

#ifndef MK_PANEL_TEST
    void refresh(mewkit::Id menu){
        using namespace mewkit;
        auto s=g_snapshot;
        auto w=mkWorld(s,false);
        if(!px::validInputs(mkStudy,s,profiles,w,menu)){*this={};return;}
        mkStudy.activate(w);
        if(!mkStudy.ready()){*this={};return;}
        if(!mkStudy.record.history.active&&playerHouse.protectRetired(s))MKSave();
        if(!watchError.empty()||returnCount(s,w)){*this={};return;}
        auto cfg=preferences;
        cfg.rush=cfg.phased=cfg.newBlood=cfg.complement=true;
        cfg.autoTeam=cfg.autoAdmit=cfg.autoRooms=cfg.autoCull=false;
        mkNights.bind(MKSettings().parent_path(),slotName);
        mkNights.restorePure(w,profiles,s.game_day,mkOriginCard.trial());
        if(mkStudy.record.history.active)for(auto& [room,cap]:w.rooms)
            if(cap.sum.evolution>0)cap.tenRoom=-1;
        auto fresh=px::householdKey(mkStudy,s,profiles,w,cfg)+px::dispatchKey(s,profiles,w)+mkStudy.facts.key;
        if(fresh==key)return;
        full=false;
        px::LivePlan view;
        Today plan;
        if(view.update(mkStudy,s,profiles,w,cfg,menu,false,false,plan,true)==px::LiveStatus::Ready){
            BoxForecast post;
            px::dispatch(s,profiles,w,px::PlayerGoal(mkStudy,cfg),plan,post);
            party=cfg.pureParty;
            auto& goals=mkStudy.record.history.targets.goals;
            full=plan.playerExact&&int(plan.team.size())==party&&
                std::all_of(plan.team.begin(),plan.team.end(),[&](Id id){
                    const auto& v=profiles.at(id);
                    return genetic7(*findCat(s,id))==7&&px2::acceptable(v)&&
                        (!mkStudy.record.history.active||px2::completeSides(v,goals));
                });
        }
        key=std::move(fresh);
    }
#endif
} mkAvailability;

bool mkUsesLivePlan(){
    return clickRun.mode==PlayerClick::Box||
        (clickRun.mode==PlayerClick::Arrange&&clickRun.cleaned&&clickRun.guestsDone);
}

void mkLiveUpdate(){
    using namespace mewkit;
    auto& run=clickRun;
    const bool box=run.mode==PlayerClick::Box;
    const auto& s=g_snapshot;
    const auto menu=clean::menuGeneration.load();
    today={};today.complete=false;
    run.liveStatus=MKLiveStatus::Waiting;
    if(!run.current(s)||!mkPrefsValid||mkDate.paused()||mkOriginCard.preparing||
       !watchError.empty()||world.slot!=slotName)return;
    try{
        auto boxKey=box?px::dispatchKey(s,profiles,world):std::string{};
        if(box&&run.live.pinned&&run.live.boxKey!=boxKey){run.liveStatus=MKLiveStatus::Changed;return;}
        // Reuse the actual parents after an arrangement only in the very same
        // household. Changed cats, locks, settings or day require a fresh plan.
        if(box&&!mkStudy.record.history.active&&!run.live.pinned&&mkLastRooms.pinned&&
           px::validInputs(mkStudy,s,profiles,world,menu)&&
           mkLastRooms.identity==px::householdKey(mkStudy,s,profiles,world,preferences)&&
           mkLastRooms.boxKey==boxKey&&mkLastRooms.located(s,true)){
            run.live=mkLastRooms;
            run.placed=true;
        }
        auto status=run.live.update(mkStudy,s,profiles,world,preferences,menu,run.placed,
            !box&&preferences.furnish&&!run.furnished,today,box);
        run.liveStatus=status;
        if(status!=MKLiveStatus::Ready)return;
        if(box){
            run.live.boxKey=std::move(boxKey);
            px::dispatch(s,profiles,world,px::PlayerGoal(mkStudy,preferences),today,mkAfter);
        }else if(!world.boss.empty()&&world.countdown==1){
            // Keep the existing defense reservation as an additional veto.
            today.tomorrow=propose(s,profiles,world,preferences,watch.goals).tomorrow;
        }
    }catch(...){
        today={};today.complete=false;run.liveStatus=MKLiveStatus::Changed;
    }
}

bool mkLivePaused(ULONGLONG now){
    auto& r=clickRun;
    if(!mkUsesLivePlan())return false;
    if(r.liveStatus==MKLiveStatus::Ready){r.liveWait=0;return false;}
    if(r.liveStatus==MKLiveStatus::Waiting&&!r.approved&&!r.waiting){
        if(!r.liveWait)r.liveWait=now;
        if(now-r.liveWait<6000){controller.stableSince=0;return true;}
    }
    r.end(r.liveStatus==MKLiveStatus::NoPlan?"未找到可用的繁育方案，请检查亲本、房间和住户。":
          r.liveStatus==MKLiveStatus::Unsafe?"房效不足以执行原定分房，已停止，请检查后重新布置。":
          r.liveStatus==MKLiveStatus::Changed?"家园或育种条件已变化，已停止，请重新操作。":
          "无法核实家园或繁育记录，请在设置中检查当前进度。");
    controller.rooms=controller.team=controller.admit=false;
    controller.stableSince=0;
    return true;
}
