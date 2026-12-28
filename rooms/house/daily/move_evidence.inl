enum class MKBatch { None,Rooms,Team,Admit };
#ifdef MK_PANEL_TEST
std::filesystem::path mkTrialDir;
#endif
std::filesystem::path mkMoveFile(MKBatch kind){
    if(!mewkit::same_day::valid(slotName)||(kind!=MKBatch::Rooms&&kind!=MKBatch::Team))return {};
#ifdef MK_PANEL_TEST
    auto dir=mkTrialDir;
#else
    auto dir=MKSettings().parent_path();
#endif
    if(dir.empty())return {};
    return dir/((kind==MKBatch::Team?"team-":"rooms-")+slotName+".txt");
}
void mkForgetMoves(){
    if(mkDate.paused())return;
    controller.checkTeam=controller.checkRooms=false;
    for(auto kind:{MKBatch::Team,MKBatch::Rooms}){
        auto path=mkMoveFile(kind);
        if(!path.empty()&&!mewkit::same_day::read(path).empty()&&!mewkit::same_day::write(path,"off\n")){
            controller.recordError=true;preferences.recoverMoves=false;controller.save();
        }
    }
}
std::string mkMoveEvidence(MKBatch kind,const mewkit::Roster& batch){
    if(!preferences.recoverMoves||controller.recordError||today.explorer||!watchError.empty()||
       world.slot!=slotName||controller.slot!=slotName||profileDb!=g_snapshot.cat_database||
       delivery.pending||delivery.armed||mkMoveFile(kind).empty())return {};
    auto cfg=preferences;cfg.roomDay=cfg.teamDay=-1;cfg.outgoing.clear();
    cfg.decorSource=mewkit::DecorSource::All; // Display filter only, no effect on moves.
    std::ostringstream settings;mkWriteConfig(settings,cfg,watch.goals);
    return mewkit::same_day::evidence(g_snapshot,profiles,world,batch,kind==MKBatch::Team,settings.str());
}
MKBatch proposal=MKBatch::None,executing=MKBatch::None;
bool mkDefenseSwitch(){
    if(!controller.team||controller.teamDay!=g_snapshot.game_day||!today.complete||!world.effects||
       !mewkit::same_day::valid(slotName)||slotName!=world.slot||controller.slot!=slotName||
       !mkReturns.returnedForDefense(g_snapshot,world,profiles,preferences))return false;
    for(auto id:today.team){
        auto c=mewkit::findCat(g_snapshot,id);
        if(!c)continue; // Preserve the player's existing box occupants.
        if(!world.canBox.count(id)||!profiles.count(id))return false;
        auto& g=profiles.at(id);
        if(!g.retired||g.defended||!g.gains.empty()||g.dead||preferences.locked.count(id))return false;
    }
    return true;
}
struct MKRecheck {
    int boxed=0;
    bool canFill=false,rooms=false,team=false;
};
MKRecheck mkRecheck(){
    MKRecheck r;
    const auto& s=g_snapshot;
    if(s.game_day<0)return r;
    if(!world.box.empty())for(const auto& c:s.cats)if(c.location_key==world.box)++r.boxed;
    r.canFill=!today.holdBox&&mkAfter.issue.empty()&&!world.box.empty()&&r.boxed<4&&today.team.size()==4&&today.complete&&world.effects&&world.defenseKnown&&
        today.mission.issue.empty()&&std::any_of(today.team.begin(),today.team.end(),[&](auto id){
            return world.canBox.count(id)&&std::any_of(s.cats.begin(),s.cats.end(),[&](auto& c){
                return c.id==id&&c.location_key!=world.box;
            });
        });
    if(controller.owner!=s.cat_database||controller.slot!=slotName||slotName.empty()||world.slot!=slotName)return r;
    r.team=controller.loadedTeam==s.game_day&&r.canFill&&!mkDefenseSwitch();
    r.rooms=controller.loadedRooms==s.game_day&&today.complete&&today.safe&&today.shifts&&world.effects;
    return r;
}
std::map<MKId,std::string> expected;
std::map<std::string,mewkit::Capacity> predicted;
std::string mkDest(const std::string& k){
    return k.empty()?"未分配":k.rfind("box:",0)==0?"出征箱":mewkit::home(k)?MKLabel(k):"其他";
}
std::string mkName(MKId id){
    for(auto& c:g_snapshot.cats)if(c.id==id)return "#"+std::to_string(id)+" "+c.name;
    return "—";
}
std::string mkTeam(const std::vector<MKId>& ids){
    std::string text;
    for(auto id:ids){if(!text.empty())text+="  /  ";text+=mkName(id);}
    return text.empty()?"暂无":text;
}
