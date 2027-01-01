#include "ledger.hpp"
#include "donation_disk.hpp"
namespace {
struct MKDelivery {
    mewkit::Receipt receipt;
    std::vector<mewkit::Receipt> completed;
    mewkit::OfferRules rules;
    MKId owner=0;
    std::string slot,note;
    bool armed=false,pending=false;
#ifdef MK_PLAYER
    bool interrupted=false;
#endif
    bool follow=false,stopAtReward=false;
    int grantedMask=0,grantedNpc=-1;
    bool grantedUnlocks=false,grantedGraduate=false,grantedBalance=false;
    int grantedRules=0;
    std::set<MKId> grantedLocks;
    mewkit::RoomUses grantedUses;
    std::set<std::string> grantedGoals;
    std::string grantedFocus,grantedMate,grantedAlternate;
    int policy()const{
        return rules.kittens|(rules.retired<<1)|(rules.veterans<<2)|(rules.adults<<3)|
               (rules.retiredSkills<<4)|(rules.eldersOnly<<5)|(follow<<6)|(stopAtReward<<7)|(rules.tightOnly<<8)|
               (rules.splitParts<<9)|(preferences.skillFallback<<10);
    }
    bool sameScope()const{
        return grantedUses==preferences.uses&&grantedMask==preferences.recipients&&grantedUnlocks==preferences.unlocksOnly&&chosen==grantedNpc&&
            grantedRules==policy()&&grantedFocus==preferences.focus&&grantedMate==preferences.mateSkill&&
            grantedAlternate==preferences.alternateActive&&
            grantedGraduate==preferences.fieldGraduate&&grantedBalance==preferences.balanceLines&&
            std::includes(preferences.locked.begin(),preferences.locked.end(),grantedLocks.begin(),grantedLocks.end())&&
            std::includes(watch.goals.begin(),watch.goals.end(),grantedGoals.begin(),grantedGoals.end());
    }
    int startDay=-1,seenDay=-1;
    unsigned generation=0;
    struct Witness {std::array<MKId,2> parents;MKId seed;};
    std::map<MKId,Witness> witnesses;
    static MKId identity(MKId id){
        auto it=profiles.find(id);
        if(it==profiles.end()||!it->second.complete||it->second.seed==UINT64_MAX)return 0;
        return it->second.seed;
    }
    bool recognizes(const roomcats::RoomSnapshot& s)const{
        std::set<MKId> same;
        for(auto& c:s.cats)if(witnesses.count(c.id)){
            auto& old=witnesses.at(c.id);
            if(!c.parents.valid||old.parents!=c.parents.ids||old.seed!=identity(c.id))return false;
            if(mewkit::home(c.location_key)&&!profiles.at(c.id).dead&&!same.insert(c.id).second)return false;
        }
        return same.size()>=(follow?4:1);
    }
    int chosen=3,last=-1;
    ULONGLONG deadline=0;
    bool awaitingDialogue()const{
        return pending&&receipt.offer.npc>=0&&receipt.offer.npc<6&&
               receipt.task.goal>0&&receipt.task.points==receipt.task.goal-1;
    }
    void authorize(const roomcats::RoomSnapshot& s){
        if(mkDate.paused()){stop("日期待复核，未授权投送");return;}
        armed=true;startDay=seenDay=s.game_day;
        completed.clear();grantedRules=policy();
        grantedLocks=preferences.locked;grantedGoals=watch.goals;grantedFocus=preferences.focus;
        grantedMate=preferences.mateSkill;grantedAlternate=preferences.alternateActive;
        grantedUses=preferences.uses;
        grantedGraduate=preferences.fieldGraduate;
        grantedBalance=preferences.balanceLines;
        grantedMask=preferences.recipients;grantedUnlocks=preferences.unlocksOnly;grantedNpc=chosen;
        generation=mewkit::clean::menuGeneration;
        witnesses.clear();
        for(auto& c:s.cats)if(mewkit::home(c.location_key)&&c.parents.valid&&
            c.parents.ids[0]&&c.parents.ids[1]&&identity(c.id)&&!profiles.at(c.id).dead)
            witnesses[c.id]={c.parents.ids,identity(c.id)};
        if(!recognizes(s)){stop("可核对身份的住户不足，未授权投送");return;}
        note=follow?"已允许本次连续三天，回主菜单停止":"已授权当前家园";
        Log("MK_GIVE grant "+slot+" day="+std::to_string(startDay)+" mask="+std::to_string(grantedMask)+
            " chosen="+std::to_string(grantedNpc)+" unlocks="+std::to_string(grantedUnlocks)+
            " follow="+std::to_string(follow)+" stop="+std::to_string(stopAtReward)+" rules="+std::to_string(grantedRules));
    }
    bool matches(const roomcats::RoomSnapshot& s,const std::string& name)const{
        if(!armed||pending||!follow||!sameScope()||slot.empty()||name!=slot||!s.cat_database||generation!=mewkit::clean::menuGeneration||
           !s.valid||!s.in_house||s.suspended||s.game_day<seenDay||s.game_day-seenDay>1||
           s.game_day<startDay||s.game_day-startDay>=3)return false;
        return recognizes(s);
    }
    void stop(std::string message){
#ifdef MK_PLAYER
        if(pending)interrupted=true;
#endif
        note=std::move(message);armed=false;pending=false;rules.retiredSkills=rules.splitParts=false;follow=false;
        Log("MK_GIVE "+slot+" "+note);
    }
    void waitFor(int day,const std::string& why){
        note=why;
        if(!follow||!rules.tightOnly)return;
        std::string line="缺位投送等待   "+why;
        if(waitDay==day&&waitReason==why)return;
        waitDay=day;waitReason=why;
        mkJournal.add(day,line);
        Log("MK_GIVE wait "+slot+" day="+std::to_string(day)+" "+why);
    }
    int waitDay=-1;
    std::string waitReason;
} delivery;
#ifdef MK_PANEL_TEST
std::filesystem::path mkTestLedger;
std::filesystem::path mkDonationSample;
#endif
mewkit::campaign::Proof mkDonationProof(const roomcats::RoomSnapshot& s,MKId candidate){
    using namespace mewkit::campaign;
    static const Reader reader;
    try{
#ifdef MK_PANEL_TEST
        // Synthetic campaigns have no corresponding native .sav file.
        if(mkDonationSample.empty())return Proof::Verified;
        auto file=mkDonationSample;
#else
        if(mewkit::lab::probe()||!s.valid||!s.in_house||s.suspended||delivery.slot!=slotName||
           delivery.owner!=profileDb||delivery.generation!=mewkit::clean::menuGeneration)return Proof::Campaign;
        auto director=mkDirector(s);
        std::string name;
        if(!director||!mkSaveName(director,name)||name!=delivery.slot.substr(0,15)+".sav")return Proof::Campaign;
        auto file=mkSavePath(director,name);
        if(file.empty())return Proof::Campaign;
#endif
        Seeds seeds{{candidate,MKDelivery::identity(candidate)}};
        for(auto& c:s.cats)if(mewkit::home(c.location_key)&&delivery.witnesses.count(c.id)&&
                                profiles.count(c.id)&&!profiles.at(c.id).dead)
            seeds[c.id]=delivery.witnesses.at(c.id).seed;
        auto result=confirm(reader,file,delivery.slot,s.game_day,candidate,seeds);
#ifndef MK_PANEL_TEST
        std::string again;
        if(director!=mkDirector(s)||delivery.generation!=mewkit::clean::menuGeneration||
           !mkSaveName(director,again)||again!=name||
           mkSavePath(director,name)!=file)return Proof::Campaign;
#endif
        return result;
    }catch(...){return Proof::Unavailable;}
}
std::filesystem::path mkLedgerDir(){
#ifdef MK_PANEL_TEST
    return mkTestLedger;
#else
    return MKSettings().parent_path();
#endif
}
bool mkReceiptFile(const mewkit::Receipt& r,bool finish){
#ifdef MK_PANEL_TEST
    if(mkTestLedger.empty())return true;
#endif
    auto dir=mkLedgerDir();
    return !dir.empty()&&mewkit::ledger::write(dir,r,finish);
}
struct MKRemains {
    MKId owner=0,id=0,seed=0;
    int day=-1,npc=-1;
    std::string slot;
    ULONGLONG deadline=0;
    bool done=false,failed=false;
    void receive(const roomcats::CatActionResult& r){
        if(!id||!r.completed)return;
        done=true;failed=!r.success||r.cat!=id;
    }
} mkRemains;
#ifdef MK_PLAYER
bool mkInspectResult(const roomcats::CatActionResult& r);
#endif
void mkReceive(const roomcats::CatActionResult& r){
#ifdef MK_PLAYER
    if(mkInspectResult(r))return;
#endif
    if(mkRemains.id){mkRemains.receive(r);return;}
    if(!delivery.pending||!r.completed)return;
    if(!r.success||r.cat!=delivery.receipt.offer.cat){delivery.stop("投送未确认，不重试。"+r.message);return;}
    delivery.receipt.sent=true;
    // The native completion can be delayed by a player-paced reward dialogue.
    // Start the read-back window only when the engine confirms the action.
    delivery.deadline=GetTickCount64()+(delivery.awaitingDialogue()?600000:45000);
}
std::string mkDialogueNotice(){
    using mewkit::overnight::Block;
    auto& trial=mewkit::overnight::run;
    if(trial.fast()){
        switch(trial.block.load()){
        case Block::Choice:return "快速过夜 · 可能有选项，请手动处理。Esc 停止托管";
        case Block::Script:return "快速过夜 · 等待特殊脚本，请检查当前对话。Esc 停止托管";
        case Block::Scan:return "快速过夜 · 无法核对结算按钮，请手动确认。Esc 停止托管";
        default:break;
        }
    }
    if(!delivery.awaitingDialogue()||(!slotName.empty()&&delivery.slot!=slotName)||delivery.generation!=mewkit::clean::menuGeneration)return {};
    auto& rec=delivery.receipt;
    auto name=std::string(mewkit::npcName(rec.offer.npc));
    if(rec.offer.npc==3&&rec.task.key.rfind("house_upgrade_",0)==0)
        return name+" · 请完成扩房对话并返回家园，开放新房后重新分房";
    return name+" · 请完成领奖对话并返回家园，助手将核对任务和剩余住户";
}
void mkDeliveryCheck(){
    auto& d=delivery;
    if(!d.pending)return;
    auto& s=g_snapshot;
    if(!s.valid||!s.in_house||s.suspended)return;
    if(d.generation!=mewkit::clean::menuGeneration||s.game_day!=d.receipt.day||s.cat_database!=d.receipt.owner){
        d.stop("投送期间场景变化，停止且不重试");return;
    }
    if(!d.receipt.sent){
        auto& trial=mewkit::overnight::run;
        if(!d.armed&&d.awaitingDialogue()&&trial.step==mewkit::overnight::Step::House&&
           trial.day==d.receipt.day&&trial.rewardNpc==d.receipt.offer.npc){
            auto until=trial.since.load()+trial.receiptWait;
            if(until>d.deadline)d.deadline=until;
        }
        if(GetTickCount64()>d.deadline)d.stop("等待原生反馈超时，停止且不重试");
        return;
    }
    auto w=mkWorld(s,false);
    if(d.receipt.verified(s,w)){
        if(!mkReceiptFile(d.receipt,true)){d.stop("已核对但未能写回日志，已停用");return;}
        d.pending=false;
        d.note=std::string(mewkit::npcName(d.receipt.offer.npc))+" 已接收 #"+std::to_string(d.receipt.offer.cat)+"，重新评估剩余住户";
        auto& next=d.receipt.offer.npc==8?d.receipt.task:w.tasks.at(d.receipt.offer.npc);
        if(d.receipt.offer.npc==8)d.note="已遗弃 #"+std::to_string(d.receipt.offer.cat)+"，重新评估剩余住户";
        else if(next.points==0){
            d.note+="，已领奖，下一阶段 0 / "+std::to_string(next.goal);
            Log("MK_REWARD "+d.slot+" "+d.receipt.task.key+" -> "+next.key);
        }
        if(d.armed)d.completed.push_back(d.receipt);
        else {
            auto& trial=mewkit::overnight::run;
            if(trial.step==mewkit::overnight::Step::House&&trial.day==d.receipt.day){
                trial.rewardNpc=-1;trial.quickReward=0;
                trial.since=GetTickCount64();
            }
            Log("MK_CULL result day="+std::to_string(d.receipt.day)+" id="+
                std::to_string(d.receipt.offer.cat)+" npc="+std::to_string(d.receipt.offer.npc)+" verified=1");
        }
        const bool reached=d.armed&&d.stopAtReward&&d.receipt.task.points==d.receipt.task.goal-1;
        if(reached)d.note+="，本段达标，已停止后续投送";
        mkJournal.add(s.game_day,d.note);
        Log("MK_GIVE ok "+d.slot+" "+d.note);
        if(reached)d.stop(d.note);
    }else if(GetTickCount64()>d.deadline)d.stop("投送未核对，检查进度后再操作");
}
void mkGive(const mewkit::Today& plan,const mewkit::World&w){
    if(mkDate.paused())return;
    using namespace mewkit;
    auto& d=delivery;auto& s=g_snapshot;
    if(!d.armed||d.pending||d.last>s.game_day||d.owner!=s.cat_database||w.slot!=d.slot||
       w.slot.empty()||!plan.complete||!mk.same(s)||mk.running||!mk.plans.empty()||!mk.selected.empty())return;
    if(d.startDay<0||!d.sameScope()||mkOriginCard.preparing||!watchError.empty()||mkJournal.failed||mkReturns.failed||d.generation!=clean::menuGeneration||
       (d.follow&&!d.matches(s,w.slot))||(!d.follow&&(s.game_day!=d.startDay||!d.recognizes(s)))){
        d.stop("授权条件变化，已停用投送");return;
    }
    if(!d.completed.empty()){
        auto issue=ledger::continuity(mkLedgerDir(),s,w,d.completed);
        if(!issue.empty()){
            d.stop(issue+"，已停止连续投送");mkJournal.add(s.game_day,d.note);return;
        }
    }
    if(d.chosen!=autoNpc&&(d.chosen<0||d.chosen>=6||!w.tasks[d.chosen].ready())){d.waitFor(s.game_day,"本段未开放或待领奖");return;}
    OfferAudit audit;
    auto list=offers(s,profiles,w,plan,preferences,watch.goals,d.rules,&audit);
    if(d.rules.tightOnly&&!audit.pause.empty()){d.waitFor(s.game_day,audit.pause);return;}
    for(auto& o:list)if(o.npc==d.chosen||d.chosen==autoNpc){
        if(d.last==s.game_day&&d.receipt.slot==w.slot&&d.receipt.offer.cat==o.cat){
            d.stop("前一次投送的猫仍在名单中，请核对");return;
        }
        if(!findCat(s,o.cat)||!d.identity(o.cat)){d.stop("候选身份未核对，已停用投送");return;}
        auto proof=mkDonationProof(s,o.cat);
        if(proof!=campaign::Proof::Verified){
            d.stop(std::string(campaign::explain(proof))+"，已停用投送。核对存档后可重新授权。");
            mkJournal.add(s.game_day,d.note);return;
        }
        d.receipt.capture(s,w,o,d.identity(o.cat));
        if(!mkReceiptFile(d.receipt,false)){d.stop("回执待查、身份重复或写入失败，已停用");return;}
#ifndef MK_PANEL_TEST
        if(!roomcats::QueueCatAction(s,o.cat,roomcats::CatActionKind::Donate,o.npc)){
            d.stop(ledger::withdrawRejected(mkLedgerDir(),d.receipt)?
                "本次投送未提交，猫仍在家。请稍后重试。":"投送未提交，记录未能撤回。请核对今日投送记录。");
            return;
        }
#endif
        d.last=s.game_day;
        d.pending=true;d.deadline=GetTickCount64()+45000;
        if(d.awaitingDialogue())d.deadline=GetTickCount64()+600000;
        d.note="正在投送 #"+std::to_string(o.cat)+" 给 "+npcName(o.npc);
        if(audit.split.count(o.cat))for(auto& [key,p]:audit.split.at(o.cat))
            Log("MK_GIVE backup "+std::to_string(o.cat)+" "+key+" "+std::to_string(p[0])+","+
                std::to_string(p[1])+" "+std::to_string(p[2])+","+std::to_string(p[3]));
        Log("MK_GIVE start "+d.slot+" "+d.note);return;
    }
    d.waitFor(s.game_day,"暂无符合全部保护条件的富余猫");
}
}
