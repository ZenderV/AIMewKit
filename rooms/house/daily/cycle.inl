#ifdef MK_PLAYER
// An explicit click supersedes an unsubmitted preview. Never reuse that
// preview as the next move, or apply a queued click to a different house.
bool mkPlayerReady(bool open){
    auto& r=clickRun;
    const auto& s=g_snapshot;
    if(!r.starting)return true;
    auto stop=[&](std::string why){r.end(why);return false;};
    auto wait=[&](const char* status,const char* timeout){
        if(GetTickCount64()>=r.expires)return stop(timeout);
        if(r.result!=status){r.result=status;g_last_poll=0;}
        return false;
    };
    if(open||!mk.same(s)||r.db!=s.cat_database||r.scene!=s.scene||r.generation!=s.generation||
       r.day!=s.game_day||r.menu!=mewkit::clean::menuGeneration)
        return stop("家园已切换或打开了面板，本次操作已取消");
    if(profileDb!=r.db||profileMenu!=r.menu||(slotName.empty()&&!mkLiveOnly()))
        return wait("正在同步当前家园","家园数据未同步，未执行本次操作");
    if(!r.slot.empty()&&slotName!=r.slot)return stop("已切换存档，本次操作已取消");
    r.slot=slotName;
#ifdef MK_PX_LIVE
    if(!mewkit::same_day::valid(slotName)||mkDate.slot!=slotName)
        return wait("正在核对存档","未能确认当前存档，请等家园加载完成并检查设置后重试");
#endif
    if(mkDate.failed)return stop("无法读写日期记录，请检查 mods/RoomCatList 的写入权限");
    if(mkDate.paused())return stop("当前第 "+std::to_string(s.game_day)+" 天，早于上次记录的第 "+
        std::to_string(mkDate.latest)+" 天。继续此进度请点分房，再点采用当前日期");
    if(!mkPrefsValid||mkOriginCard.preparing)
        return stop(watchError.empty()?"无法读取锁猫名单，请检查玩家设置文件":watchError);
    if(r.requested!=r.choices())
        return stop("存档设置已更新，本次未执行。请核对投送确认、家具和出征设置后重新点击");
    if(watchError=="保存失败，仅本次生效")MKSave();
    if(!watchError.empty())return stop(watchError);
    if(controller.slot!=slotName||controller.owner!=profileDb||controller.generation!=profileMenu)
        return wait("正在同步家园，稍后自动继续","家园仍未同步，请重新进入家园");
    if(mk.running||mkRemains.id||delivery.pending||mewkit::furniture::busy())
        return stop("上一项操作仍在执行，请等完成后再试");
#ifndef MK_PANEL_TEST
    if(roomcats::NewbornBatchActive()||roomcats::HasPendingCatAction())
        return wait("正在等游戏处理猫咪，完成后自动继续","猫咪操作尚未结束，请先完成游戏中的对话");
#endif
    if(roomcats::HasPendingCatMove())
        return wait("正在等猫咪移动完成，随后自动继续","猫咪移动仍未完成，请先放下手中的猫");
    if(delivery.armed)delivery.stop("已切换到本次手动操作");
    mk.message.clear();
    mk.selected.clear();mk.plans.clear();mk.autoSources.clear();mkPendingGuests.clear();
    mkReview=false;mkStop=false;proposal=MKBatch::None;
#ifdef MK_PX_LIVE
    if(r.mode==PlayerClick::Arrange)mkLastRooms={};
#endif
    r.starting=false;r.result.clear();
#ifdef MK_PX_LIVE
    r.flow.begin(r.mode==PlayerClick::Box,GetTickCount64());
#else
    r.expires=GetTickCount64()+120000;
#endif
    controller.updated=controller.stableSince=0;controller.note.clear();
    g_last_poll=0;
    Log("MK_PLAYER start day="+std::to_string(s.game_day)+" action="+(r.mode==PlayerClick::Box?"box":"arrange")+
        " floor="+std::to_string(preferences.minRoster)+" allowBorrow="+std::to_string(preferences.allowBorrow)+
        " party="+std::to_string(preferences.pureParty)+" locks="+std::to_string(preferences.locked.size()));
    return true;
}
#endif
void mkCycle(bool open){
    if(mkDate.paused())return;
    using namespace roomcats;
    auto& ctl=controller;auto& s=g_snapshot;
    if(ctl.owner!=s.cat_database||ctl.slot!=slotName||ctl.generation!=profileMenu){
        ctl={};ctl.owner=s.cat_database;ctl.slot=slotName;ctl.generation=profileMenu;
        if(!slotName.empty()&&ctl.owner==profileDb){
            ctl.rooms=preferences.autoRooms;ctl.team=preferences.autoTeam;
            ctl.roomDay=preferences.roomDay;ctl.teamDay=preferences.teamDay;
            if(ctl.roomDay==s.game_day)ctl.loadedRooms=s.game_day;
            if(ctl.teamDay==s.game_day)ctl.loadedTeam=s.game_day;
            ctl.checkTeam=preferences.recoverMoves&&ctl.team&&ctl.loadedTeam==s.game_day;
            ctl.checkRooms=preferences.recoverMoves&&ctl.rooms&&ctl.loadedRooms==s.game_day;
            ctl.admit=preferences.autoAdmit;ctl.admitDay=preferences.admitDay;
        }
        if(delivery.matches(s,slotName)&&watchError.empty()&&s.game_day==delivery.seenDay+1){
            delivery.owner=s.cat_database;delivery.seenDay=s.game_day;
            Log("MK_GIVE follow "+slotName+" "+std::to_string(s.game_day));
        }else{
            if(delivery.pending||delivery.armed)delivery.stop("场景或授权条件变化，停止投送");
            delivery={};delivery.owner=s.cat_database;delivery.slot=slotName;
        }
    }
    if(delivery.armed&&!delivery.pending&&s.valid&&s.in_house&&!s.suspended&&delivery.startDay>=0){
        if(!delivery.sameScope()){
            delivery.stop("投送范围或保护设置已更改，请重新授权");
            mkJournal.add(s.game_day,delivery.note);
        }else if(delivery.generation!=mewkit::clean::menuGeneration||s.game_day!=delivery.seenDay){
            if(delivery.matches(s,slotName)&&watchError.empty())delivery.seenDay=s.game_day;
            else delivery.stop("投送已到期或进度变化");
        }
    }
    if(ctl.roomDay>s.game_day||ctl.teamDay>s.game_day||ctl.admitDay>s.game_day){
        ctl.admitDay=ctl.roomDay=ctl.teamDay=-1;
        ctl.loadedTeam=ctl.loadedRooms=-1;
        ctl.pause("日期回退，复核锁定和目标后再启用");
    }
#ifdef MK_PLAYER
    if(clickRun.starting&&!mkPlayerReady(open))return;
#ifdef MK_PX_LIVE
    using mewkit::workflow::Timeout;
    auto elapsed=clickRun.flow.timeout(GetTickCount64(),clickRun.waiting&&!clickRun.inspectPending,delivery.pending);
    if(clickRun.mode&&(!clickRun.current(s)||open||elapsed!=Timeout::None||
        (!watchError.empty()&&!delivery.pending))){
        clickRun.end(open?"已打开面板，本次操作停止":!clickRun.current(s)?"家园或存档已切换，本次操作停止":
            !watchError.empty()?watchError:mewkit::workflow::timeoutText(elapsed));
#else
    if(clickRun.mode&&(!clickRun.current(s)||open||GetTickCount64()>clickRun.expires||
        (!watchError.empty()&&!delivery.pending))){
        clickRun.end(open?"已打开面板，本次操作停止":!clickRun.current(s)?"家园或存档已切换，本次操作停止":
            !watchError.empty()?watchError:"等待游戏处理超时，本次操作停止");
#endif
        if(mk.running)mkStop=true;
    }
    ctl.rooms=ctl.admit=clickRun.mode==PlayerClick::Arrange;
    ctl.team=false;
    preferences.autoRooms=preferences.autoAdmit=ctl.rooms;
    preferences.autoRemains=preferences.autoCull=ctl.rooms;
    preferences.autoTeam=preferences.recoverMoves=false;
    preferences.rush=preferences.phased=preferences.newBlood=preferences.complement=true;
    if(delivery.armed)delivery.stop("请使用家园的一键布置");
#endif
#ifdef MK_PLAYER
    bool wasSending=delivery.pending;
    bool wasDiscard=wasSending&&delivery.receipt.offer.npc==8;
#endif
    mkDeliveryCheck();
#ifdef MK_PLAYER
    if(delivery.interrupted){
        delivery.interrupted=false;
        if(clickRun.mode)ctl.pause(delivery.note);
        return;
    }
    if(wasSending&&!delivery.pending){
#ifdef MK_PX_LIVE
        clickRun.live.afterDelivery();mkLastRooms={};
        if(!clickRun.mode)return;
        if(!clickRun.giveWarning.empty()){
            auto& note=clickRun.flow.deliveryNote;
            if(!note.empty())note+="\n";
            note+=(wasDiscard?"已丢弃 · ":"已投送 · ")+clickRun.giveWarning;
            clickRun.giveWarning.clear();
        }
        clickRun.flow.progress(GetTickCount64());
        clickRun.flow.stage=MKStage::Breed;
#endif
        if(wasDiscard)++clickRun.discarded;else ++clickRun.given;
        ctl.updated=ctl.stableSince=0;g_last_poll=0;
        return;
    }
#endif
    if(mkRemains.id&&mkCheckRemains())return;
    if(delivery.pending){ctl.stableSince=0;return;}
    if(mk.running||!s.valid||s.suspended||!s.in_house||!mk.same(s))return;
    if(mk.plans.empty())proposal=MKBatch::None;
    bool panel=open&&(mkPage==3||mkPage==4||mkPage==6);
    bool idle=!open&&!mewkit::overnight::run.finished()&&!mewkit::overnight::run.held&&
#ifdef MK_PLAYER
        clickRun.mode&&
#else
        ctl.enabled()&&
#endif
        !mkOriginCard.preparing&&mk.plans.empty()&&mk.selected.empty();
    if(!idle){ctl.stableSince=0;if(!panel)return;}
    auto now=GetTickCount64();
#ifdef MK_PLAYER
    if(idle&&clickRun.mode==PlayerClick::Arrange&&!clickRun.cleaned){
        auto& cleaner=mewkit::clean::state;
        if(cleaner.failed||cleaner.owner!=s.cat_database){
            ctl.pause("清便不可用，未继续布置，请核对家园后重试");return;
        }
        if(!clickRun.cleaning){
            clickRun.cleanPass=cleaner.completed.load();clickRun.cleanStart=cleaner.total.load();
            clickRun.cleaning=true;cleaner.request(false,true,s.cat_database);
            ctl.stableSince=0;return;
        }
        if(cleaner.once)return;
        if(cleaner.completed==clickRun.cleanPass){
            ctl.pause("清便中断，未继续布置");return;
        }
        clickRun.cleaning=false;clickRun.cleaned=true;
#ifdef MK_PX_LIVE
        clickRun.flow.waste=std::max(0,cleaner.total.load()-clickRun.cleanStart);
        clickRun.flow.progress(now);clickRun.flow.stage=MKStage::Guests;
#endif
        Log("MK_PLAYER cleaned="+std::to_string(cleaner.total.load()-clickRun.cleanStart));
        ctl.updated=now;ctl.stableSince=0;g_last_poll=0;return;
    }
    if(clickRun.waiting&&clickRun.mode==PlayerClick::Arrange)return;
    if(clickRun.checkFurniture&&mewkit::furniture::busy())return;
    if(clickRun.search.running())clickRun.search.advance(2800);
    const bool fast=true;
#else
    const bool fast=mewkit::overnight::run.fast();
#endif
    if(ctl.updated&&now-ctl.updated<(panel?950:fast?280:1200))return;
    mkUpdate(panel||delivery.armed||preferences.autoCull
#ifdef MK_PLAYER
        ||clickRun.mode==PlayerClick::Box
#endif
    );
    if(!idle)return;
#ifdef MK_PX_LIVE
    bool repair=false;
#ifdef MK_PF_LIVE
    // A missing plan may authorize furniture preflight only. Keep every
    // scene, input, resource and stability gate below before submitting it.
    if(clickRun.mode==PlayerClick::Arrange&&mkUsesLivePlan()&&(preferences.furnish||clickRun.initialize)&&
       !clickRun.live.pinned&&!clickRun.furnished&&!clickRun.flow.repaired&&
       !clickRun.waiting&&!clickRun.approved&&!clickRun.placed){
        repair=clickRun.liveStatus==MKLiveStatus::NoPlan||
            (clickRun.pf.repairing()&&clickRun.liveStatus==MKLiveStatus::Ready);
    }
#endif
    if(!repair&&mkLivePaused(now))return;
#endif
    if(mewkit::pipeOccupant(s)){ctl.stableSince=0;return;}
#ifndef MK_PANEL_TEST
    if(HasPendingCatAction()||HasPendingCatMove()||NewbornBatchActive()||
       (GetAsyncKeyState(VK_LBUTTON)&0x8000)||(GetAsyncKeyState(VK_RBUTTON)&0x8000)){
        ctl.stableSince=0;return;
    }
    for(auto off:{0x4b0,0x4d8,0x4da,0x4db}){
        unsigned char v=1;if(!mkRead(s.scene+off,v)||v){ctl.stableSince=0;return;}
    }
#endif
#ifdef MK_PX_LIVE
    const bool checked=today.complete||repair;
#else
    const bool checked=today.complete;
#endif
    if(!watchError.empty()||!checked||!world.effects||
#ifdef MK_PLAYER
       (slotName.empty()&&!mkLiveOnly())||
#else
       slotName.empty()||
#endif
       world.slot!=slotName||profileDb!=s.cat_database||!world.defenseKnown||
       !world.resources||s.game_day<0){
        ctl.note="等待资料和房间检查";ctl.stableSince=0;
#ifdef MK_PLAYER
#ifdef MK_PX_LIVE
        if(clickRun.mode&&!clickRun.flow.missing(now))return;
#else
        if(clickRun.mode&&now+110000<clickRun.expires) return;
#endif
        if(clickRun.mode){
            const char* missing=!watchError.empty()?"设置或锁猫记录":
                world.slot!=slotName||profileDb!=s.cat_database||s.game_day<0?"当前存档和日期":
                !world.effects?"房间效果":!world.defenseKnown?"守家状态":
                !world.resources?"口粮等资源":"猫咪名单和资料";
            ctl.pause(std::string("未能核实")+missing+"，请完成对话并等待家园加载后重试");
        }
#endif
        return;
    }
#ifdef MK_PX_LIVE
    clickRun.flow.missingSince=0;
    if(mkStudy.ready())clickRun.flow.goal=mewkit::workflow::target(mkStudy);
#endif
    auto key=mkFingerprint();
    bool handover=mkDefenseSwitch();
    if(handover)key+="/returned-defense";
    if(!ctl.stableSince||key!=ctl.fingerprint){
        ctl.fingerprint=key;ctl.stableSince=now;return;
    }
    if(now-ctl.stableSince<(fast?600:3000))return;
    if(mewkit::overnight::run.awaitingReview(s.game_day))return;
    if(mewkit::overnight::run.mutationProbe)return;
#ifdef MK_PX_LIVE
    if(repair){
        if(!mkArrangeFurniture(now))mkLivePaused(now);
        return;
    }
    if(mkUsesLivePlan()&&!clickRun.live.pinned)clickRun.live.pin();
#elif defined(MK_PX_PREVIEW)
    // Only compare a stable player snapshot. No proposal, command or UI state is replaced.
    try{
        static mewkit::px::PlayerPreview comparison;
        const auto difference=mkStudy.compare(comparison,s,profiles,world,preferences,today,key,
                                               mewkit::clean::menuGeneration.load());
        if(!difference.empty())Log("MK_CHECK shared-0.2.0-dev.3.1 "+difference);
    }catch(...){Log("MK_CHECK preview unavailable");}
#endif
#ifdef MK_PLAYER
    auto done=[&](const std::string& message){
        ctl.rooms=ctl.team=ctl.admit=false;ctl.stableSince=0;ctl.note=message;
        clickRun.end(message);
    };
    if(!clickRun.current(s)||!mkPrefsValid||mkDate.paused()||world.defense()){
        done("当前进度或守家状态不允许操作");return;
    }
    if(today.remains){
        if(clickRun.mode!=PlayerClick::Arrange){done("请先点一键布置处理遗体，再选猫出征");return;}
        if(clickRun.approved){done("名单发生变化，已取消投送，请重新布置");return;}
#ifdef MK_PX_LIVE
        clickRun.flow.stage=MKStage::Remains;
#endif
        if(mkClearRemains(now))return;
        done("遗体暂时无法处理，请检查后重新布置");return;
    }
    MKBatch work=MKBatch::None;
    if(clickRun.mode==PlayerClick::Box){
        if((clickRun.waiting||clickRun.approved)&&clickRun.proof!=key){
            done("名单或条件已变，已取消入箱，请重新选猫");return;
        }
        if(clickRun.waiting)return;
        if(mewkit::returnCount(s,world)){done("出征箱已有成员，请先手动清空");return;}
        const int count=preferences.pureParty;
        if(!today.playerExact||int(today.team.size())!=count){
            done(mkAfter.issue.empty()?"无法核对可入箱名单，请检查家园状态":mkAfter.issue);return;
        }
        if(mewkit::playerConsent(today,preferences,world)&&!clickRun.approved){
            clickRun.waiting=true;clickRun.proof=key;
            clickRun.prompt="在家 "+std::to_string(today.housed)+" 只";
            if(today.housed<preferences.minRoster)clickRun.prompt+="，低于下限 "+std::to_string(preferences.minRoster)+" 只";
            clickRun.prompt+="。本次选 "+std::to_string(count)+" 只，入箱后留家 "+std::to_string(today.housed-count)+" 只。\n"+mkTeam(today.team);
            if(!today.borrowed.empty())clickRun.prompt+="\n借用亲本 "+mkTeam(today.borrowed)+"，可能影响繁育。";
            if(today.playerRisk)clickRun.prompt+="\n可能影响今晚留种或分房，仍要入箱吗？";
            if(world.food<today.housed)clickRun.prompt+="\n家中食物不足，过夜前请补粮。";
            Log("MK_PLAYER offer day="+std::to_string(s.game_day)+" requested="+std::to_string(count)+
                " borrowed="+std::to_string(today.borrowed.size()));
            return;
        }
        work=MKBatch::Team;
    }else if(clickRun.mode==PlayerClick::Arrange){
#ifdef MK_PX_LIVE
        // An old unresolved receipt forbids further releases, not verified room moves.
        // In-flight native actions have already returned above.
        if(mkDeliveryBlocked&&!clickRun.skipSurplus){
            clickRun.resetPrompt();
            clickRun.skipSurplus=true;
            if(!clickRun.flow.deliveryNote.empty())clickRun.flow.deliveryNote+="\n";
            clickRun.flow.deliveryNote+="投送回执待核对，本轮不再投送或丢弃。"+mkDeliveryStatus;
        }
#endif
        if(clickRun.approved){
            if(today.pure&&mkSurplus(now))return;
            done("投送条件已变，未投送");return;
        }
        if(!clickRun.guestsDone){
#ifdef MK_PX_LIVE
            clickRun.flow.stage=MKStage::Guests;
#endif
            clickRun.unplaced=std::count_if(s.cats.begin(),s.cats.end(),[](const auto& c){
                return c.active&&!c.record_only&&c.location_key.empty();
            });
            if(clickRun.unplaced&&mkPrepare(MKBatch::Admit)){
                if(!mkBegin(true)){
                    mk.plans.clear();mk.autoSources.clear();proposal=MKBatch::None;
                    done("来猫或房间已变化，请重新布置");return;
                }
                ctl.stableSince=0;mkReview=false;return;
            }
            clickRun.guestsDone=true;
            if(clickRun.unplaced)Log("MK_PLAYER outside unverified or no entry="+std::to_string(clickRun.unplaced));
#ifdef MK_PX_LIVE
            clickRun.flow.stage=MKStage::Breed;
            // Preparation used the temporary admission plan. Start over on
            // the real residents even when no visitor needed a native move.
            ctl.updated=ctl.stableSince=0;g_last_poll=0;return;
#endif
        }
#ifdef MK_PX_LIVE
        if(clickRun.initialize&&!clickRun.furnished&&!today.safe){
            done("房间暂时无法安置所有猫，未执行全屋重摆。请先核对房间容量");return;
        }
        if(today.safe&&mkArrangeFurniture(now))return;
        if(!clickRun.live.project(s,world,today)){
            clickRun.liveStatus=MKLiveStatus::Unsafe;mkLivePaused(now);return;
        }
        if(today.safe&&!today.shifts){
            mkLastRooms=clickRun.live;
            mkLastRooms.boxKey=mewkit::px::dispatchKey(s,profiles,world);
        }
        clickRun.flow.stage=MKStage::Surplus;
        // Every departure invalidates the plan. Move residents only after
        // the final offer, still checking each individual receipt.
        if(!clickRun.placed&&!clickRun.skipSurplus&&today.pure&&mkSurplus(now))return;
        if(clickRun.skipSurplus&&!today.safe){
            done("未调房，当前住户无法按计划安全安置，请先核对人数和房间");return;
        }
#else
        if(mkArrangeFurniture(now))return;
#endif
        if(!clickRun.placed&&today.pure&&today.safe&&today.shifts)work=MKBatch::Rooms;
#ifndef MK_PX_LIVE
        else if(today.pure&&mkSurplus(now))return;
#endif
        else if(!today.pure||!today.safe||world.food<today.housed){
            done(mewkit::playerObstacle(today,world)+" "+mewkit::playerStage(today,preferences));return;
        }
#ifdef MK_PX_LIVE
        else {
            clickRun.flow.complete=true;
            done("布置完成 · "+clickRun.flow.goal+" · 在家 "+std::to_string(today.housed)+" 只");
            return;
        }
#else
        else {done("布置完成 · "+mewkit::playerStage(today,preferences));return;}
#endif
    }else return;
    if(!mkPrepare(work)||!mkBegin(true)){
        mk.plans.clear();mk.autoSources.clear();proposal=MKBatch::None;
        done("复核未通过，请检查猫咪和房间后重试");
    }
    ctl.stableSince=0;mkReview=false;return;
#else
    if(ctl.rooms&&ctl.roomDay==s.game_day&&mewkit::expandedToday(preferences,world,s.game_day)){
        // Invalidate only the old room assignment. Preserve team, admission,
        // delivery ledger and locks, even when the player claimed the reward.
        ctl.roomDay=ctl.loadedRooms=-1;ctl.checkRooms=false;
        ctl.note="家园已扩至 "+std::to_string(world.rooms.size())+" 间，重新核对分房和家具";
        Log("MK_EXPAND "+slotName+" day="+std::to_string(s.game_day)+" from="+
            std::to_string(preferences.plannedRooms)+" to="+std::to_string(world.rooms.size()));
        mkJournal.add(s.game_day,ctl.note);
        preferences.plannedRooms=0;ctl.save();ctl.stableSince=0;return;
    }
    if(ctl.rooms&&preferences.autoRemains&&today.remains&&mkClearRemains(now))return;
    if(ctl.rooms&&preferences.autoCull&&mkSurplus(now))return;
    MKBatch kind=MKBatch::None;
    bool recover=false;
    if(ctl.admit&&ctl.admitDay!=s.game_day&&today.incoming)kind=MKBatch::Admit;
    if(kind==MKBatch::None&&ctl.team&&(ctl.teamDay!=s.game_day||ctl.checkTeam||handover)&&!mkAfter.issue.empty()){
        ctl.note="暂缓入箱   "+mkAfter.issue;
        mkJournal.add(s.game_day,ctl.note);
        return;
    }
    if(handover)ctl.checkTeam=ctl.checkRooms=false;
    if(kind==MKBatch::None&&preferences.recoverMoves&&(ctl.checkTeam||ctl.checkRooms)){
        auto review=mkRecheck();
        auto matches=[&](MKBatch batch){
            auto candidate=mk;
            if(!mkBuild(batch,candidate,s,world,today))return false;
            auto proof=mkMoveEvidence(batch,candidate);
            return !proof.empty()&&mewkit::same_day::read(mkMoveFile(batch))==proof;
        };
        if(ctl.checkTeam&&ctl.team&&review.team){
            if(matches(MKBatch::Team))kind=MKBatch::Team;
            else ctl.checkRooms=false;
        }
        ctl.checkTeam=false;
        if(kind==MKBatch::None&&ctl.checkRooms){
            ctl.checkRooms=false;
            if(ctl.rooms&&review.rooms&&(world.food>=today.housed||today.relief)&&matches(MKBatch::Rooms))
                kind=MKBatch::Rooms;
        }
        recover=kind!=MKBatch::None;
    }
    if(kind==MKBatch::None&&ctl.team&&!today.holdBox&&(ctl.teamDay!=s.game_day||handover)&&today.team.size()==4){
        for(auto id:today.team)if(today.cats.at(id).target!=world.box)kind=MKBatch::Team;
    }
    int donated=ctl.rooms&&ctl.roomDay==s.game_day&&!mkDeliveryBlocked&&!delivery.pending&&
        kind==MKBatch::None&&!today.holdBox?ctl.placed.departures(s,world):0;
    bool hasMoves=ctl.rooms&&(ctl.roomDay!=s.game_day||donated)&&today.safe&&today.shifts;
    bool hungry=hasMoves&&world.food<today.housed&&!today.relief;
    if(kind==MKBatch::None&&hasMoves&&!hungry)kind=MKBatch::Rooms;
    if(kind==MKBatch::None){
        if(today.holdBox){
            ctl.note="暂缓入箱，保留主组独立房";
            if(delivery.armed)delivery.stop("备队与主组独立房冲突，停止投送");
            return;
        }
        ctl.note=hungry?"存粮不足，暂缓繁育安排":ctl.roomDay==s.game_day?"本日不再自动分房":ctl.teamDay==s.game_day?"本日不再自动备队":"等待下一次变化";
        if(delivery.armed){
            if(mkDeliveryBlocked)delivery.stop(mkDeliveryStatus);
            else mkGive(today,world);
        }
        return;
    }
    if(donated&&kind==MKBatch::Rooms){
        Log("MK_REPAIR "+slotName+" day="+std::to_string(s.game_day)+" donated="+std::to_string(donated));
        mkJournal.add(s.game_day,"已核对交猫 "+std::to_string(donated)+" 只，按剩余住户补位");
    }
    // Record the automatic attempt before issuing the first native move.
    // A crash or reload must not replay a partially applied batch.
    if(kind==MKBatch::Admit){ctl.admitDay=s.game_day;preferences.admitId=today.incoming;}
    else if(kind==MKBatch::Rooms){ctl.roomDay=s.game_day;preferences.plannedRooms=0;}else ctl.teamDay=s.game_day;
    ctl.save();
    if(!watchError.empty()){ctl.pause("无法保存执行记录，已暂停");return;}
    if(!mkPrepare(kind)||!mkBegin(true,recover,handover&&kind==MKBatch::Team)){
        ctl.pause("复核未通过，自动托管已暂停");mk.plans.clear();mk.autoSources.clear();proposal=MKBatch::None;
    }
    mkReview=false;ctl.stableSince=0;
#endif
}
