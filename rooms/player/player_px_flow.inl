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
           world.food>=mkLastRooms.fixed.housed&&
           mkLastRooms.identity==px::householdKey(mkStudy,s,profiles,world,preferences)&&
           mkLastRooms.boxKey==boxKey&&mkLastRooms.located(s,true)){
            run.live=mkLastRooms;
            run.placed=true;
        }
        auto status=run.live.update(mkStudy,s,profiles,world,preferences,menu,run.placed,
            !box&&(preferences.furnish||run.initialize)&&!run.furnished,today,box);
        run.liveStatus=status;
        if(status!=MKLiveStatus::Ready)return;
        if(box){
            run.live.boxKey=std::move(boxKey);
            px::dispatch(s,profiles,world,px::PlayerGoal(mkStudy,preferences),today,mkAfter);
        }else if(!world.boss.empty()&&world.countdown==1){
            // Keep the existing defense reservation as an additional veto.
            px::PlanningHouse view(s,profiles,world);
            today.tomorrow=propose(view.cats,profiles,view.world,preferences,watch.goals).tomorrow;
        }
    }catch(...){
        today={};today.complete=false;run.liveStatus=MKLiveStatus::Changed;
    }
}

bool mkLivePaused(ULONGLONG now){
    auto& r=clickRun;
    if(!mkUsesLivePlan())return false;
    if(r.liveStatus==MKLiveStatus::Ready){r.liveWait=0;return false;}
    std::string reason;
    if(r.liveStatus==MKLiveStatus::Waiting&&r.mode==PlayerClick::Box){
        if(world.defense())reason="今天需要守家，不能自动选猫出征";
        else if(mewkit::returnCount(g_snapshot,world))reason="出征箱已有成员，请先手动清空";
        else for(const auto& c:g_snapshot.cats){
            auto it=profiles.find(c.id);
            if(mewkit::home(c.location_key)&&it!=profiles.end()&&it->second.complete&&it->second.dead){
                reason="请先点一键布置处理遗体，再选猫出征";break;
            }
        }
    }
    if(reason.empty()&&r.liveStatus==MKLiveStatus::Waiting&&!r.approved&&!r.waiting){
        if(!r.liveWait)r.liveWait=now;
        if(now-r.liveWait<6000){controller.stableSince=0;return true;}
    }
    if(reason.empty()&&r.liveStatus==MKLiveStatus::Waiting){
        if(!world.effects)reason="未能核实房间效果，请完成对话并等待家园加载后重试";
        else if(!world.defenseKnown)reason="未能核实守家状态，请等待家园加载后重试";
        else if(!world.resources)reason="未能核实口粮等资源，请等待家园加载后重试";
    }
    if(reason.empty()&&r.liveStatus==MKLiveStatus::NoPlan){
        for(const auto& c:g_snapshot.cats)if(mewkit::home(c.location_key)&&mewkit::px::unreadable(c,profiles)){
            reason="已跳过资料不全的猫（#"+std::to_string(c.id)+"）。其余住户暂无可用方案，请检查亲本和房间。";
            break;
        }
    }
    r.end(!reason.empty()?reason:r.liveStatus==MKLiveStatus::NoPlan?"未找到可用的繁育方案，请检查亲本、房间和住户。":
          r.liveStatus==MKLiveStatus::Unsafe?"房效不足以执行原定分房，已停止，请检查后重新布置。":
          r.liveStatus==MKLiveStatus::Changed?"家园或育种条件已变化，已停止，请重新操作。":
          "无法核实家园或繁育记录，请在设置中检查当前进度。");
    controller.rooms=controller.team=controller.admit=false;
    controller.stableSince=0;
    return true;
}
