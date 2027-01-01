#include "breeding.hpp"
#include "auto_night.hpp"
#include "house_read.inl"
#include "origin.hpp"
#include "same_day.hpp"
#include "date.hpp"
#include "trait_catalog.generated.hpp"
#include <fstream>
#include <filesystem>
#include <sstream>
namespace {
using MKId=mewkit::Id;
using MKPair=mewkit::Pair;
struct MKEntry {std::string title,effect,search;int kind=0;};
mewkit::Watch watch;
mewkit::same_day::Alerts mkAlerts;
mewkit::Options preferences;
mewkit::HouseDate mkDate;
std::string slotName;
bool mkPrefsValid=false;
#ifdef MK_PLAYER
// Temporary controls never manufacture a campaign id. Empty slots cannot
// authorize disk receipts, donations or trial commands.
bool mkTemporary=false;
bool mkLiveOnly(){return mkTemporary&&slotName.empty();}
#endif
void mkStopForDate();
bool mkPersistent();
bool mkShowUpgrade=false;
unsigned profileMenu=0;
std::set<std::string> legacyGoals;
MKId profileDb=0;
mewkit::Profiles profiles;
mewkit::origin::Book mkOriginCard;
mewkit::origin::Trace mkOrigin;
std::map<std::string,MKEntry> catalog;
std::string focus,watchError,notice;
std::string pipeNotice;
ULONGLONG pipeUntil=0;
std::string mkPipeWarning(const roomcats::RoomSnapshot& s){
    auto id=mewkit::pipeOccupant(s);
    return id?"#"+std::to_string(id)+" 仍在投送管道。即使有余粮，过夜也可能挨饿。请先放回房间或处理投送。":"";
}
int mkPage=0,category=0;
bool onlyHits=false,skipKin=true;
bool mkResume=false;
char traitQuery[96]{};
MKId pinned=0;
MKId chosenA=0,chosenB=0;
ULONGLONG until=0,scanned=0;
bool rerank=true;
std::vector<MKPair> ranking;
std::string MKLower(std::string x);
std::string MKLabel(const std::string& key);
std::string MKTitle(const std::string& key){
    auto it=catalog.find(key);
    return it==catalog.end()?key:it->second.title;
}
void mkWriteConfig(std::ostream& out,const mewkit::Options& cfg,const std::set<std::string>& goals){
    for(auto& key:goals)out<<key<<"\n";
    for(auto id:cfg.locked)out<<"#"<<id<<"\n";
    if(cfg.decorSource!=mewkit::DecorSource::All)
        out<<"@decorSource "<<(cfg.decorSource==mewkit::DecorSource::Placed?"placed":"drawer")<<"\n";
    for(auto& [key,role]:cfg.uses)
        out<<"@roomUse "<<key<<' '<<(role==mewkit::RoomUse::Main?"main":role==mewkit::RoomUse::Second?"second":"housing")<<"\n";
    if(!cfg.focus.empty())out<<"!"<<cfg.focus<<"\n";
    if(!cfg.mateSkill.empty())out<<"@mateSkill "<<cfg.mateSkill<<"\n";
    if(!cfg.alternateActive.empty())out<<"@alternateActive "<<cfg.alternateActive<<"\n";
    if(cfg.fieldGraduate)out<<"@fieldGraduate\n";
    if(cfg.balanceLines)out<<"@balanceLines\n";
    if(cfg.skillFallback)out<<"@skillFallback\n";
    if(!cfg.phased)out<<"@seven\n";
    if(!cfg.parallel)out<<"@single\n";
#ifdef MK_BETA_PURE
    if(cfg.labParts)out<<"@labParts\n";
#ifdef MK_PLAYER
    for(auto [id,seed]:cfg.retiredUnlocked)out<<"@retiredUnlocked "<<id<<" "<<seed<<"\n";
    if(!cfg.autoLockRetired)out<<"@noAutoLockRetired\n";
    if(!cfg.furnish)out<<"@keepFurniture\n";
    if(!cfg.confirmGive)out<<"@skipGivePrompt\n";
    out<<"@player "<<cfg.minRoster<<" "<<int(cfg.allowBorrow)<<"\n";
#endif
    if(cfg.comfortMax)out<<"@comfortMax\n";
    if(cfg.pureExtra!=3||cfg.pureParty!=3)out<<"@pureCrew "<<cfg.pureExtra<<" "<<cfg.pureParty<<"\n";
#endif
    if(cfg.explore)out<<"@explore\n";
    if(cfg.explore&&cfg.wideExplore)out<<"@wideExplore\n";
    if(cfg.explore&&cfg.repeatParts)out<<"@repeatParts\n";
    out<<"@days "<<cfg.roomDay<<" "<<cfg.teamDay<<"\n";
    if(cfg.roomDay>=0&&cfg.plannedRooms)out<<"@plannedRooms "<<cfg.plannedRooms<<"\n";
    if(cfg.autoTeam&&cfg.teamDay>=0&&cfg.outgoing.size()==4){
        out<<"@outgoing";
        for(auto [id,seed]:cfg.outgoing)out<<' '<<id<<' '<<seed;
        out<<'\n';
    }
    out<<"@visitorDay "<<cfg.admitDay<<"\n";
#ifdef MK_PLAYER
    for(auto id:cfg.otherArrivals)out<<"@visitorId "<<id<<"\n";
#endif
    if(cfg.admitId)out<<"@visitorId "<<cfg.admitId<<"\n";
    if(cfg.autoAdmit)out<<"@admit\n";
    if(cfg.autoAdmit&&cfg.autoBatch)out<<"@batchVisitors\n";
    if(cfg.autoAdmit&&cfg.newBlood)out<<"@newblood\n";
    if(cfg.autoAdmit&&cfg.complement)out<<"@complement\n";
    if(cfg.autoClean)out<<"@clean\n";
    if(cfg.autoRemains&&cfg.autoRooms)out<<"@remains\n";
    if(cfg.rush)out<<"@rush\n";
    if(cfg.autoCull&&cfg.autoRooms)out<<"@autoCull\n";
    if(cfg.autoRooms)out<<"@rooms\n";
    if(cfg.autoTeam)out<<"@team\n";
    if(cfg.recoverMoves)out<<"@recoverMoves\n";
    if(!cfg.quest.empty())out<<"@quest "<<cfg.quest<<"\n";
    if(cfg.chapter)out<<"@chapter "<<cfg.chapter<<"\n";
    if(cfg.recipients!=63||cfg.unlocksOnly)out<<"@recipients "<<cfg.recipients<<" "<<int(cfg.unlocksOnly)<<"\n";
    out<<"@end\n";
}
bool mkReadConfig(std::istream& in,mewkit::Options& cfg,std::set<std::string>& goals){
    std::string line;
    cfg={};goals.clear();
    bool ok=true,end=false,days=false,scope=false;
#ifdef MK_BETA_PURE
    bool crew=false;
#ifdef MK_PLAYER
    bool playerSeen=false;
#endif
#endif
    while(std::getline(in,line)){
        if(line.empty())continue;
        if(line.size()>190||end){ok=false;continue;}
        if(line[0]=='#'){
            char* last=nullptr;auto id=std::strtoull(line.c_str()+1,&last,10);
            if(id&&last&&!*last&&line[1]!='-')cfg.locked.insert(id);else ok=false;
        }else if(line[0]=='!'){
            if(!cfg.focus.empty()||line.size()==1)ok=false;
            else cfg.focus=line.substr(1);
        }else if(line.rfind("@mateSkill ",0)==0){
            if(!cfg.mateSkill.empty()||line.size()==11)ok=false;
            else cfg.mateSkill=line.substr(11);
        }
        else if(line.rfind("@alternateActive ",0)==0){
            if(!cfg.alternateActive.empty()||line.size()==17)ok=false;
            else cfg.alternateActive=line.substr(17);
        }
        else if(line=="@decorSource placed"||line=="@decorSource drawer"){
            if(cfg.decorSource!=mewkit::DecorSource::All)ok=false;
            cfg.decorSource=line=="@decorSource placed"?mewkit::DecorSource::Placed:mewkit::DecorSource::Drawer;
        }
        else if(line.rfind("@roomUse ",0)==0){
            using mewkit::RoomUse;
            std::istringstream stream(line.substr(9));std::string key,name,extra;
            stream>>key>>name;
            auto role=name=="main"?RoomUse::Main:name=="second"?RoomUse::Second:name=="housing"?RoomUse::Housing:RoomUse::Auto;
            if((stream>>extra)||role==RoomUse::Auto||!mewkit::home(key)||cfg.uses.count(key)||
               (mewkit::breedingUse(role)&&mewkit::assigned(cfg.uses,role)))ok=false;
            else cfg.uses[key]=role;
        }
        else if(line=="@fieldGraduate"){
            if(cfg.fieldGraduate)ok=false;
            cfg.fieldGraduate=true;
        }
        else if(line=="@balanceLines"){
            if(cfg.balanceLines)ok=false;
            cfg.balanceLines=true;
        }
        else if(line=="@skillFallback"){
            if(cfg.skillFallback)ok=false;
            cfg.skillFallback=true;
        }
        else if(line=="@seven")cfg.phased=false;
        else if(line=="@single")cfg.parallel=false;
#ifdef MK_BETA_PURE
        else if(line=="@comfortMax"){if(cfg.comfortMax)ok=false;cfg.comfortMax=true;}
#ifdef MK_PLAYER
        else if(line.rfind("@retiredUnlocked ",0)==0){
            std::istringstream row(line.substr(17));MKId id=0,seed=0;std::string rest;
            if(line.find('-')!=line.npos||!(row>>id>>seed)||!id||!seed||seed==UINT64_MAX||
               (row>>rest)||!cfg.retiredUnlocked.emplace(id,seed).second)ok=false;
        }
        else if(line=="@noAutoLockRetired"){if(!cfg.autoLockRetired)ok=false;cfg.autoLockRetired=false;}
        else if(line=="@keepFurniture"){if(!cfg.furnish)ok=false;cfg.furnish=false;}
        else if(line=="@skipGivePrompt"){if(!cfg.confirmGive)ok=false;cfg.confirmGive=false;}
        else if(line.rfind("@player ",0)==0){
            std::istringstream row(line.substr(8));
            int floor,borrow;std::string rest;
            if(playerSeen||!(row>>floor>>borrow)||floor<0||floor>64||(borrow!=0&&borrow!=1)||(row>>rest))ok=false;
            else{playerSeen=true;cfg.minRoster=floor;cfg.allowBorrow=borrow!=0;}
        }
#endif
        else if(line.rfind("@pureCrew ",0)==0){
            if(crew||line.size()!=13||line[10]<'0'||line[10]>'4'||line[11]!=' '||
               line[12]<'1'||line[12]>'4')ok=false;
            else{crew=true;cfg.pureExtra=line[10]-'0';cfg.pureParty=line[12]-'0';}
        }
        else if(line=="@labParts"){
            if(!mewkit::lab::staged||mewkit::lab::fault||cfg.labParts)ok=false;
            else cfg.labParts=true;
        }
#endif
        else if(line=="@explore")cfg.explore=true;
        else if(line=="@wideExplore"){if(cfg.wideExplore)ok=false;cfg.wideExplore=true;}
        else if(line=="@repeatParts")cfg.repeatParts=true;
        else if(line=="@rooms")cfg.autoRooms=true;
        else if(line.rfind("@plannedRooms ",0)==0){
            std::istringstream stream(line.substr(14));std::string extra;
            if(cfg.plannedRooms||!(stream>>cfg.plannedRooms)||cfg.plannedRooms<1||
               cfg.plannedRooms>5||(stream>>extra))ok=false;
        }
        else if(line=="@team")cfg.autoTeam=true;
        else if(line=="@recoverMoves")cfg.recoverMoves=true;
        else if(line.rfind("@recipients ",0)==0){
            std::istringstream stream(line.substr(12));int mask=-1,only=-1;std::string extra;
            if(scope||!(stream>>mask>>only)||(stream>>extra)||mask<0||mask>63||only<0||only>1)ok=false;
            else {cfg.recipients=mask;cfg.unlocksOnly=only!=0;}
            scope=true;
        }
        else if(line.rfind("@chapter ",0)==0){
            std::istringstream stream(line.substr(9));int id=0;std::string extra;
            if(cfg.chapter||!(stream>>id)||(stream>>extra)||!mewkit::route(id))ok=false;
            else cfg.chapter=id;
        }
        else if(line.rfind("@quest ",0)==0){
            auto key=line.substr(7);
            auto item=mewkit::lookupItem(key);
            if(!item||!item->quest||!cfg.quest.empty())ok=false;else cfg.quest=key;
        }
        else if(line=="@admit")cfg.autoAdmit=true;
        else if(line=="@batchVisitors")cfg.autoBatch=true;
        else if(line=="@newblood")cfg.newBlood=true;
        else if(line=="@complement")cfg.complement=true;
        else if(line=="@clean")cfg.autoClean=true;
        else if(line=="@rush"){if(cfg.rush)ok=false;cfg.rush=true;}
        else if(line=="@autoCull"){if(cfg.autoCull)ok=false;cfg.autoCull=true;}
        else if(line=="@remains"){
            if(cfg.autoRemains)ok=false;
            cfg.autoRemains=true;
        }
        else if(line.rfind("@visitorId ",0)==0){
            std::istringstream stream(line.substr(11));std::string extra;
#ifdef MK_PLAYER
            if(cfg.admitId)cfg.otherArrivals.insert(cfg.admitId);
#endif
            if(!(stream>>cfg.admitId)||!cfg.admitId||(stream>>extra))ok=false;
        }
        else if(line.rfind("@visitorDay ",0)==0){
            std::istringstream stream(line.substr(12));std::string extra;
            if(!(stream>>cfg.admitDay)||cfg.admitDay< -1||(stream>>extra))ok=false;
        }
        else if(line.rfind("@outgoing ",0)==0){
            if(!days||cfg.teamDay<0||!cfg.outgoing.empty()||line.find_first_not_of("0123456789 ",10)!=std::string::npos)ok=false;
            std::istringstream stream(line.substr(10));std::string extra;
            for(int n=0;n<4;++n){
                MKId id=0,seed=0;
                if(!(stream>>id>>seed)||!id||id==UINT64_MAX||!seed||seed==UINT64_MAX||
                   !cfg.outgoing.emplace(id,seed).second)ok=false;
            }
            if(stream>>extra)ok=false;
        }
        else if(line=="@end")end=true;
        else if(line.rfind("@days ",0)==0){
            std::istringstream stream(line.substr(6));std::string extra;
            if(days||!(stream>>cfg.roomDay>>cfg.teamDay)||cfg.roomDay< -1||cfg.teamDay< -1||(stream>>extra))ok=false;
            days=true;
        }else if(catalog.count(line)||line.rfind("A/",0)==0||line.rfind("P/",0)==0)goals.insert(line);
        else ok=false;
    }
    if((!cfg.uses.empty()||cfg.decorSource!=mewkit::DecorSource::All)&&(!end||!days))ok=false;
#ifdef MK_BETA_PURE
    if(crew&&(!days||!end))ok=false;
#endif
    if(!cfg.focus.empty()&&!goals.count(cfg.focus)){cfg.focus.clear();ok=false;}
    if(!cfg.mateSkill.empty()&&(!days||!end||!goals.count(cfg.mateSkill)||
       !mewkit::complementarySkills(cfg.focus,cfg.mateSkill)))ok=false;
    if(cfg.fieldGraduate&&(!days||!end||!mewkit::graduateGoal(cfg,goals)))ok=false;
    if(cfg.balanceLines&&!cfg.fieldGraduate)ok=false;
    if(!cfg.alternateActive.empty()&&(!days||!end||!mewkit::canAlternate(cfg,goals)))ok=false;
    if(cfg.skillFallback&&(!days||!end||!cfg.mateSkill.empty()||!mewkit::graduateGoal(cfg,goals)))ok=false;
    if(!cfg.outgoing.empty()&&(!cfg.autoTeam||cfg.outgoing.size()!=4))ok=false;
    if(in.bad()||((cfg.autoRooms||cfg.autoTeam||cfg.autoAdmit||cfg.autoClean||cfg.explore||cfg.recoverMoves||days||scope)&&(!end||!days)))ok=false;
    if((cfg.repeatParts||cfg.wideExplore)&&!cfg.explore)ok=false;
    if(cfg.plannedRooms&&(!days||!end||cfg.roomDay<0))ok=false;
    if((cfg.autoRemains||cfg.autoCull)&&!cfg.autoRooms)ok=false;
    if((cfg.autoCull||cfg.rush)&&(!days||!end))ok=false;
    if((cfg.newBlood||cfg.autoBatch||cfg.complement)&&!cfg.autoAdmit)ok=false;
    if(!ok)cfg.complement=cfg.autoRemains=cfg.rush=cfg.autoCull=false;
    if(!ok){cfg.uses.clear();cfg.decorSource=mewkit::DecorSource::All;
        cfg.outgoing.clear();cfg.mateSkill.clear();cfg.recoverMoves=false;cfg.resetSkillPolicy();}
    if(!ok&&scope)cfg.recipients=0;
    if(!ok)cfg.autoClean=cfg.explore=cfg.wideExplore=cfg.repeatParts=cfg.newBlood=cfg.autoBatch=cfg.autoAdmit=cfg.autoRooms=cfg.autoTeam=false;
    return ok;
}
void mkDisableActions(){
    preferences.rush=preferences.autoCull=false;
    preferences.autoRemains=false;
    preferences.complement=preferences.recoverMoves=preferences.autoClean=preferences.explore=preferences.wideExplore=preferences.repeatParts=preferences.newBlood=
        preferences.autoBatch=preferences.autoAdmit=preferences.autoRooms=preferences.autoTeam=false;
    preferences.admitDay=preferences.roomDay=preferences.teamDay=-1;
    preferences.admitId=0;preferences.outgoing.clear();
#ifdef MK_PLAYER
    preferences.otherArrivals.clear();
#endif
}
void mkCheckDate(int day){
    mkDate.observe(day);
    if(!mkDate.paused())return;
    mkDisableActions();
    watchError=mkDate.failed?"家园日期记录异常，已暂停托管":"日期回退，托管与投送已暂停";
    mkStopForDate();
}
void mkReadPrefs(const std::filesystem::path& dir,const std::string& profile,int day){
    mkDate={};mkPrefsValid=false;
#ifdef MK_PLAYER
    mkTemporary=false;
    if(profile.empty()&&!mewkit::lab::probe()&&!mewkit::lab::staged){
        preferences={};watchError.clear();watch.goals.clear();legacyGoals.clear();
        mkOrigin={};mkOriginCard={};
        preferences.rush=preferences.phased=preferences.complement=preferences.newBlood=true;
        mkTemporary=mkPrefsValid=true;
        return;
    }
#endif
    preferences={};watchError.clear();watch.goals.clear();legacyGoals.clear();
    mkOrigin={};mkOriginCard=mewkit::origin::Book::load(dir,profile);
    if(mkOriginCard.preparing){
        watchError="来猫数量试验期间暂停托管、投送和保存设置。";
        return;
    }
    if(profile.empty()){
        watchError="尚未确认存档身份，已暂停自动操作，设置仅临时生效。";
        return;
    }
#ifdef MK_PLAYER
    auto file=dir/("player014-"+profile+".txt");
    for(auto prior:{"player012-","player011-","player01-"}){
        std::error_code fileError;
        if(std::filesystem::exists(file,fileError))break;
        if(fileError){watchError="无法核验玩家版设置，已暂停";return;}
        file=dir/(prior+profile+".txt");
    }
#else
    auto file=dir/("assistant-"+profile+".txt");
#endif
    std::ifstream in(file);
    if(in){
        if(!mkReadConfig(in,preferences,watch.goals))watchError="配置不完整，已停用自动功能";
    }else{
        std::error_code ec;
        if(std::filesystem::exists(file,ec)||ec){watchError="无法读取当前进度设置，已暂停";return;}
#ifdef MK_BETA_PURE
        if(catalog.count("M/head/759"))watch.goals.insert("M/head/759");
#endif
        // Older files were keyed only by slot. Never bind their IDs, dates
        // or automatic actions. Import only watched definitions on request.
        auto base=profile.substr(0,15);
        std::ifstream old(dir/("assistant-"+base+".txt"));
        if(!old&&base=="steamcampaign01"){old.clear();old.open(dir/"breeding-targets.txt");}
        mewkit::Options ignored;
        if(old&&!mkReadConfig(old,ignored,legacyGoals))legacyGoals.clear();
    }
#ifdef MK_PLAYER
    if(!std::filesystem::exists(file)){
        std::ifstream old(dir/("assistant-"+profile+".txt"));
        if(old){
            mewkit::Options legacy;std::set<std::string> ignored;
            if(mkReadConfig(old,legacy,ignored))preferences.locked=legacy.locked;
            else watchError="旧版锁定名单无法核验，请先检查设置";
        }
    }
    preferences.autoAdmit=preferences.autoRooms=preferences.autoClean=preferences.autoCull=false;
    preferences.autoRemains=preferences.autoTeam=preferences.recoverMoves=false;
    preferences.outgoing.clear();
    preferences.rush=preferences.phased=preferences.complement=preferences.newBlood=true;
#endif
    if(day!=preferences.teamDay)preferences.outgoing.clear();
    mkPrefsValid=watchError.empty();
    int last=std::max({preferences.roomDay,preferences.teamDay,preferences.admitDay});
    if(mkPersistent()&&mewkit::same_day::valid(profile)){
        mkDate.bind(dir,profile,last);
        mkCheckDate(day);
    }else if(day<last){
        mkDisableActions();
        watchError="日期回退，请复核锁定和目标后重新启用";
    }
}
#ifdef MK_PANEL_TEST
std::filesystem::path mkTestRoot;
bool mkPersistent(){return !mkTestRoot.empty();}
#else
bool mkPersistent(){return true;}
#endif
std::filesystem::path MKSettings(){
#ifdef MK_PANEL_TEST
    auto dir=mkTestRoot;
#else
    auto dir=mewkit::lab::storage(std::filesystem::u8path(g_ini_path).parent_path(),mewkit::lab::probe());
#endif
#ifdef MK_PLAYER
    return dir/("player014-"+slotName+".txt");
#else
    return dir/("assistant-"+slotName+".txt");
#endif
}
#ifdef MK_PLAYER
#include "player_house.inl"
#endif
bool mkWritePrefs(){
    auto file=MKSettings(),temp=file;temp+=".tmp";
    std::ofstream out(temp,std::ios::trunc);
#ifdef MK_PLAYER
    auto local=preferences;
    local.autoRooms=local.autoTeam=local.autoAdmit=local.autoClean=local.autoRemains=local.autoCull=false;
    local.recoverMoves=local.autoBatch=false;
    mkWriteConfig(out,local,watch.goals);
#else
    mkWriteConfig(out,preferences,watch.goals);
#endif
    out.close();
    return out&&mewkit::storage::replaceClosed(temp,file);
}
void MKSave(){
#ifdef MK_PLAYER
    if(mkPersistent()&&mkPrefsValid&&!mkDate.paused()&&!mkOriginCard.preparing&&
       g_snapshot.in_house&&g_snapshot.valid&&!g_snapshot.suspended&&profileDb==g_snapshot.cat_database&&
       profileMenu==mewkit::clean::menuGeneration)playerHouse.save(g_snapshot);
    if(mkLiveOnly())return;
#endif
    if(!mkPersistent()||mkDate.paused()||mkOriginCard.preparing)return;
    watchError.clear();
    if(slotName.empty()){watchError="档位未识别，仅本次生效";return;}
    if(!mkWritePrefs())watchError="保存失败，仅本次生效";
}
}
#include "journal.inl"
#include "returns.hpp"
namespace {
mewkit::ReturnBook mkReturns;
void mkObserveReturns(const roomcats::RoomSnapshot& s,bool defenseReady=false){
    if(mkDate.paused())return;
    std::filesystem::path file,legacy;
    if(mkPersistent()&&!slotName.empty()){
        file=MKSettings().parent_path()/("returns2-"+slotName+".txt");
        legacy=MKSettings().parent_path()/("returns-"+slotName+".txt");
    }
    mkReturns.bind(slotName,file,legacy);
    if(mkReturns.observe(s,profiles,defenseReady)&&!file.empty()&&!mkReturns.save(file))mkReturns.failed=true;
    for(auto& [id,g]:profiles)for(auto& [key,lv]:g.gains){
        auto change=mewkit::gainText(key,lv,g.skills.at(key));
        mkJournal.add(s.game_day,"归来技能 #"+std::to_string(id)+"   "+key+"   "+MKTitle(key)+"   "+change);
    }
}
void MKCatalog(){
    if(!catalog.empty())return;
    const std::set<std::string> diseases={
#include "diseases.inl"
    };
    const std::map<std::string,std::string> parts={{"body","身体"},{"eyes","眼睛"},{"ears","耳朵"},{"eyebrows","眉毛"},
        {"mouth","嘴巴"},{"tail","尾巴"},{"head","头部"},{"texture","毛发"},{"legs","腿部"}};
    for(auto& d:kMutationDefinitions){
        std::string key=std::string("M/")+d.category+"/"+std::to_string(d.id);
        auto name=parts.at(d.category)+" "+std::to_string(d.id);
        catalog[key]={name,d.effect,MKLower(key+name+d.effect+d.effect_en),1};
    }
    for(auto& d:kDisorderDefinitions){
        std::string key=std::string("D/")+d.id;
        if(!d.level)catalog[key]={d.name,d.effect,MKLower(key+d.name+d.name_en+d.effect+d.effect_en),diseases.count(d.id)?2:3};
    }
    static const std::pair<const char*,const char*> translations[]={
#include "skills.inl"
    };
    for(auto& [raw,title]:translations){
        std::string key=raw;
        catalog[key]={title,key,MKLower(key+title),key[0]=='A'?6:7};
    }
}
void mkSyncClean(const roomcats::RoomSnapshot& s){
    auto& clean=mewkit::clean::state;
    if(clean.owner!=s.cat_database||!s.cat_database||s.suspended||!s.in_house||!s.valid)return;
    const bool enabled=preferences.autoClean&&!slotName.empty()&&profileDb==s.cat_database&&watchError.empty();
    if(enabled!=bool(clean.automatic))clean.request(enabled,false,s.cat_database);
}
void MKLoad(const roomcats::RoomSnapshot& s){
    auto slot=mkSlot(s);
    auto menu=mewkit::clean::menuGeneration.load();
    if(profileDb==s.cat_database&&slotName==slot&&menu==profileMenu){
        if(mkDate.slot.empty()||mkDate.observed==s.game_day){mkSyncClean(s);return;}
        if(!mkDate.paused()&&s.game_day>mkDate.observed){
            mkCheckDate(s.game_day);mkSyncClean(s);return;
        }
        // Also re-read when the game reuses its database and scene.
    }
    bool follow=!slot.empty()&&slot==slotName&&watch.day>=0&&s.game_day==watch.day+1;
#ifdef MK_PLAYER
    const bool sameHouse=profileDb==s.cat_database&&profileMenu==menu&&s.cat_database&&
        (slot.empty()||slotName.empty())&&mkPrefsValid&&!mkDate.paused();
    auto savedLocks=sameHouse?preferences.locked:std::set<MKId>{};
#endif
    profileDb=s.cat_database;slotName=slot;profileMenu=menu;
    if(mkPersistent()){
        if(follow){watch.database=s.cat_database;watch.goals.clear();}
        else watch={};
        focus.clear();until=0;onlyHits=false;
        mkReadPrefs(MKSettings().parent_path(),slot,s.game_day);
#ifdef MK_PLAYER
        playerHouse={};
        if(sameHouse&&mkPrefsValid&&!mkDate.paused())
            preferences.locked.insert(savedLocks.begin(),savedLocks.end());
#endif
    }
    mkSyncClean(s);
}
void MKRefresh(const roomcats::RoomSnapshot& s){
    MKCatalog();rerank=true;
    if(!s.valid||s.suspended||!s.in_house||!s.cat_database)return;
    MKLoad(s);
#ifndef MK_PANEL_TEST
    profiles.clear();
    for(auto& c:s.cats)if(c.details.valid){
        if(auto g=mewkit::genes(c.id,c.details.revision))profiles.emplace(c.id,*g);
    }
#endif
#ifdef MK_PLAYER
    if(mkPersistent()&&mkPrefsValid&&!mkDate.paused()&&!mkOriginCard.preparing){
        bool changed=playerHouse.restore(s);
        if(playerHouse.protectRetired(s)||changed)MKSave();
    }
#endif
    for(auto& [id,g]:profiles)for(auto& [key,level]:g.skills)if(!catalog.count(key))
        catalog[key]={key,key,MKLower(key),key[0]=='A'?6:7};
    if(mkDate.paused()){
        watch.update(s,profiles);until=0;
        return;
    }
    if(watch.database!=s.cat_database||watch.day>s.game_day){until=0;pinned=0;onlyHits=false;}
    if(mkPersistent()){
        mkAlerts.bind(MKSettings().parent_path(),slotName,s.game_day);
        if(watch.database!=s.cat_database||watch.day>s.game_day){
            watch.known.clear();watch.unread.clear();watch.database=s.cat_database;watch.day=s.game_day;
        }
        mkAlerts.restore(watch,profiles);
    }
    if(watch.update(s,profiles)&&!watch.unread.empty()){
        const auto& hit=watch.latest;
        notice="发现繁育目标  "+MKTitle(hit.second)+"  #"+std::to_string(hit.first);
        for(auto& c:s.cats)if(c.id==hit.first){notice+=" "+c.name;break;}
        if(watch.discoveries>1)notice+="  等 "+std::to_string(watch.discoveries)+" 项";
        notice+="\n猫舍分房 → 目标提醒   未读 "+std::to_string(watch.unread.size())+" 项";
        until=GetTickCount64()+12000;
        Log("MK_TARGET "+std::to_string(s.game_day)+" "+std::to_string(hit.first)+" "+hit.second);
    }
    if(watch.unread.empty())until=0;
    if(mkPersistent())mkAlerts.save(MKSettings().parent_path(),watch,profiles);
    mkJournal.observe(s,profiles,watch);
    mkObserveReturns(s);
}
#ifndef MK_PANEL_TEST
void MKScan(bool tracking){
#if defined(MK_PLAYER) && defined(MK_PX_LIVE) && !defined(MK_PANEL_TEST)
    // NPC offices retain the old snapshot. It must not refresh profiles or
    // replace the current save identity while the house is unavailable.
    if(!g_has_house&&g_snapshot.in_house)return;
#endif
    MKCatalog();
    const auto now=GetTickCount64();
    auto warn=[&](const roomcats::RoomSnapshot& s){
        pipeNotice=roomcats::HasPendingCatAction()||s.suspended?"":mkPipeWarning(s);
        pipeUntil=pipeNotice.empty()?0:now+2300;
    };
    if(tracking){
        if(scanned!=g_last_poll){scanned=g_last_poll;warn(g_snapshot);MKRefresh(g_snapshot);}
    }else if(now-scanned>=1200){
        scanned=now;
        auto image=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        auto s=roomcats::ReadFocusedRoom(image,false);
        if(s.in_house&&s.valid&&!s.suspended){
            MKLoad(s);
            mkResume=preferences.autoRooms||preferences.autoTeam||preferences.autoAdmit;
        }
        if(watch.goals.empty()){
            until=0;
            // The native pipe slot is populated before its occupied flag is refreshed.
            MKId list=0,occupant=0;
            if(!s.valid||!s.in_house||!s.pipe||!mkRead(s.pipe+0x100,list)||!list||
               !mkRead(list,occupant)||!occupant){pipeUntil=0;return;}
        }
        s=roomcats::ReadFocusedRoom(image,true,true);
        warn(s);
        if(s.in_house&&s.valid&&!s.suspended){
            MKRefresh(s);
            if(now<until){
                roomcats::SetLanguage(roomcats::Language::Chinese);
                g_font_glyphs.AddText(notice.c_str());g_font_scan_pending=true;
            }
        }else until=0;
    }
}
std::string mkDialogueNotice();
bool MKShowing(){return !g_open&&(std::max(pipeUntil,until)>GetTickCount64()||!mkDialogueNotice().empty());}
void MKToast(){
    if(mewkit::lab::diagnostic()){
        auto draw=ImGui::GetForegroundDrawList();
        bool ok=mewkit::lab::staged&&!mewkit::lab::fault;
        auto label=!ok?"测试未就绪，请退出游戏":mewkit::lab::matched?
            "开发副本 B · 数据库已核对":"开发副本 · 只选 B 槽";
        auto& trial=mewkit::overnight::run;
        std::string status=label;
        if(ok&&trial.active())status="连续过夜 "+std::to_string(trial.day.load())+" / "+
            std::to_string(trial.last.load())+" · 打开名单或按 Esc 停止";
        if(ok&&trial.step==mewkit::overnight::Step::Complete)status="连续过夜已完成 · "+std::to_string(trial.day.load())+" 天";
        if(ok&&trial.untilSeven()&&trial.active())status="寻找亲生全 7 · 第 "+std::to_string(trial.day.load())+" 天 · 打开名单或按 Esc 停止";
        if(ok&&trial.winner)status="发现全 7 幼猫 #"+std::to_string(trial.winner.load())+" · 第 "+std::to_string(trial.day.load())+" 天 · 已暂停待核对";
        if(ok&&trial.step==mewkit::overnight::Step::Stopped)status="连续过夜已停止 · 请检查记录";
        label=status.c_str();
        auto width=ImGui::CalcTextSize(label).x+28;
        float x=(ImGui::GetIO().DisplaySize.x-width)*.5f;
        draw->AddRectFilled({x,4},{x+width,ImGui::GetFontSize()+20},
            ok?IM_COL32(21,76,79,240):IM_COL32(124,41,31,245),6);
        draw->AddText({x+14,12},IM_COL32_WHITE,label);
    }
    auto size=ImGui::GetIO().DisplaySize;
    auto dialogue=mkDialogueNotice();
    if(!dialogue.empty()){
        auto draw=ImGui::GetForegroundDrawList();
        float y=mewkit::lab::diagnostic()?ImGui::GetFontSize()+26:4;
        float width=ImGui::CalcTextSize(dialogue.c_str()).x+28;
        float x=(size.x-width)*.5f;
        draw->AddRectFilled({x,y},{x+width,y+ImGui::GetFontSize()+16},IM_COL32(36,32,27,245),6);
        draw->AddText({x+14,y+8},IM_COL32(255,224,117,255),dialogue.c_str());
    }
    if(g_open||std::max(pipeUntil,until)<=GetTickCount64())return;
    ImGui::SetNextWindowPos({size.x*.5f,size.y*.8f},ImGuiCond_Always,{.5f,.5f});
    ImGui::SetNextWindowBgAlpha(.94f);
    ImGui::PushStyleColor(ImGuiCol_WindowBg,IM_COL32(36,32,27,245));
    if(ImGui::Begin("##MKNotice",nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoDecoration|
       ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoFocusOnAppearing)){
        ImGui::PushTextWrapPos(size.x*.8f);
        if(pipeUntil>GetTickCount64())ImGui::TextColored({1,.74f,.46f,1},"%s",pipeNotice.c_str());
        if(until>GetTickCount64())ImGui::TextColored({1,.88f,.46f,1},"%s",notice.c_str());
        ImGui::PopTextWrapPos();
    }
    ImGui::End();ImGui::PopStyleColor();
}
#endif
bool MKButton(const char*s){return roomcats::ui::Button(s);}
void mkMarkRead(MKId id=0){
    for(auto i=watch.unread.begin();i!=watch.unread.end();){
        if(!id||i->first==id)i=watch.unread.erase(i);
        else ++i;
    }
    until=0;
    if(mkPersistent())mkAlerts.save(MKSettings().parent_path(),watch,profiles);
}
void MKTargets(){
    const float em=ImGui::GetFontSize();
    auto& s=g_snapshot;
    if(MKButton("返回分房"))mkPage=0;
    ImGui::SameLine();if(MKButton("毕业路线")){
        mkShowUpgrade=mewkit::activeUpgrades().count(preferences.focus)||mewkit::activeUpgrades().count(preferences.mateSkill);
        mkPage=6;return;
    }
    ImGui::SameLine();ImGui::SetNextItemWidth(14*em);
    ImGui::InputTextWithHint("##traits","名称、编号或效果",traitQuery,sizeof(traitQuery));
    ImGui::SameLine();ImGui::Text("关注 %zu 项   未读 %zu 项",watch.goals.size(),watch.unread.size());
    if(!watch.unread.empty()){
        ImGui::SameLine();if(MKButton("查看提醒"))mkPage=5;
        ImGui::SameLine();if(MKButton("全部已读"))mkMarkRead();
    }
    if(mkAlerts.failed)ImGui::TextWrapped("提醒记录写入失败，重读后可能再次提示。目标仍受保护。");
    const char* cats[]={"全部","变异","疾病","其他障碍","已有","已关注","主动","被动"};
    for(int i=0;i<8;++i){
        if(i)ImGui::SameLine();
        auto title=(category==i?"[":"")+std::string(cats[i])+(category==i?"]":"");
        if(MKButton(title.c_str()))category=i;
    }
    ImGui::SameLine();ImGui::TextDisabled("%s",watchError.empty()?"悬停查看详情":watchError.c_str());
    auto query=MKLower(traitQuery);
    ImGui::PushID(category);
    if(ImGui::BeginTable("##targets",5,ImGuiTableFlags_RowBg|ImGuiTableFlags_ScrollY|ImGuiTableFlags_BordersInnerH,
                          {0,std::max(em*3,ImGui::GetContentRegionAvail().y-2*em)})){
        ImGui::TableSetupScrollFreeze(0,1);
        const char* titles[]={"关注","目标","效果","携带","选种"};
        const float widths[]={3.6f,12,0,5,5};
        for(int i=0;i<5;++i)ImGui::TableSetupColumn(titles[i],i==2?ImGuiTableColumnFlags_WidthStretch:ImGuiTableColumnFlags_WidthFixed,em*widths[i]);
        ImGui::TableHeadersRow();
        for(auto& [key,e]:catalog){
            bool on=watch.goals.count(key)>0;
            int n=watch.counts.count(key)?watch.counts.at(key):0;
            if((((category>=1&&category<=3)||category>=6)&&e.kind!=category)||(category==4&&!n)||(category==5&&!on)||
              (!query.empty()&&e.search.find(query)==std::string::npos))continue;
            ImGui::PushID(key.c_str());ImGui::TableNextRow();
            if(ImGui::TableSetColumnIndex(0)&&ImGui::Checkbox("##track",&on)){
                if(on)watch.goals.insert(key);
                else {
                    watch.goals.erase(key);
                    if(preferences.alternateActive==key)preferences.alternateActive.clear();
                    if(preferences.focus==key||preferences.mateSkill==key){
                        preferences.mateSkill.clear();preferences.resetSkillPolicy();
                    }
                    if(preferences.focus==key)preferences.focus.clear();
                    if(focus==key)focus.clear();
                    if(watch.goals.empty())onlyHits=false;
                }
                MKSave();MKRefresh(s);
            }
            ImGui::TableNextColumn();ImGui::TextUnformatted(e.title.c_str());
            if(ImGui::IsItemHovered())ImGui::SetTooltip("%s  %s\n%s",cats[e.kind],key.c_str(),e.effect.c_str());
            ImGui::TableNextColumn();
            auto preview=e.effect.substr(0,e.effect.find('\n'));
            ImGui::TextUnformatted(preview.c_str());
            if(ImGui::IsItemHovered()){ImGui::BeginTooltip();ImGui::PushTextWrapPos(30*em);ImGui::TextUnformatted(e.effect.c_str());ImGui::PopTextWrapPos();ImGui::EndTooltip();}
            ImGui::TableNextColumn();ImGui::Text("%d",n);
            if(n&&ImGui::IsItemHovered()){
                ImGui::BeginTooltip();
                for(auto& c:s.cats)if(profiles.count(c.id)&&profiles.at(c.id).has(key))ImGui::Text("#%llu %s  %s",static_cast<unsigned long long>(c.id),c.name.c_str(),c.location_label.c_str());
                ImGui::EndTooltip();
            }
            ImGui::TableNextColumn();
            if(n&&MKButton("配对")){focus=key;mkPage=2;chosenA=chosenB=0;rerank=true;mk.message.clear();}
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::PopID();
    ImGui::Text("勾选后在家园提醒，按存档进度保存。未读按猫和条目计。未读取 %d 只",watch.missing);
}
void MKPairs(){
    auto& s=g_snapshot;float em=ImGui::GetFontSize();
    if(MKButton("返回分房"))mkPage=0;
    ImGui::SameLine();if(MKButton("切换目标")){mkPage=1;category=4;}
    ImGui::SameLine();if(MKButton("全 7 优先")){focus.clear();chosenA=chosenB=0;rerank=true;}
    ImGui::SameLine();if(ImGui::Checkbox("避开亲子和同胞",&skipKin)){rerank=true;chosenA=chosenB=0;}
    if(pinned){ImGui::SameLine();if(MKButton("解除固定")){pinned=0;rerank=true;}}
    if(rerank){
        ranking=mewkit::pairs(s,profiles,focus,pinned,skipKin);
        rerank=false;
    }
    auto name=focus.empty()?std::string("全 7"):MKTitle(focus);
    if(pinned)name+="  固定 #"+std::to_string(pinned);
    ImGui::Text("%s  /  候选 %zu 对  /  未读取 %d 只",name.c_str(),ranking.size(),watch.missing);
    const bool disorder=focus.rfind("D/",0)==0;
    ImGui::TextDisabled("%s",disorder?"抽中率只计亲本选槽。未计配对成功率、额外家具与写入限制。":
        "覆盖为至少一方是 7 的项数，固定为两方同为 7 的项数。未计房间效果。");
    if(!mk.plans.empty()||!mk.selected.empty()){
        ImGui::TextWrapped("请先回分房处理待办和选择，再生成新方案。");return;
    }
    ImGui::PushID(name.c_str());
    if(ImGui::BeginTable("##pairs",7,ImGuiTableFlags_RowBg|ImGuiTableFlags_ScrollY|ImGuiTableFlags_BordersInnerH,
        {0,std::max(em*3,ImGui::GetContentRegionAvail().y-5*em)})){
        ImGui::TableSetupScrollFreeze(0,1);
        const char* titles[]={"亲本甲","亲本乙","覆盖","固定",disorder?"抽中率":"携带","谱系","方案"};
        const float widths[]={0,0,3,3,5,5,4};
        for(int i=0;i<7;i++)ImGui::TableSetupColumn(titles[i],i<2?ImGuiTableColumnFlags_WidthStretch:ImGuiTableColumnFlags_WidthFixed,em*widths[i]);
        ImGui::TableHeadersRow();
        ImGuiListClipper clip;clip.Begin(int(ranking.size()));
        while(clip.Step())for(int i=clip.DisplayStart;i<clip.DisplayEnd;++i){
            auto& p=ranking[i];auto a=mewkit::findCat(s,p.a),b=mewkit::findCat(s,p.b);
            if(!a||!b)continue;
            ImGui::PushID(i);ImGui::TableNextRow();
            for(auto c:{a,b}){
                ImGui::TableNextColumn();
                auto& g=profiles.at(c->id);
                ImGui::Text("%s%llu %s",g.has(focus)?"*":"",static_cast<unsigned long long>(c->id),c->name.c_str());
                if(ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s  %s  年龄 %d\n生育力 %.2f  障碍槽 %d\n父母编号 %llu / %llu",
                      c->name.c_str(),MKLabel(c->location_key).c_str(),c->details.age,g.fertility,g.slots,
                      static_cast<unsigned long long>(c->parents.ids[0]),static_cast<unsigned long long>(c->parents.ids[1]));
            }
            ImGui::TableNextColumn();ImGui::Text("%d",p.cover);
            ImGui::TableNextColumn();ImGui::Text("%d",p.fixed);
            ImGui::TableNextColumn();
            if(disorder)ImGui::Text("%.2f%%",p.draw*100);
            else if(focus.empty())ImGui::TextDisabled("—");
            else ImGui::Text("%d",p.carriers);
            ImGui::TableNextColumn();
            bool full=a->parents.ids[0]&&a->parents.ids[1]&&b->parents.ids[0]&&b->parents.ids[1];
            ImGui::TextUnformatted(p.kin?"近亲":full?"已查":"不全");
            if(ImGui::IsItemHovered())ImGui::SetTooltip("只核对已知亲子及共享父母，无法排除更远亲缘。");
            ImGui::TableNextColumn();
            if(MKButton(chosenA==p.a&&chosenB==p.b?"已选":"选择")){chosenA=p.a;chosenB=p.b;mk.message.clear();}
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::PopID();
    auto it=std::find_if(ranking.begin(),ranking.end(),[](auto& p){return p.a==chosenA&&p.b==chosenB;});
    if(it==ranking.end()){
        ImGui::TextWrapped("%s",ranking.empty()?"暂无符合条件的组合。检查目标、年龄、生育力和亲缘筛选。":"选择一对后，可只选中双亲或预览单独分房。");
    }else{
        if(MKButton("只选双亲")){mk.choose(s,it->a,true);mk.choose(s,it->b,true);mkPage=0;onlyHits=false;}
        ImGui::SameLine();ImGui::TextUnformatted("单独分房");
        for(auto& l:s.locations)if(mewkit::findRoom(s,l.key)){
            ImGui::SameLine();
            if(MKButton(MKLabel(l.key).c_str())){
                if(!mewkit::isolate(mk,s,*it,l.key))mk.message="名单变化，无法生成方案";
                else if(mk.plans.empty())mk.message="这两只已经单独同房";
                else {mkPage=0;mkReview=true;mk.message="已为双亲腾房，请核对其他猫的去向。";}
            }
        }
        ImGui::TextWrapped("%s",mk.message.empty()?"房内其余猫按数量分散至其他房间。确认前请检查舒适和禁繁。":mk.message.c_str());
    }
}
}
