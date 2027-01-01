#ifndef MK_PANEL_TEST
void mkReadSkillRecord(const roomcats::RoomSnapshot& s,const mewkit::World& w){
    using namespace mewkit::training;
    if(!skill(preferences.focus)||!w.gear.classes||w.slot!=slotName||profileDb!=s.cat_database||
       !s.valid||!s.in_house||s.suspended||mewkit::lab::probe())return;
    bool needed=false;
    for(auto& k:{preferences.focus,preferences.mateSkill}){
        auto it=pools().find(base(k));
        if(it!=pools().end()&&*it->second.chapter)needed=true;
    }
    if(!needed)return;
    try{
        static const mewkit::campaign::Reader reader;
        auto d=mkDirector(s);
        std::string name,again;
        if(!d||!mkSaveName(d,name)||name!=slotName.substr(0,15)+".sav")return;
        auto file=mkSavePath(d,name);if(file.empty())return;
        auto result=inspect(reader,file,w.slot,s.game_day,w.gear);
        if(d==mkDirector(s)&&mkSaveName(d,again)&&again==name&&
            mkSavePath(d,name)==file)mkSkillRecord=std::move(result);
    }catch(...){return;}
}
void mkVerifyOutside(const roomcats::RoomSnapshot& s,mewkit::World& w){
    using namespace mewkit::campaign;
    if(slotName.empty()||w.outside.empty()||w.slot!=slotName||profileDb!=s.cat_database||!s.valid||
       !s.in_house||s.suspended||mkOriginCard.preparing||mewkit::lab::probe())return;
    Seeds seeds;
    for(auto& [id,o]:w.outside)if(o.issue.empty())seeds[id]=MKDelivery::identity(id);
    if(seeds.empty())return;
    try{
        static const Reader reader;
        auto d=mkDirector(s);
        std::string name,again;
        if(!d||!mkSaveName(d,name)||name!=slotName.substr(0,15)+".sav")return;
        auto file=mkSavePath(d,name);if(file.empty())return;

        auto result=confirm(reader,file,w.slot,s.game_day,seeds.rbegin()->first,seeds,true);
        if(result!=Proof::Verified||d!=mkDirector(s)||!mkSaveName(d,again)||
           again!=name||mkSavePath(d,name)!=file)return;
        for(auto [id,seed]:seeds)w.outside.at(id).seed=seed;
    }catch(...){return;}
}
#endif
void mkUpdate(bool npc){
    if(mkDate.paused())return;
    world=mkWorld(g_snapshot,npc);
#ifndef MK_PANEL_TEST
    mkSkillRecord={};
    if(npc)mkReadSkillRecord(g_snapshot,world);
#ifndef MK_PLAYER
    mkVerifyOutside(g_snapshot,world);
#endif
    mkNights.bind(MKSettings().parent_path(),slotName);
    const bool sampled=!mkNights.days.empty()&&mkNights.days.back().last.day==g_snapshot.game_day;
    if(world.slot==slotName&&profileDb==g_snapshot.cat_database&&mewkit::same_day::valid(slotName)){
        bool trial=mkOriginCard.trial();
        world.dryPairs=mkNights.dryPairs(g_snapshot,profiles,trial);
        if(preferences.rush)world.recentLitters=mkNights.litters(g_snapshot,profiles,trial);
        world.recent=mkNights.recentFamily(g_snapshot,profiles,trial);
#ifdef MK_BETA_PURE
        if(preferences.rush)mkNights.restorePure(world,profiles,g_snapshot.game_day,trial);
#endif
    }
#endif
    mkAfter={};
    preferences.grow=mewkit::lab::staged&&mewkit::lab::matched&&!mewkit::lab::fault&&
        mewkit::overnight::run.active()&&(mewkit::overnight::run.untilSeven()||preferences.complement);
#ifdef MK_PX_LIVE
    if(mkStudy.matches(g_snapshot,slotName,profileMenu)&&!clickRun.live.pinned&&
       mewkit::px::validInputs(mkStudy,g_snapshot,profiles,world,profileMenu)&&mkStudy.activate(world))
        mkLastRooms={};
    if(mkStudy.record.history.active)for(auto& [key,room]:world.rooms)
        if(room.sum.evolution>0)room.tenRoom=-1;
    if(mkUsesLivePlan()){
        mkLiveUpdate();
        if(clickRun.liveStatus!=MKLiveStatus::Ready){controller.updated=GetTickCount64();return;}
    }else
#endif
    {
#ifdef MK_PX_LIVE
        mewkit::px::PlanningHouse view(g_snapshot,profiles,world);
        today=mewkit::propose(view.cats,profiles,view.world,preferences,watch.goals,
            (npc||controller.team||proposal==MKBatch::Team)?&mkAfter:nullptr);
        view.restore(g_snapshot,today);
#else
        today=mewkit::propose(g_snapshot,profiles,world,preferences,watch.goals,
            (npc||controller.team||proposal==MKBatch::Team)?&mkAfter:nullptr);
#endif
#ifdef MK_PLAYER
        if(clickRun.mode==PlayerClick::Box&&!mk.running&&(npc||proposal==MKBatch::Team))
            mewkit::playerOffer(g_snapshot,profiles,world,preferences,watch.goals,today,mkAfter);
#endif
    }
    mkBed=npc?mewkit::bedtime::inspect(g_snapshot,profiles,world,today):mewkit::bedtime::Review{};
    mkOrigin=mkOriginCard.trace(g_snapshot,world,profiles);
#ifndef MK_PANEL_TEST
    {
        auto dir=MKSettings().parent_path();
        if(world.slot!=slotName||profileDb!=g_snapshot.cat_database||delivery.pending||mk.running||
           roomcats::NewbornBatchActive()||roomcats::HasPendingCatAction()||roomcats::HasPendingCatMove())
            mkNights.resetCandidate();
        else{
            auto observed=mewkit::nights::snapshot(g_snapshot,profiles,world,today,watch.goals,
                mkOriginCard.trial());
            if(mkNights.observe(dir,observed,GetTickCount64()))
                Log("MK_NIGHT "+slotName+" day="+std::to_string(observed.day)+" residents="+std::to_string(observed.residents()));
        }
    }
#endif
    if(!mkOrigin.labels.empty())for(auto& [id,tag]:mkOrigin.labels)
        mkJournal.add(g_snapshot.game_day,"来源   #"+std::to_string(id)+"   "+tag+"   来猫 "+mkOrigin.sources.at(id));
    for(auto& [id,v]:today.cats)v.npc=-1;
    mkOfferList.clear();
    mkDeliveryStatus.clear();
    mkDeliveryBlocked=false;
    mkYesterdayStatus.clear();
    if(npc){
        auto dir=mkLedgerDir();
        if(!dir.empty()&&!slotName.empty()&&world.slot==slotName&&!delivery.pending&&g_snapshot.game_day>=0){
            auto records=mewkit::ledger::readDay(dir,slotName,g_snapshot.game_day);
            auto entry=records.last();
            const auto* blocked=records.blocking(g_snapshot,world);
            mkDeliveryBlocked=blocked!=nullptr;
            mkDeliveryStatus=(blocked?*blocked:entry).describe(g_snapshot,world);
            if(!blocked&&records.entries.size()>1)
                mkDeliveryStatus="今日共 "+std::to_string(records.entries.size())+" 笔，最近一笔   "+mkDeliveryStatus;
            if(blocked)mkDeliveryStatus+="  请核对猫咪名单和任务进度，勿重复投送。";
            if(g_snapshot.game_day>0&&!entry.locked())
                mkYesterdayStatus=mewkit::ledger::read(dir,slotName,g_snapshot.game_day-1)
                    .describe(g_snapshot,world,true);
        }
        mewkit::OfferAudit audit;
        mkOfferList=mewkit::offers(g_snapshot,profiles,world,today,preferences,watch.goals,delivery.rules,&audit);
        for(auto [id,recipient]:audit.allocation.assigned)today.cats.at(id).npc=recipient;
    }
    static std::string previous;
    std::string summary="MK_TODAY "+world.slot+" day="+std::to_string(g_snapshot.game_day)+
        " food="+std::to_string(world.food)+"/"+std::to_string(world.limit)+" residents="+std::to_string(today.housed)+
        " remains="+std::to_string(today.remains)+" explorer="+std::to_string(today.explorer)+
        " stage="+today.stage+" priority="+today.priority+" secondGoal="+today.secondGoal+
        (today.breedingAlternate.empty()?std::string():" breedingAlternate="+today.breedingAlternate)+
        (today.waitingSkill?" waitingSkill="+preferences.focus:"")+
        (preferences.mateSkill.empty()?std::string():" combo="+preferences.focus+"+"+preferences.mateSkill+
        " combinedPairs="+std::to_string(today.combinedPairs)+" combinedFull="+std::to_string(today.combinedFull))+
        " pair="+std::to_string(today.pair.a)+","+std::to_string(today.pair.b)+
        " backup="+std::to_string(today.backup.a)+","+std::to_string(today.backup.b)+
        " nextMate="+std::to_string(today.nextMate)+","+std::to_string(today.neededFromChild)+
        " F="+std::to_string(today.mainF)+","+std::to_string(today.backupF)+
        " visitor="+std::to_string(world.visitorId)+" entry="+today.entry+
        " nursery="+today.nursery+" secondary="+today.secondary+" groupRoom="+today.groupRoom+" relief="+std::to_string(today.relief)+
        " shifts="+std::to_string(today.shifts)+" safe="+std::to_string(today.safe)+
        " eligible="+std::to_string(world.canBox.size())+" npc="+std::to_string(world.canGive.size());
    if(today.slowSource.a)summary+=" slowSource="+std::to_string(today.slowSource.a)+","+std::to_string(today.slowSource.b);
    for(auto& [room,p]:today.additionalPairs)
        summary+=" parallel="+room+","+std::to_string(p.a)+","+std::to_string(p.b);
    for(auto id:today.team)summary+=" team="+std::to_string(id);
    for(auto& [p,n]:world.recentLitters)summary+=" litter="+std::to_string(p[0])+","+std::to_string(p[1])+","+std::to_string(n);
    for(auto id:today.homeSupport)summary+=" homeSupport="+std::to_string(id);
    if(today.boxTrials)summary+=" boxTrials="+std::to_string(today.boxTrials)+" holdBox="+std::to_string(today.holdBox);
    if(!mkAfter.issue.empty())summary+=" boxHold="+mkAfter.issue;
    else if(mkAfter.added)summary+=" afterBox="+std::to_string(mkAfter.residents)+","+
        std::to_string(mkAfter.shifts)+","+mkAfter.primary+","+mkAfter.secondary+
        " postPair="+std::to_string(mkAfter.main.a)+","+std::to_string(mkAfter.main.b)+
        " postBackup="+std::to_string(mkAfter.backup.a)+","+std::to_string(mkAfter.backup.b)+
        " postSpare="+std::to_string(mkAfter.beds.spare);
    if(preferences.fieldGraduate){
        summary+=" graduate="+std::to_string(today.graduate)+" delta="+std::to_string(today.graduateDelta);
        for(auto id:today.graduateKeep)summary+=" kept="+std::to_string(id);
        if(today.graduateKeep[0])summary+=" keepF="+std::to_string(today.graduateF[0])+","+std::to_string(today.graduateF[1])+
           " sourceKin="+std::to_string(today.sourceKin)+" balance="+std::to_string(preferences.balanceLines);
    }
    if(today.destination)summary+=" destination="+std::string(today.destination->key)+
      " needs="+std::to_string(today.emphasis())+" matchup="+std::to_string(mewkit::matchupBonus(today.squad.mask,today.emphasis()));
    if(today.urgentSevens)summary+=" urgent7="+std::to_string(today.urgentSevens);
    if(today.dry)summary+=" dry="+std::to_string(today.dry)+" rested="+std::to_string(today.rested.a)+","+std::to_string(today.rested.b);
    if(today.roomBlocked.a)summary+=" roomBlocked="+std::to_string(today.roomBlocked.a)+","+std::to_string(today.roomBlocked.b);
    if(today.limitedRecheck)summary+=" housingLimit=32";
    if(today.alternateLayout)summary+=" alternateLayout=1";
    if(today.retainedYoung)summary+=" retainedYoung="+std::to_string(today.retainedYoung);
    if(today.successor)summary+=" successor="+std::to_string(today.successor);
    if(today.parallelGap)summary+=" parallelGap="+std::to_string(today.parallelGap);
    if(today.successorStim&&today.safe&&!today.secondary.empty())summary+=" successorStim="+
        std::to_string(today.projected.at(today.nursery).sum.stim)+","+std::to_string(today.projected.at(today.secondary).sum.stim);
    auto notePair=[&](const char* which,const mewkit::Pair& p,const std::string& room){
        if(!today.safe||!p.a||room.empty()||!today.projected.count(room))return;
        auto& cap=today.projected.at(room);
        if(cap.count!=2||cap.sum.suppress>0)return;
        summary+=" "+std::string(which)+"="+std::to_string(p.ab)+","+std::to_string(p.ba)+","+
            std::to_string(p.litter)+","+std::to_string(cap.net())+","+std::to_string(p.attempts(cap.net()));
    };
    notePair("tryMain",today.pair,today.nursery);notePair("tryBackup",today.backup,today.secondary);
    if(today.defenseBoss)summary+=" guardBoss="+std::string(today.defenseBoss->key);
    if(today.tomorrow.due){
        summary+=" tomorrow="+std::to_string(today.tomorrow.checked)+" tried="+std::to_string(today.tomorrow.trials);
        for(auto id:today.tomorrow.team)summary+=" standby="+std::to_string(id);
        for(auto id:today.tomorrow.veterans)summary+=" retiredStandby="+std::to_string(id);
    }
    auto& gear=world.gear;
    summary+=" blanks="+std::to_string(gear.blanks)+" classes="+std::to_string(gear.classes?int(gear.unlocked.size()):-1)+
      " bags="+(gear.inventory?std::to_string(gear.backpack.size())+","+std::to_string(gear.storage.size()):"?");
    if(gear.quests)for(auto& key:gear.active)summary+=" quest="+key;
    for(auto& [id,g]:profiles)if(!g.dead)for(auto& key:g.worn)summary+=" gear="+std::to_string(id)+","+key;
    if(today.mission.selected)summary+=" mission="+preferences.quest+","+today.mission.source+","+
      std::to_string(today.mission.wearer)+","+today.mission.issue+today.mission.area;
    if(preferences.explore&&!today.exploreNote.empty())summary+=" trial="+today.exploreNote;
    for(auto& c:g_snapshot.cats)if(c.location_key.empty()&&profiles.count(c.id)){
        auto& g=profiles.at(c.id);
        summary+=" outside="+std::to_string(c.id)+",age="+std::to_string(c.details.age)+",parents="+
          std::to_string(c.parents.valid)+",free="+std::to_string(!c.location)+",eligible="+
          std::to_string(mewkit::eligible(c,g))+",act="+std::to_string(g.act)+",chapter="+std::to_string(g.chapter);
    }
    if(npc)summary+=" quests="+std::to_string(world.tasks[0].quests);
    if(npc)for(auto& task:world.tasks)summary+=" task="+task.key+","+std::to_string(task.points)+"/"+std::to_string(task.goal);
#ifdef MK_BETA_PURE
    if(today.pure)summary+=" pureKeep="+std::to_string(today.pureKeep.size())+
        " population="+(preferences.comfortMax?"comfort":"pure")+
        " pureBudget="+std::to_string(today.pureBudget)+
        " pureRivals="+std::to_string(today.pureRivalsBefore)+","+std::to_string(today.pureRivalsAfter);
    if(today.pure&&today.pureRiskBefore>=0)summary+=" pureRisk="+
        std::to_string(today.pureRiskBefore)+","+std::to_string(today.pureRiskAfter);
    if(today.pure){
        summary+=" pureSupply="+std::to_string(today.pureQualified)+","+
            std::to_string(today.pureTargetAdults)+","+std::to_string(today.pureLowOptions);
        for(auto& [room,role]:today.pureRoles)summary+=" pureRoom="+room+","+role;
    }
    if(today.purePreview){
        summary+=" pureExtra="+std::to_string(today.pureExtras.size())+"/"+std::to_string(preferences.pureExtra)+
            " pureParty="+std::to_string(preferences.pureParty)+" pureStable="+std::to_string(today.pureStable)+
            " purePairs="+std::to_string(today.purePairs)+" pureCleanLeft="+std::to_string(today.pureClean);
        for(auto id:today.pureExtras)summary+=" reserveId="+std::to_string(id);
        for(auto id:today.pureFighters)summary+=" fighterId="+std::to_string(id);
    }
#endif
    for(auto& [k,v]:world.rooms)summary+=" "+k+"="+std::to_string(v.count)+","+std::to_string(v.net())+","+std::to_string(v.sum.health);
    if(summary!=previous){Log(summary);previous=summary;}
    bool readyForDiary=true;
#ifndef MK_PANEL_TEST
    // Wait for the first morning sample before logging a provisional pair.
    readyForDiary=mkNights.failed||(sampled&&!mkNights.days.empty()&&mkNights.days.back().last.day==g_snapshot.game_day&&
        mkNights.days.back().last.main==mewkit::nights::Parents{today.pair.a,today.pair.b});
#endif
    if(readyForDiary&&today.complete&&world.effects&&world.resources&&world.slot==slotName){
        std::string daily=today.stage+"   住户 "+std::to_string(today.housed)+"   全 7 "+std::to_string(today.perfect)+
            "   主亲本 #"+std::to_string(today.pair.a)+" / #"+std::to_string(today.pair.b);
        if(!today.priority.empty())daily+="   "+today.priority;
        if(!today.companion.empty())daily+=" + "+today.companion;
        else if(!preferences.mateSkill.empty())daily+="   暂不能同配";
        if(!today.breedingAlternate.empty())daily+="   替补主动 "+today.breedingAlternate;
        if(today.retainedYoung)daily+="   次日保留目标的全 7 后代 "+std::to_string(today.retainedYoung);
        if(today.roomBlocked.a)daily+="   原配 #"+std::to_string(today.roomBlocked.a)+" / #"+
            std::to_string(today.roomBlocked.b)+" 未通过独立房试排";
        if(today.alternateLayout&&today.safe&&!today.secondary.empty())daily+="   调整主房以容纳副组";
        if(today.holdBox)daily+="   暂缓入箱以保留主房";
        for(auto id:today.homeSupport)daily+="   重选后留家 #"+std::to_string(id);
        if(!today.secondGoal.empty()&&today.safe&&!today.secondary.empty()){
            daily+="   副房 "+today.secondGoal;
            if(!today.companion.empty())daily+=" + "+today.companion;
        }
        if(today.successor&&today.safe&&!today.secondary.empty())daily+="   二代选种 #"+std::to_string(today.successor);
        if(today.successor&&today.safe&&!today.secondary.empty()&&!today.successorSet.empty()){
            daily+="   组合留存";
            for(auto& key:today.successorSet)daily+=" "+key;
        }
        if(today.nextMate)daily+="   下代补项 #"+std::to_string(today.nextMate);
        if(today.graduate)daily+=(today.graduateBoxed?"   毕业猫已入箱 #":"   建议毕业猫 #")+std::to_string(today.graduate);
        if(today.tomorrow.due){
            daily+=today.tomorrow.checked?"   明日守家试排":"   明日守家待核对";
            for(auto id:today.tomorrow.team)daily+=" #"+std::to_string(id);
        }
        mkJournal.add(g_snapshot.game_day,daily);
        if(today.rested.a)mkJournal.add(g_snapshot.game_day,"轮换留种   #"+std::to_string(today.rested.a)+" / #"+
            std::to_string(today.rested.b)+"   连续 "+std::to_string(today.dry)+" 晚未见子代");
    }
    controller.updated=GetTickCount64();
}
