bool mkBuild(MKBatch kind,mewkit::Roster& r,const roomcats::RoomSnapshot&s,const MKStats&w,const MKPlan& a){
    if(!r.same(s)||r.running||!r.selected.empty()||!r.plans.empty()||!a.complete)return false;
    if(kind==MKBatch::Team){
        int wanted=4;
#ifdef MK_PLAYER
        if(a.purePreview)wanted=preferences.pureParty;
        if(a.playerExact){
            if(clickRun.mode!=PlayerClick::Box||!clickRun.current(s)||w.defense()||
               (mewkit::playerConsent(a,preferences)&&!clickRun.approved))return false;
        }else
#endif
        {
            if(a.holdBox||!a.mission.issue.empty()||!mewkit::departures(s,w,a,{a.team.begin(),a.team.end()}).conflict.empty())return false;
        }
        if(wanted<1||wanted>4||int(a.team.size())!=wanted||w.box.empty()||!w.effects||!w.defenseKnown)return false;
    }else if(kind==MKBatch::Admit){
        auto it=w.outside.find(a.incoming);
        bool allowed=w.outside.empty()?a.incoming==w.visitorId&&w.entryRooms.count(a.entry):
            it!=w.outside.end()&&it->second.seed&&it->second.rooms.count(a.entry);
        if(mkOriginCard.preparing||!a.incoming||!allowed||!w.effects||
           !mewkit::visitor(s,a.incoming)||!w.aura.count(a.incoming)||!w.rooms.count(a.entry))return false;
    }else if(kind!=MKBatch::Rooms||!a.safe||!w.effects||!a.shifts)return false;
    auto tmp=r;tmp.autoSources.clear();
    for(auto& c:s.cats){
        tmp.autoSources[c.id]=c.location_key;
        auto v=a.cats.find(c.id);if(v==a.cats.end())return false;
        std::string key=v->second.target;
        if(kind==MKBatch::Admit){
            if(c.id!=a.incoming)continue;
            key=a.entry;
        }
        if(kind==MKBatch::Team){
            if(std::find(a.team.begin(),a.team.end(),c.id)==a.team.end()||c.location_key==w.box)continue;
            if(!w.canBox.count(c.id))return false;
            key=w.box;
        }
        if(key==c.location_key)continue;
        if(v->second.dead)return false;
        const auto* target=mewkit::findPlace(s,key);
        if(!target||(kind!=MKBatch::Admit&&!mewkit::findCat(s,c.id)))return false;
        if((kind==MKBatch::Team?preferences.locked:preferences.roomPins()).count(c.id))return false;
        tmp.plans[c.id]={c.id,c.location_key,key,c.generation,target->generation};
    }
    if(tmp.plans.empty())return false;
    r=std::move(tmp);return true;
}
#include "player_arrival.inl"
std::string mkArrivalKey(){
    std::string k=world.slot+"/"+std::to_string(g_snapshot.game_day)+"/"+std::to_string(preferences.autoBatch);
#ifdef MK_PLAYER
    if(clickRun.mode==PlayerClick::Arrange){
        for(auto& c:g_snapshot.cats)if(c.location_key.empty())
            k+="/guest="+std::to_string(c.id)+","+std::to_string(profiles.count(c.id)?profiles.at(c.id).seed:0)+","+std::to_string(c.generation);
    }
#endif
    for(auto& [id,o]:world.outside)k+="/"+std::to_string(id)+":"+std::to_string(o.seed)+":"+o.issue;
    for(auto& a:today.arrivals)k+="/"+std::to_string(a.id)+":"+a.room+":"+a.reason;
    return k;
}
std::string mkPendingGuests;
bool mkBuildChoice(MKBatch mode,decltype(mk)& dst,MKId choice){
#ifdef MK_PLAYER
    if(!choice&&mode==MKBatch::Admit&&clickRun.mode==PlayerClick::Arrange)return mkPlayerEntry(dst);
#endif
    if(!choice)return mkBuild(mode,dst,g_snapshot,world,today);
    if(mode!=MKBatch::Admit||controller.admitDay==g_snapshot.game_day)return false;
    for(auto& row:today.arrivals)if(row.id==choice){
        auto selected=today;
        return mewkit::chooseArrival(selected,row)&&mkBuild(mode,dst,g_snapshot,world,selected);
    }
    return false;
}
bool mkPrepare(MKBatch mode,MKId choice=0){
    if(!mkBuildChoice(mode,mk,choice))return false;
    if(mode==MKBatch::Admit)mkPendingGuests=mkArrivalKey();
    proposal=mode;mkPage=0;mkReview=true;
    mk.message=mode==MKBatch::Admit?"接纳后成为住户，不能用移回上一批放回室外。":mode==MKBatch::Rooms?"已生成托管分房方案，请核对后执行":"将补齐空席，保留已入箱成员。不会自动出发";
    return true;
}
std::string mkFingerprint();
bool mkBegin(bool automatic=false,bool recover=false,bool handover=false){
    if(mkDate.paused()&&(automatic||proposal!=MKBatch::None))return false;
    if(proposal!=MKBatch::None){
        MKRefresh(g_snapshot);mkUpdate(false);
#ifdef MK_PX_LIVE
        if((proposal==MKBatch::Rooms||proposal==MKBatch::Team)&&
           (!mkUsesLivePlan()||!clickRun.live.pinned||clickRun.liveStatus!=MKLiveStatus::Ready||
            !clickRun.current(g_snapshot)))return false;
#endif
#ifdef MK_PLAYER
        if(proposal==MKBatch::Team&&clickRun.mode==PlayerClick::Box){
            if(!clickRun.current(g_snapshot)||!today.playerExact||
               clickRun.waiting||clickRun.approved!=mewkit::playerConsent(today,preferences)||
               (clickRun.approved&&clickRun.proof!=mkFingerprint()))return false;
        }
#endif
        if(proposal==MKBatch::Team&&!mkAfter.issue.empty()
#ifdef MK_PLAYER
           &&!today.playerExact
#endif
           ){mk.message=mkAfter.issue;return false;}
        if(handover&&(proposal!=MKBatch::Team||!automatic||recover||!mkDefenseSwitch()))return false;
        auto check=mk;check.plans.clear();
        auto choice=!automatic&&proposal==MKBatch::Admit&&!today.arrivals.empty()&&!mk.plans.empty()?mk.plans.begin()->first:0;
        bool ok=(proposal!=MKBatch::Admit||mkPendingGuests==mkArrivalKey())&&
            mkBuildChoice(proposal,check,choice)&&check.plans.size()==mk.plans.size();
        for(auto& [id,step]:mk.plans)if(!check.plans.count(id)||check.plans.at(id).target!=step.target)ok=false;
        if(!ok){mk.message="计划条件已变，请清空后重算";return false;}
    }
    auto& ctl=controller;
    ctl.placed={};
    ctl.recordRooms=automatic&&proposal==MKBatch::Rooms;
    ctl.handover=handover;
    ctl.recordOuting=automatic&&proposal==MKBatch::Team&&!world.defense()&&world.defenseKnown;
    if(proposal==MKBatch::Team&&!preferences.outgoing.empty()){
        // Consume before the first native move. Interrupted defense batches
        // cannot be treated as another return from the same expedition.
        preferences.outgoing.clear();ctl.save();
        if(!watchError.empty())return false;
    }
    ctl.receipt.clear();ctl.recovering=false;
    if(automatic&&(proposal==MKBatch::Team||proposal==MKBatch::Rooms)&&preferences.recoverMoves){
        auto proof=mkMoveEvidence(proposal,mk);
        auto path=mkMoveFile(proposal);
        if(recover&&(proof.empty()||mewkit::same_day::read(path)!=proof))return false;
        if(path.empty()||!mewkit::same_day::write(path,"pending\n")){ctl.recordError=true;return false;}
        ctl.receipt=std::move(proof);ctl.recovering=recover;
    }else if(!automatic||proposal==MKBatch::Admit)mkForgetMoves();
    auto sources=mk.autoSources;
    if(!mk.start(g_snapshot))return false;
    if(proposal==MKBatch::None)for(auto& [id,step]:mk.plans)if(step.source.rfind("box:",0)==0){
        preferences.outgoing.clear();
        controller.teamDay=mk.day;preferences.teamDay=mk.day;controller.stableSince=0;controller.loadedTeam=-1;
        controller.note="手动移出队员，本日不再自动备队";
        if(!slotName.empty()&&watchError.empty())MKSave();
        break;
    }
    executing=proposal;proposal=MKBatch::None;mkStop=false;g_last_poll=0;
    expected=std::move(sources);predicted=today.projected;
#ifdef MK_PX_LIVE
    if(clickRun.mode&&executing!=MKBatch::None){
        clickRun.flow.batch(executing==MKBatch::Admit?MKStage::Guests:
            executing==MKBatch::Rooms?MKStage::Rooms:MKStage::Box,mk.total);
        if(executing==MKBatch::Team)
            clickRun.flow.quality=mewkit::workflow::teamQuality(g_snapshot,profiles,today,&mkStudy.record.history.targets.goals);
    }
#endif
    if(executing==MKBatch::Team){
        predicted=mewkit::departures(g_snapshot,world,today,{today.team.begin(),today.team.end()}).rooms;
    }
    if(executing==MKBatch::Admit){
        predicted=world.rooms;
        for(const auto& [id,step]:mk.plans)predicted.at(step.target).adjust(world.aura.at(id),1);
    }
    Log("MK_BEGIN "+std::to_string(mk.day)+" "+std::to_string(mk.total));
    return true;
}
bool mkChecked(const roomcats::RoomSnapshot&s){
    if(executing==MKBatch::None)return true;
    if(expected.size()!=s.cats.size())return false;
    for(auto& c:s.cats){
        if(!expected.count(c.id))return false;
        auto key=expected.at(c.id);
        if(mk.confirmed.count(c.id))key=mk.confirmed.at(c.id);
        if(mk.ack&&mk.waiting==c.id)key=mk.plans.at(c.id).target;
        if(c.location_key!=key)return false;
    }
    return true;
}
#ifdef MK_PLAYER
void playerTransferDone();
#endif
void mkFinish(){
#ifdef MK_PLAYER
    playerTransferDone();
#endif
    if(executing==MKBatch::None)return;
    bool ok=mk.plans.empty()&&mk.history.size()==mk.total;
    if(ok){
        auto after=mkWorld(g_snapshot,false);
        if(!after.effects||after.rooms.size()!=predicted.size())ok=false;
        for(auto& [key,v]:predicted){
            if(!after.rooms.count(key)){ok=false;break;}
            auto& got=after.rooms.at(key);
            auto d=got.sum;d.add(v.sum,-1);
            if(got.count!=v.count||std::abs(d.comfort)+std::abs(d.health)+std::abs(d.stim)+
               std::abs(d.suppress)+std::abs(d.evolution)+std::abs(d.risk)+std::abs(d.appeal)>.01)ok=false;
        }
    }
    if(!ok){
        controller.pause("批次中断或房间效果与预期不符，已暂停");
        mk.message=controller.note+"。"+mk.message;
    }else{
        if(executing==MKBatch::Admit){
#ifdef MK_PLAYER
            if(preferences.admitDay!=mk.day)preferences.otherArrivals.clear();
            else if(preferences.admitId)preferences.otherArrivals.insert(preferences.admitId);
            for(auto& step:mk.history)preferences.otherArrivals.insert(step.id);
            preferences.otherArrivals.erase(mk.history.front().id);
#endif
            controller.admitDay=mk.day;preferences.admitId=mk.history.front().id;
        }
        else if(executing==MKBatch::Rooms){
            controller.roomDay=mk.day;controller.loadedRooms=-1;
            preferences.plannedRooms=mewkit::houseLevel(world);
            if(controller.recordRooms)controller.placed.capture(g_snapshot,world);
        }
        else{
            controller.teamDay=mk.day;controller.loadedTeam=-1;
            preferences.outgoing.clear();
            if(world.defense()&&world.slot==slotName&&controller.slot==slotName&&profileDb==g_snapshot.cat_database)
                mkObserveReturns(g_snapshot,true);
            if(controller.recordOuting&&controller.team&&mewkit::same_day::valid(slotName)&&
               controller.slot==slotName&&profileDb==g_snapshot.cat_database&&world.slot==slotName){
                mkObserveReturns(g_snapshot);
                std::map<MKId,MKId> roster;
                for(auto& c:g_snapshot.cats)if(c.location_key==world.box&&profiles.count(c.id)&&c.parents.valid){
                    auto& g=profiles.at(c.id);
                    if(g.complete&&g.seed&&g.seed!=UINT64_MAX&&!g.retired&&!g.defended&&!g.dead)roster[c.id]=g.seed;
                }
                if(roster.size()==4&&!mkReturns.failed)preferences.outgoing=std::move(roster);
            }
        }
        if(!controller.receipt.empty()&&preferences.recoverMoves&&controller.slot==slotName&&
           !mewkit::same_day::write(mkMoveFile(executing),controller.receipt)){
            controller.recordError=true;preferences.recoverMoves=false;
        }
        controller.save();
        controller.note=executing==MKBatch::Admit?"接纳和房间效果已核对":executing==MKBatch::Rooms?"本日分房和效果已核对":"本日队伍已核对，请手动出发";
        if(controller.handover)controller.note="同日返家后已补齐守家队伍";
    }
    if(ok&&controller.recovering){
        controller.note="同日恢复   "+controller.note;
        Log("MK_RECOVER "+slotName+" "+std::to_string(mk.day)+(executing==MKBatch::Team?" team":" rooms"));
    }
    controller.receipt.clear();controller.recovering=controller.handover=controller.recordOuting=false;
    Log(std::string("MK_CHECK ")+(ok?"ok ":"stop ")+std::to_string(mk.day));
    mkJournal.add(mk.day,controller.note+"   "+std::to_string(mk.history.size())+" / "+std::to_string(mk.total));
#ifdef MK_PLAYER
    if(ok&&clickRun.mode==PlayerClick::Arrange&&executing==MKBatch::Admit){
        clickRun.guestsDone=true;clickRun.joined=mk.history.size();
#ifdef MK_PX_LIVE
        clickRun.flow.stage=MKStage::Breed;
#else
        clickRun.unplaced-=std::min(clickRun.unplaced,clickRun.joined);
#endif
        g_last_poll=0;
        Log("MK_PLAYER arrived day="+std::to_string(mk.day)+" count="+std::to_string(clickRun.joined));
    }else if(ok&&clickRun.mode==PlayerClick::Arrange&&executing==MKBatch::Rooms){
        clickRun.placed=true;g_last_poll=0;
#ifdef MK_PX_LIVE
        clickRun.flow.stage=MKStage::Surplus;
#endif
    }else if(clickRun.mode&&executing!=MKBatch::Admit){
#ifdef MK_PX_LIVE
        if(ok&&executing==MKBatch::Team)clickRun.flow.complete=true;
#endif
        clickRun.end(controller.note);
        controller.rooms=controller.team=controller.admit=false;
    }
#endif
    executing=MKBatch::None;expected.clear();predicted.clear();
    controller.updated=controller.stableSince=0;
}
std::string mkFingerprint(){
    std::string key=std::to_string(g_snapshot.game_day)+"_"+std::to_string(g_snapshot.generation)+preferences.focus;
#ifdef MK_PLAYER
    key+="/party="+std::to_string(preferences.pureParty)+"/floor="+std::to_string(preferences.minRoster)+
        "/borrow="+std::to_string(preferences.allowBorrow)+"/backup="+std::to_string(today.backup.a)+","+std::to_string(today.backup.b);
    key+="/confirm="+std::to_string(preferences.confirmGive)+"/risk="+std::to_string(today.playerRisk);
    key+="/home="+std::to_string(today.housed)+"/exact="+std::to_string(today.playerExact);
    for(auto id:today.borrowed)key+="/borrowed="+std::to_string(id);
    for(auto id:preferences.locked)key+="/locked="+std::to_string(id);
    for(auto& [id,v]:profiles)key+="/cat="+std::to_string(id)+","+std::to_string(v.seed);
#endif
    if(!world.outside.empty())key+="/visitors="+mkArrivalKey();
    key+="/quest="+preferences.quest+"/"+today.mission.source+today.mission.area+today.mission.issue+std::to_string(today.mission.wearer);
    key+="/area="+std::to_string(preferences.chapter)+"/"+std::to_string(today.emphasis())+"/"+std::to_string(today.squad.mask);
    key+="/targets="+today.priority+"/"+today.secondGoal;
    for(auto& [room,role]:preferences.uses)key+="/use="+room+","+std::to_string(int(role));
    if(today.successor)key+="/offspring="+std::to_string(today.successor);
    for(auto& name:today.successorSet)key+="/held="+name;
    for(auto& [keys,line]:today.sharedTargets){
        key+="/group";
        for(auto& item:keys)key+=":"+item;
        for(auto& [id,mates]:line.partners){
            key+="@"+std::to_string(id);
            for(auto mate:mates)key+=","+std::to_string(mate);
        }
    }
    if(!preferences.mateSkill.empty())key+="/combo="+preferences.mateSkill;
    if(!preferences.alternateActive.empty())key+="/alternate="+preferences.alternateActive+"/"+today.breedingAlternate;
    if(preferences.skillFallback)key+=today.waitingSkill?"/fallback=waiting":"/fallback=ready";
    if(preferences.fieldGraduate){
        key+="/graduate="+std::to_string(today.graduate)+"/balance="+std::to_string(preferences.balanceLines);
        for(auto id:today.graduateKeep)key+="/keep="+std::to_string(id);
    }
    for(auto& [id,g]:profiles)for(auto& name:g.worn)key+="/gear="+std::to_string(id)+","+name;
    for(auto& c:g_snapshot.cats){
        key+="/"+std::to_string(c.id)+"="+c.location_key;
        if(today.cats.count(c.id)){
            auto& v=today.cats.at(c.id);
            key+=">"+v.target+"@"+std::to_string(v.power)+v.role;
        }
    }
    key+="/"+std::to_string(world.food)+"/"+world.boss+"/"+std::to_string(world.countdown);
    if(today.tomorrow.due){
        key+="/standby="+std::to_string(today.tomorrow.checked);
        for(auto id:today.tomorrow.team)key+=","+std::to_string(id);
        for(auto id:today.tomorrow.veterans)key+="/retired="+std::to_string(id);
    }
    if(delivery.armed){
        key+="/policy="+std::to_string(delivery.policy());
        for(auto& [id,g]:profiles)key+="/seed="+std::to_string(id)+","+std::to_string(g.seed);
        key+="/recipient="+std::to_string(delivery.chosen)+","+std::to_string(preferences.recipients)+","+std::to_string(preferences.unlocksOnly);
        for(auto o:mkOfferList)key+="/offer"+std::to_string(o.cat)+"="+std::to_string(o.npc);
        for(auto& t:world.tasks)key+="/"+t.key+"/"+std::to_string(t.points)+std::to_string(t.ready())+"/"+std::to_string(t.quests);
        for(auto& [id,choices]:world.canGive)for(auto n:choices)key+="/"+std::to_string(id)+"."+std::to_string(n);
    }
    for(auto& [k,v]:world.rooms){
        key+=k;for(auto val:{v.sum.comfort,v.sum.health,v.sum.stim,v.sum.suppress,v.sum.evolution,v.sum.risk,v.sum.appeal})key+="/"+std::to_string(val);
    }
    key+=":"+std::to_string(today.pair.a)+"/"+std::to_string(today.pair.b)+today.nursery;
    key+="/"+std::to_string(today.incoming)+today.entry;
    if(mkAfter.added||!mkAfter.issue.empty()){
        key+="/post="+mkAfter.issue+"/"+mkAfter.primary+"/"+mkAfter.secondary;
        for(auto id:{mkAfter.main.a,mkAfter.main.b,mkAfter.backup.a,mkAfter.backup.b})key+="/"+std::to_string(id);
        for(auto id:mkAfter.keep)key+="/"+std::to_string(id);
        for(auto& [id,dest]:mkAfter.moves)key+="/"+std::to_string(id)+">"+dest;
    }
    if(today.holdBox)key+="/holdBox";
    key+="/sevens="+std::to_string(today.sevens.mask);
    for(auto& [id,bits]:today.essential)key+="/essential="+std::to_string(id)+","+std::to_string(bits);
    for(auto id:today.homeSupport)key+="/support="+std::to_string(id);
    for(auto id:today.team)key+="/"+std::to_string(id);
#ifdef MK_PX_LIVE
    if(mkUsesLivePlan())key+="/px="+clickRun.live.proof();
#endif
    return key;
}
