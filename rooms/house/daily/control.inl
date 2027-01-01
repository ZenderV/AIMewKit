mewkit::training::Record mkSkillRecord;
mewkit::bedtime::Review mkBed;
mewkit::nights::Book mkNights;
using MKStats=mewkit::World;
using MKPlan=mewkit::Today;
MKStats world;
MKPlan today;
mewkit::BoxForecast mkAfter;
std::vector<mewkit::Offer> mkOfferList;
std::string mkDeliveryStatus,mkYesterdayStatus;
bool mkDeliveryBlocked=false;
// Session-only evidence. Never infer a donation from a missing cat alone.
struct MKRoomCheck {
    int day=-1;
    std::string slot;
    std::array<mewkit::Task,6> tasks{};
    std::map<MKId,std::pair<MKId,std::string>> occupants;
    void capture(const roomcats::RoomSnapshot& s,const MKStats& w){
        *this={};
        for(auto& c:s.cats){
            auto it=profiles.find(c.id);
            if(it==profiles.end()||!it->second.seed||
               !occupants.emplace(c.id,std::make_pair(it->second.seed,c.location_key)).second)return;
        }
        slot=w.slot;day=s.game_day;tasks=w.tasks;
    }
    int departures(const roomcats::RoomSnapshot& s,const MKStats& w)const{
        if(day<0||s.game_day!=day||slot.empty()||slot!=w.slot||s.cats.size()>=occupants.size()||
           mewkit::pipeOccupant(s))return 0;
        auto missing=occupants;
        for(auto& c:s.cats){
            auto it=missing.find(c.id);
            if(it==missing.end()||!profiles.count(c.id)||it->second.first!=profiles.at(c.id).seed||
               it->second.second!=c.location_key)return 0;
            missing.erase(it);
        }
        for(auto& [id,entry]:missing)if(!w.rooms.count(entry.second))return 0;
        int credits=0;
        for(int i=0;i<6;++i){
            auto a=tasks[i],b=w.tasks[i];
            if(!a.valid||!b.valid||a.reward||b.reward)return 0;
            if(a.key==b.key&&a.goal==b.goal){
                if(a.points==b.points)continue;
                if(!a.ready()||b.points<a.points||b.points>=a.goal)return 0;
                credits+=b.points-a.points;
            }else{
                if(!a.ready()||b.points<0||b.points>=b.goal)return 0;
                int delta=a.goal-a.points+b.points;
                a.points=a.goal-1;b.points=0;
                if(!mewkit::rewardTransition(i,a,b))return 0;
                credits+=delta;
            }
        }
        return credits==int(missing.size())?credits:0;
    }
};
#ifdef MK_PLAYER
#ifdef MK_PX_LIVE
mewkit::workflow::Recent mkRecent;
using MKStage=mewkit::workflow::Stage;
#endif
struct PlayerClick {
#ifdef MK_PX_LIVE
#ifdef MK_PF_LIVE
    mewkit::pf::Run pf;
#endif
    mewkit::workflow::Run flow;
    mewkit::px::LivePlan live;
    mewkit::px::LiveStatus liveStatus=mewkit::px::LiveStatus::Waiting;
    ULONGLONG liveWait=0;
#endif
    enum Mode {Idle,Arrange,Box};
    Mode mode=Idle;
    using Choices=std::array<int,7>;
    Choices requested{};
    Choices choices()const{
        return {preferences.minRoster,preferences.pureExtra,mode==Box?preferences.pureParty:0,
                mode==Box&&preferences.allowBorrow,preferences.autoLockRetired,
                mode==Arrange&&preferences.furnish,mode==Arrange&&preferences.confirmGive};
    }
    MKId db=0,scene=0,generation=0;
    int day=-1;
    unsigned menu=0;
    std::string slot,result,proof,prompt,giveWarning;
    bool starting=false,waiting=false,approved=false,cleaning=false,cleaned=false,placed=false,skipSurplus=false;
    bool guestsDone=false,initialize=false,furnished=false,checkFurniture=false;
    size_t joined=0,unplaced=0;
    std::set<MKId> moved,skipped,declined;
    bool omitDecor=false,retriedDecor=false;
    std::string decorKey;
    mewkit::decor::Search search;
    ULONGLONG scanSince=0;
    MKId inspectId=0;
    bool inspectPending=false,inspectReady=false,discard=false;
    int given=0,discarded=0,cleared=0;
    unsigned cleanPass=0;
    int cleanStart=0;
    void resetPrompt(){waiting=approved=inspectPending=inspectReady=discard=false;inspectId=0;proof.clear();prompt.clear();}
    ULONGLONG expires=0,show=0;
    bool current(const roomcats::RoomSnapshot& s)const{
        return s.in_house&&s.valid&&!s.suspended&&s.cat_database==db&&s.scene==scene&&
            generation==s.generation&&slot==slotName&&day==s.game_day&&profileMenu==menu&&
            menu==mewkit::clean::menuGeneration&&db==profileDb;
    }
    void end(const std::string& msg){
        if(!starting)mewkit::furniture::cancel();
        starting=false;search={};
#ifdef MK_PX_LIVE
        result=mewkit::workflow::summary(*this,msg);
        if(!slot.empty()&&current(g_snapshot))
            mkRecent={slot,result,db,menu,day};
#else
        result=msg;

        if(cleared)result+=" · 处理遗体 "+std::to_string(cleared)+" 只";
        if(given)result+=" · 已投送 "+std::to_string(given)+" 只";
        if(discarded)result+=" · 已丢弃活猫 "+std::to_string(discarded)+" 只";
        if(joined)result+=" · 新猫入屋 "+std::to_string(joined)+" 只";
        if(unplaced)result+=" · 房外仍有 "+std::to_string(unplaced)+" 只，请手动核对";
        if(!moved.empty())result+=" · 已调整家具 "+std::to_string(moved.size())+" 件";
        if(omitDecor)result+=" · 已跳过剩余家具";
        else if(!skipped.empty())result+=" · 跳过家具 "+std::to_string(skipped.size())+" 件";
#endif
        Log("MK_PLAYER end "+result);
        show=GetTickCount64()+8000;mode=Idle;
        if(cleaning&&mewkit::clean::state.owner==db)mewkit::clean::state.once=false;
        cleaning=false;resetPrompt();preferences.autoRemains=false;
        preferences.autoRooms=preferences.autoTeam=preferences.autoCull=preferences.autoAdmit=false;
    }
    bool inspecting(MKId id)const{
        if(!inspectReady||!id||inspectId!=id||!current(g_snapshot))return false;
#ifdef MK_PANEL_TEST
        return true;
#else
        const auto& s=g_snapshot;
        std::uintptr_t selected=0,drawer=0,open=0;
        if(!s.cat_drawer||!s.drawer_ui||!mkRead(s.cat_drawer+0x78,selected)||!selected||
           !mkRead(s.cat_drawer+0x38,drawer)||!drawer||!mkRead(s.drawer_ui+0x58,open)||open!=drawer)return false;
        for(const auto& c:s.cats)if(c.id==id&&c.component==selected&&c.active&&!c.record_only)return true;
        return false;
#endif
    }
} clickRun;
bool mkKeepLiveHouse(const roomcats::RoomSnapshot& s){
    return mkLiveOnly()&&clickRun.mode&&!clickRun.starting&&clickRun.current(s);
}
bool mkInspectResult(const roomcats::CatActionResult& r){
    if(!clickRun.inspectPending)return false;
    if(!r.completed)return true;
    clickRun.inspectPending=false;
    clickRun.inspectReady=r.success&&r.cat==clickRun.inspectId&&clickRun.current(g_snapshot);
    if(!clickRun.inspectReady)clickRun.end("未能打开对应猫咪的面板，已取消投送");
    return true;
}
#endif
struct MKControl {
    MKRoomCheck placed;
    bool recordRooms=false;
    unsigned generation=0;
    bool rooms=false,team=false,admit=false;
    MKId owner=0;
    std::string slot;
    int roomDay=-1,teamDay=-1,admitDay=-1;
    int loadedRooms=-1,loadedTeam=-1;
    std::string receipt;
    bool checkTeam=false,checkRooms=false,recovering=false,recordError=false;
    bool recordOuting=false,handover=false;
    ULONGLONG stableSince=0,updated=0;
    std::string fingerprint,note;
    bool enabled()const{return rooms||team||admit||delivery.armed||delivery.pending;}
    void save(){
#ifdef MK_PLAYER
        if(mkLiveOnly()&&slot==slotName&&owner==profileDb){preferences.admitDay=admitDay;MKSave();return;}
#endif
        if(slotName.empty()||slot!=slotName||owner!=profileDb)return;
#ifdef MK_PLAYER
        preferences.roomDay=roomDay;preferences.teamDay=teamDay;preferences.admitDay=admitDay;
        MKSave();return;
#endif
        preferences.autoRooms=rooms;preferences.autoTeam=team;
        if(!rooms)preferences.autoRemains=false;
        if(!team||preferences.teamDay!=teamDay)preferences.outgoing.clear();
        preferences.roomDay=roomDay;preferences.teamDay=teamDay;
        preferences.autoAdmit=admit;preferences.admitDay=admitDay;
        if(!admit)preferences.complement=preferences.autoBatch=preferences.newBlood=false;
        if(!rooms)preferences.autoCull=false;
        MKSave();
    }
    void pause(std::string msg){
#ifdef MK_PLAYER
        if(clickRun.mode)clickRun.end(msg);
#endif
        rooms=team=admit=false;stableSince=0;note=std::move(msg);
        if(owner==profileDb&&slot==slotName){
            preferences.autoClean=false;
            preferences.recoverMoves=false;
            mewkit::clean::state.automatic=false;mewkit::clean::state.once=false;
        }
        if(delivery.pending){delivery.armed=false;delivery.rules.retiredSkills=delivery.rules.splitParts=false;}
        else if(delivery.armed)delivery.stop("已暂停投送");
        save();
    }
} controller;
