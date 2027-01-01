#include "roster.hpp"
namespace {
mewkit::Roster mk;
std::string mkFilter;
char mkQuery[96]{};
bool mkReview=false;
bool mkStop=false;
ULONGLONG mkDeadline=0;
}
#include "targets.inl"
#ifdef MK_PX_PREVIEW
#include "player_px_state.hpp"
#ifdef MK_PX_LIVE
#include "player_px_live.hpp"
#endif
namespace { mewkit::px::PlayerStudy mkStudy; }
#endif
#include "delivery.inl"
#include "decor.hpp"
#ifdef MK_PLAYER
#include "player_furniture.hpp"
#ifdef MK_PF_LIVE
#include "player_pf.hpp"
#include "player_status.hpp"
#endif
#endif
#include "today.inl"
#include "today_ui.inl"
#include "inbox.inl"
#include "graduation.inl"
namespace {

#ifdef MK_PLAYER
void resetPlayerPanel();
#endif
void MKReset(){
#ifdef MK_PLAYER
#ifdef MK_PX_LIVE
    // The native reward office hides the house but keeps its last snapshot.
    // Hold this receipt only. mkDeliveryCheck verifies it on return.
    if(clickRun.mode==PlayerClick::Arrange&&delivery.awaitingDialogue()&&
       clickRun.current(g_snapshot)&&delivery.receipt.owner==clickRun.db&&
       delivery.receipt.day==clickRun.day&&delivery.generation==clickRun.menu&&
       GetTickCount64()<delivery.deadline)return;
#endif
    resetPlayerPanel();
    if(clickRun.mode){clickRun.end("场景变化，已停止");controller.rooms=controller.admit=controller.team=false;}
#ifdef MK_PX_LIVE
    mkRecent={};mkLastRooms={};mkAvailability={};
#endif
#endif
    mkNights.resetCandidate();
    if(mk.running)roomcats::CancelCatMove();
    if(executing!=MKBatch::None)controller.pause("场景已切换，已暂停托管");
    proposal=executing=MKBatch::None;expected.clear();predicted.clear();
    mkPage=mkSection=0;chosenA=chosenB=pinned=0;onlyHits=mkOnlyReserved=false;mkRosterQuery[0]=mkDiaryQuery[0]=0;rerank=true;
    mk={};mkReview=false;mkStop=false;mkFilter.clear();mkQuery[0]=0;
}
void mkStopForDate(){
    mewkit::clean::state.automatic=false;mewkit::clean::state.once=false;
#ifndef MK_PANEL_TEST
    if(delivery.pending)roomcats::CancelCatAction();
#endif
    // Clearing execution first avoids recording a normal pause in the newer profile.
    executing=MKBatch::None;controller={};delivery={};mkResume=false;
    MKReset();mkReturns={};mkJournal={};mkNights={};mkAlerts={};
}
bool mkAdoptDate(const roomcats::RoomSnapshot& s){
    if(!mkDate.paused()||!mkPrefsValid||!mkPersistent()||!s.in_house||!s.valid||s.suspended||
       s.game_day<0||s.game_day>100000000||mkDate.observed!=s.game_day||mk.running||!mk.same(s)||
       !mk.selected.empty()||!mk.plans.empty()||profileMenu!=mewkit::clean::menuGeneration||
       profileDb!=s.cat_database||slotName.empty()||slotName!=mkDate.slot||mkSlot(s)!=slotName)return false;
    // Commit the disabled configuration BEFORE lowering the checkpoint. A
    // failed second write can never restore the old automatic switches.
    mkDisableActions();
    if(!mkWritePrefs()||!mkDate.record(s.game_day)){
        watchError="保存日期或设置失败，仍暂停托管。请检查插件目录写入权限。";
        return false;
    }
    watchError.clear();watch.known.clear();watch.unread.clear();
    MKRefresh(s);mkCycle(true);
    mkJournal.add(s.game_day,"已采用当前日期，自动操作全部关闭");
    return true;
}
void MKObserve(){
    if(!mk.same(g_snapshot)){MKReset();mk.observe(g_snapshot);}
    if(!mk.running){mkFinish();return;}
    if(mk.waiting&&!mk.ack&&GetTickCount64()>mkDeadline){
        roomcats::CancelCatMove();mk.stop("等待超时，已停止。请检查房间");mkFinish();return;
    }
    if(mkStop&&!mk.waiting){mk.stop("已停止剩余移动");mkFinish();return;}
    const auto before=mk.history.size();
    const auto previous=mk.waiting;
    if((!mk.waiting||mk.ack)&&!mkChecked(g_snapshot)){
        mk.stop("名单或住户变化");mkFinish();return;
    }
    mk.tick(g_snapshot,mkStop);
    if(mk.history.size()>before) {
#ifdef MK_PX_LIVE
        if(clickRun.mode&&executing!=MKBatch::None){
            clickRun.flow.moved(mk.history.size(),GetTickCount64());
            if(executing==MKBatch::Admit&&clickRun.unplaced)--clickRun.unplaced;
        }
#endif
        const auto& t=mk.history.back();
#ifdef MK_PLAYER
        // The native move succeeded even if the next cat or the final room audit fails.
        // Manual moves use None. An empty source identifies an arrival in both paths.
        if((executing==MKBatch::Admit||executing==MKBatch::None)&&t.source.empty()&&mk.same(g_snapshot)&&
           profileDb==mk.database&&profileMenu==mewkit::clean::menuGeneration&&
           controller.slot==slotName&&controller.owner==profileDb&&mkPrefsValid&&!mkDate.paused()){
            preferences.rememberArrival(mk.day,t.id);
            controller.admitDay=mk.day;
            MKSave();
        }
#endif
        mkJournal.add(mk.day,"移动 #"+std::to_string(t.id)+"   "+mkDest(t.source)+" → "+mkDest(t.target));
        Log("MK_MOVE "+std::to_string(mk.day)+" "+std::to_string(t.id)+" "+t.source+" "+t.target);
    }
    if(mk.waiting&&mk.waiting!=previous)mkDeadline=GetTickCount64()+5000;
    if(!mk.running){mkFinish();mkReview=false;mkStop=false;}
}
std::string MKLabel(const std::string& key){
    if(key.rfind("box:",0)==0)return "出征箱";
    for(const auto& l:g_snapshot.locations)if(l.key==key)return roomcats::RoomLabel(key.substr(5));
    return "未知";
}
std::string MKLower(std::string x){
    for(char& c:x)if(c>='A'&&c<='Z')c+='a'-'A';
    return x;
}
#ifdef MK_PLAYER
#include "player_panel.inl"
#else
void DrawMK(){
    using namespace roomcats;
    if(mewkit::lab::probe()||(mewkit::lab::staged&&!mewkit::lab::matched)){
        ImGui::TextWrapped("测试路径诊断中，助手已暂停。请返回主菜单退出，核对测试目录和云同步范围。");
        return;
    }
    mkModalOrigin=ImGui::GetWindowPos();
    mkModalSize=ImGui::GetWindowSize();
    auto& s=g_snapshot;
    const float em=ImGui::GetFontSize();
    if(!s.valid||!mk.same(s)){ImGui::TextUnformatted("正在等待家园，请稍后重试");return;}
    bool busy=mk.running;
    if(mkDate.paused()&&!busy&&!mkReview){
        ImGui::TextWrapped("%s。当前第 %d 天。仅可手动分房，不会覆盖原进度的助手记录。",watchError.c_str(),s.game_day);
        if(mkDate.latest>=0)ImGui::TextWrapped("原记录到第 %d 天。若只想查看，直接返回原进度即可。",mkDate.latest);
        ImGui::TextWrapped("锁定 %zu 只   关注 %zu 项。采用当前日期会保留这两项，关闭自动操作，已有投送凭据保留。",preferences.locked.size(),watch.goals.size());
        if(!mkPrefsValid)ImGui::TextWrapped("当前配置也无法完整读取，请检查设置文件再重读。");
        ImGui::BeginDisabled(!mkPrefsValid||s.game_day<0||s.game_day>100000000||!mk.selected.empty()||!mk.plans.empty());
        ImGui::PushID(slotName.c_str());ImGui::PushID(s.game_day);
        if(MKButton("采用当前日期"))ImGui::OpenPopup("确认回档");
        if(mkConfirmModal("确认回档")){
            ImGui::Text("以第 %d 天继续，关闭自动操作。请复核锁定和关注项后再手动启用。",s.game_day);
            if(MKButton("取消"))ImGui::CloseCurrentPopup();
            ImGui::SameLine();
            if(MKButton("确认采用并关闭托管")){
                mkAdoptDate(s);ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
        ImGui::PopID();ImGui::PopID();
        ImGui::EndDisabled();ImGui::Separator();
    }
    if(delivery.pending){
        ImGui::TextWrapped("等待原生投送和进度核对，期间暂停其他操作。%s",delivery.note.c_str());return;
    }
    if(auto warning=mkPipeWarning(s);!warning.empty())ImGui::TextWrapped("%s",warning.c_str());
    if(!busy&&!mkReview&&mkPage==5){MKInbox();return;}
    if(!busy&&!mkReview&&mkPage==6){MKGraduation();return;}
    if(!busy&&!mkReview&&mkPage==4){MKNpcs();return;}
    if(!busy&&!mkReview&&mkPage==3){MKToday();return;}
    if(!busy&&!mkReview&&mkPage==1){MKTargets();return;}
    if(!busy&&!mkReview&&mkPage==2){MKPairs();return;}
    std::map<std::string,int> original,after;
    size_t housed=0;
    for(const auto& c:s.cats){
        ++original[c.location_key];++after[mk.projected(c)];
        if(mewkit::findRoom(s,c.location_key))++housed;
    }
    auto btn=[](const char* text){return roomcats::ui::Button(text);};
    ImGui::Text("第 %d 天  /  名单 %zu 只  /  房间内 %zu 只  /  其他位置 %zu 只  /  已选 %zu 只  /  待移动 %zu 只",
        s.game_day,s.cats.size(),housed,s.cats.size()-housed,mk.selected.size(),mk.plans.size());
    auto chips=[&](bool dest){
        if(!dest){
            if(btn("全部##mkAll"))mkFilter.clear();
        }else ImGui::TextUnformatted("分配到");
        for(auto& loc:s.locations){
            if(!mewkit::findRoom(s,loc.key)&&(dest||loc.kind!=LocationKind::Box||
               !mewkit::findPlace(s,loc.key)||(!original[loc.key]&&mkFilter!=loc.key)))continue;
            auto name=MKLabel(loc.key);
            auto suffix=std::to_string(original[loc.key]);
            if(original[loc.key]!=after[loc.key])suffix+="→"+std::to_string(after[loc.key]);
            if(!dest&&mkFilter==loc.key)name="["+name+"]";
            name+=" "+suffix+(dest?"##to":"##from")+loc.key;
            if(ImGui::GetItemRectMax().x+ImGui::CalcTextSize(name.c_str()).x+2.2f*em <
                ImGui::GetWindowPos().x+ImGui::GetWindowContentRegionMax().x)ImGui::SameLine();
            if(btn(name.c_str())){
                if(dest){
                    if(!mk.stage(s,loc.key))mk.message="名单有变化，请重新选择";
                }else mkFilter=loc.key;
            }
        }
    };
    if(!mkReview){
        ImGui::BeginDisabled(mkDate.paused());
        if(btn(controller.enabled()?"今日托管 · 开":"今日托管")){mkPage=3;mkUpdate(true);}
        ImGui::SameLine();
        if(btn("繁育目标")){mkPage=1;category=watch.goals.empty()?4:5;traitQuery[0]=0;}
        ImGui::SameLine();
        if(btn("配对建议")){
            focus.clear();rerank=true;mkPage=2;chosenA=chosenB=pinned=0;
            if(mk.selected.size()==1){
                pinned=*mk.selected.begin();mk.selected.clear();mkFilter.clear();mkQuery[0]=0;
            }
            mk.message.clear();
        }
        if(ImGui::IsItemHovered())ImGui::SetTooltip("可先勾选一只猫，固定它作为亲本。");
        if(!watch.goals.empty()){
            ImGui::SameLine();ImGui::Checkbox("只看携带者",&onlyHits);
            ImGui::SameLine();if(btn(("目标提醒 "+std::to_string(watch.unread.size())+"###openInbox").c_str()))mkPage=5;
            if(ImGui::IsItemHovered())ImGui::SetTooltip("关注 %zu 项。查看未读提醒、携带猫、亲子同项和配对。",watch.goals.size());
        }
        auto& cleaner=mewkit::clean::state;
        if(ImGui::GetItemRectMax().x+22*em<ImGui::GetWindowPos().x+ImGui::GetWindowContentRegionMax().x)ImGui::SameLine();
        const bool unavailable=cleaner.failed||!cleaner.owner||cleaner.owner!=s.cat_database;
        ImGui::BeginDisabled(busy||unavailable||cleaner.once);
        if(btn(cleaner.once?"清理中":"清理便便")) cleaner.request(false,true,s.cat_database);
        ImGui::EndDisabled();
        if(ImGui::IsItemHovered())ImGui::SetTooltip("清除所有房间的便便，恢复每件扣除的舒适和卫生。");
        ImGui::SameLine();
        ImGui::BeginDisabled(unavailable||slotName.empty()||profileDb!=s.cat_database);
#ifndef MK_PLAYER
        bool autoClean=cleaner.automatic;
        if(ImGui::Checkbox("自动清理",&autoClean)){
            preferences.autoClean=autoClean;MKSave();mkSyncClean(s);
        }
#else
        ImGui::TextDisabled("手动布置");
#endif
        ImGui::EndDisabled();
        if(ImGui::IsItemHovered())ImGui::SetTooltip("按档保存，关面板仍然生效。会减少可被吃掉的便便。");
        ImGui::SameLine();
        if(cleaner.failed)ImGui::TextDisabled("清理已停用");
        else ImGui::TextDisabled("已清 %d",int(cleaner.total));
        ImGui::EndDisabled();
        chips(false);
        ImGui::SetNextItemWidth(11*em);
        ImGui::InputTextWithHint("##mkQuery","名字或编号",mkQuery,sizeof(mkQuery));
    }else {
        ImGui::TextUnformatted(proposal==MKBatch::Admit?"将接纳为住户并消耗食物。无法用移回上一批恢复室外状态。":"将按顺序逐只移动。当日直接退出可能丢失调房结果，过夜会推进游戏。");
    }
    std::vector<const Cat*> rows;
    const auto query=MKLower(mkQuery);
    for(const auto& c:s.cats){
        if(mkReview){if(!mk.plans.count(c.id))continue;}
        else if((onlyHits&&!watch.hit(c.id))||(!mkFilter.empty()&&c.location_key!=mkFilter)||
            (MKLower(c.name).find(query)==std::string::npos&&std::to_string(c.id).find(query)==std::string::npos))continue;
        rows.push_back(&c);
    }
    std::sort(rows.begin(),rows.end(),[](auto a,auto b){
        if(watch.hit(a->id)!=watch.hit(b->id))return watch.hit(a->id);
        return a->id<b->id;
    });
    if(!mkReview){
        ImGui::SameLine();if(btn("全选当前"))for(auto c:rows)mk.choose(s,c->id,true,mkFilter.rfind("box:",0)==0);
        ImGui::SameLine();if(btn("清除选择"))mk.selected.clear();
        ImGui::SameLine();ImGui::Text("显示 %zu",rows.size());
#ifndef MK_PANEL_TEST
        if(auto plugin=GetModuleHandleW(L"MewKitPantry.dll")){
            using Control=int (__cdecl*)(int);
            if(auto control=reinterpret_cast<Control>(GetProcAddress(plugin,"MKPantryControl"))){
                int state=control(-1);
                if(ImGui::GetContentRegionAvail().x>12*em) ImGui::SameLine();
                if(state<0) ImGui::TextDisabled("补粮不可用");
                else {
                    bool active=state==1;
                    if(ImGui::Checkbox("自动补粮 (F8)",&active))control(active?1:0);
                    if(ImGui::IsItemHovered())ImGui::SetTooltip("持续补满家园食物。离开家园后请检查开关。关闭不会扣回已补的食物。");
                }
            }
        }
#endif
        if(mkFilter.rfind("box:",0)==0)ImGui::TextWrapped("勾选队员后指定回家房间。移出后，今天不再自动补队。");
        ImGui::BeginDisabled(mk.selected.empty());chips(true);ImGui::EndDisabled();
    }
    ImGui::Separator();
    float h=std::max(3*em,ImGui::GetContentRegionAvail().y-4.9f*em);
    const int flags=ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_ScrollY|
        ImGuiTableFlags_ScrollX|ImGuiTableFlags_Resizable|ImGuiTableFlags_SizingFixedFit;
    if(ImGui::BeginTable("MK_House_1",14,flags,{0,h})){
        ImGui::TableSetupScrollFreeze(2,1);
        const char* headers[]={"选择","猫咪","当前房间","目标房间","编号","年龄","性别","力","敏","体","智","速","魅","运"};
        const float widths[]={3,10,5.5,5.5,4,3,3,2,2,2,2,2,2,2};
        for(int i=0;i<14;++i)ImGui::TableSetupColumn(headers[i],ImGuiTableColumnFlags_WidthFixed,em*widths[i]);
        ImGui::TableHeadersRow();
        for(const auto* c:rows){
            const auto id=c->id;
            auto str=std::to_string(id);
            ImGui::PushID(str.c_str());
            ImGui::TableNextRow();ImGui::TableSetColumnIndex(0);
            auto plan=mk.plans.find(id);
            bool boxRow=mkFilter.rfind("box:",0)==0||mk.selected.count(id);
            auto* movable=boxRow?mewkit::actor(s,id):mewkit::findCat(s,id);
            if(mkReview){
                if(!busy&&btn("撤销")){mk.plans.erase(id);mk.message="已手动调整，请核对房间与双亲是否独处。";}
                if(busy)ImGui::TextUnformatted("…");
            }else if(movable){
                bool checked=mk.selected.count(id)!=0;
                if(ImGui::Checkbox("##check",&checked))mk.choose(s,id,checked,boxRow);
            }else ImGui::TextDisabled("锁定");
            ImGui::TableNextColumn();
            if(watch.hit(id))ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg,IM_COL32(241,168,42,135));
            ImGui::TextUnformatted(c->name.c_str());
            if(ImGui::IsItemHovered()){
                ImGui::BeginTooltip();
                ImGui::Text("%s  #%s",c->name.c_str(),str.c_str());
                ImGui::Text("父母编号 %llu / %llu",static_cast<unsigned long long>(c->parents.ids[0]),static_cast<unsigned long long>(c->parents.ids[1]));
                if(!profiles.count(id))ImGui::TextDisabled("未读取");
                else for(auto& key:profiles.at(id).keys){
                    bool same=false;
                    for(auto parent:c->parents.ids)if(profiles.count(parent)&&profiles.at(parent).has(key))same=true;
                    ImGui::Text("%s%s%s%s",watch.goals.count(key)?"* ":"",MKTitle(key).c_str(),
                        watch.unread.count({id,key})?"  新发现":"",same?"  亲本也有":"");
                }
                ImGui::EndTooltip();
            }
            ImGui::TableNextColumn();ImGui::TextUnformatted(movable?MKLabel(c->location_key).c_str():c->location_label.c_str());
            ImGui::TableNextColumn();
            plan=mk.plans.find(id);
            if(plan!=mk.plans.end()){
                ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg,IM_COL32(65,165,115,85));
                ImGui::TextUnformatted(MKLabel(plan->second.target).c_str());
            }else ImGui::TextDisabled("—");
            ImGui::TableNextColumn();ImGui::TextUnformatted(str.c_str());
            ImGui::TableNextColumn();if(c->details.valid)ImGui::Text("%d",c->details.age);
            ImGui::TableNextColumn();ImGui::TextUnformatted(c->details.sex==0?"公":c->details.sex==1?"母":c->details.sex==2?"无":"—");
            for(auto stat:c->details.genetic){ImGui::TableNextColumn();if(c->details.valid)ImGui::Text("%d",stat);}
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    if(busy){
        ImGui::Text("已核对 %zu / %zu",mk.history.size(),mk.total);ImGui::SameLine();
        if(btn("停止剩余"))mkStop=true;
    }else if(mkReview){
        if(btn("返回编辑")||mk.plans.empty())mkReview=false;
        ImGui::SameLine();
        if(btn("确认移动")){
            mkBegin();
        }
    }else{
        ImGui::BeginDisabled(mk.plans.empty());
        if(btn("复查分配"))mkReview=true;
        ImGui::SameLine();if(btn("清空方案")){mk.plans.clear();mk.autoSources.clear();mk.message="已清空方案";}
        ImGui::EndDisabled();ImGui::SameLine();
        ImGui::BeginDisabled(!mk.plans.empty()||mk.history.empty()||mk.history.front().source.empty());
        if(btn("移回上一批")){
            if(mk.reverse(s))mkReview=true;else mk.message="归属已变化，不能移回";
        }
        ImGui::EndDisabled();
    }
    ImGui::TextUnformatted(mk.message.empty()?"勾选猫咪，再点击目标房间。七项显示遗传值。":mk.message.c_str());
}
#endif
}
