#include "player_version.hpp"
// Only the visible list owns a selection. A destination click starts a live
// transfer immediately. Never pass an unsubmitted list to the night planner.
void playerPanelArrange(bool initialize=false);
struct PlayerPanel {
    bool settings=false,manual=false,setup=false;
#ifdef MK_PX_LIVE
    mewkit::px2::Goals goals;
    bool explore=true;
    std::string draftSlot;
    int draftDay=-1;
    unsigned draftMenu=0;
#endif
    std::set<MKId> picks;
    std::string notice,destination;
    char query[80]{};
    void leave(){
        picks.clear();query[0]=0;settings=setup=false;notice.clear();
#ifdef MK_PX_LIVE
        draftSlot.clear();goals.clear();
#endif
    }
} playerPanel;
void resetPlayerPanel(){playerPanel={};}

#ifdef MK_PANEL_TEST
std::map<std::string,ImVec2> playerHits;
void playerHit(const std::string& key){
    if(ImGui::IsItemVisible())playerHits[key]=ImGui::GetItemRectMin();
}
#else
void playerHit(const std::string&){}
#endif

bool playerDead(MKId id){
    auto i=profiles.find(id);
    return i!=profiles.end()&&i->second.dead;
}
const roomcats::Cat* playerMovable(MKId id){
    if(playerDead(id))return nullptr;
    if(auto c=mewkit::actor(g_snapshot,id))return c;
    return mewkit::visitor(g_snapshot,id);
}
void playerMove(const roomcats::CatLocation& dst){
    auto& p=playerPanel;
    auto& s=g_snapshot;
    if(mk.running||clickRun.mode||p.picks.empty()||!mk.same(s))return;
    auto reject=[&](std::string text){p.notice=std::move(text);};
    auto batch=mk;
    batch.plans.clear();batch.selected.clear();batch.autoSources.clear();
    for(auto id:p.picks){
        auto c=playerMovable(id);
        if(!c)return reject("名单已变化，请重新选猫");
        if(c->location_key==dst.key)continue;
        if(c->location_key.empty()&&dst.kind==roomcats::LocationKind::Box)return reject("新猫需要先入住一个房间");
        bool ok=false;
        for(auto& x:roomcats::CatMoveChoices(s,id))if(x.destination.key==dst.key){
            if(!x.enabled)return reject(c->name+"  "+(x.reason.empty()?"现在无法移到这里":x.reason));
            ok=true;
        }
        if(!ok)return reject("这间房目前无法入住");
        batch.plans[id]={id,c->location_key,dst.key,c->generation,dst.generation};
    }
    if(batch.plans.empty())return reject("选中的猫已经在这里了");
    if(dst.kind==roomcats::LocationKind::Box){
        size_t n=batch.plans.size();
        for(auto& c:s.cats)if(c.location_key==dst.key&&!c.record_only&&c.active)++n;
        if(n>4)return reject("出征箱最多放 4 只，请少选几只");
    }
    if(!batch.start(s))return reject("游戏还在处理上次移动，请稍等");
    mk=std::move(batch);mkStop=mkReview=false;
    proposal=executing=MKBatch::None;
    p.manual=true;p.destination=MKLabel(dst.key);p.notice.clear();p.picks.clear();
    Log("MK_INPUT 手动移至"+p.destination+" 数量="+std::to_string(mk.total));
    g_last_poll=0;
}
void playerTransferDone(){
    auto& p=playerPanel;
    if(!p.manual||mk.running)return;
    p.manual=false;
    p.notice=mk.history.size()==mk.total?"已将 "+std::to_string(mk.total)+" 只猫移到"+p.destination:
        "已移动 "+std::to_string(mk.history.size())+" 只。"+mk.message;
    Log("MK_PLAYER manual "+p.notice);
    mk.plans.clear();mk.autoSources.clear();mkStop=false;
}
bool catButton(const char* label,float width,bool focus=false,float height=0){
    ImGui::PushStyleColor(ImGuiCol_Button,focus?ImVec4{.16f,.32f,.29f,1}:ImVec4{.91f,.87f,.78f,1});
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,focus?ImVec4{.21f,.41f,.36f,1}:ImVec4{1,.92f,.71f,1});
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,ImVec4{.59f,.43f,.22f,1});
    ImGui::PushStyleColor(ImGuiCol_Text,focus?ImVec4{1,.98f,.86f,1}:ImVec4{.17f,.12f,.09f,1});
    bool hit=ImGui::Button(label,{width,height});
    ImGui::PopStyleColor(4);return hit;
}
#ifdef MK_PX_PREVIEW
#include "player_px_settings.inl"
#endif
void playerSettings(float em){
    auto save=[](){MKSave();controller.updated=0;};
    auto count=[&](const char* label,int& value,int lo,int hi,const char* tip){
        ImGui::PushID(label);ImGui::AlignTextToFramePadding();ImGui::TextUnformatted(label);
        ImGui::SameLine(10*em);
        ImGui::BeginDisabled(value<=lo);
        if(catButton("-",2*em)){--value;save();}
        ImGui::EndDisabled();ImGui::SameLine();
        ImGui::AlignTextToFramePadding();ImGui::Text("%2d",value);
        ImGui::SameLine(15*em);ImGui::BeginDisabled(value>=hi);
        if(catButton("+",2*em)){++value;save();}
        playerHit(label);
        ImGui::EndDisabled();
        if(ImGui::GetContentRegionAvail().x>47*em)ImGui::SameLine(19*em);
        ImGui::TextWrapped("%s",tip);ImGui::PopID();
    };
    auto toggle=[&](const char* label,bool& v,const char* detail){
        if(ImGui::Checkbox(label,&v))save();
        playerHit(label);
        if(ImGui::GetContentRegionAvail().x>47*em)ImGui::SameLine(19*em);
        ImGui::TextWrapped("%s",detail);
    };
    ImGui::BeginChild(playerPanel.setup?"setup":"options",{0,0},ImGuiChildFlags_Borders);
#ifdef MK_PX_PREVIEW
#ifdef MK_PX_LIVE
    if(playerPanel.setup){
        ImGui::TextColored({.61f,.17f,.09f,1},"旧档初始化 · 安装前请先备份游戏存档");
        ImGui::TextWrapped("选择想保留的变异，每个部位可选一项，也可不选。想保留某只猫，请先到分房页锁定。");
        ImGui::TextWrapped("点右上角「下一步」查看收纳说明，确认前不会保存选择或移动家具。暂不支持指定技能遗传。");
    }
#endif
    mkPxSettings();
    if(playerPanel.setup){ImGui::EndChild();return;}
#endif
    ImGui::BeginDisabled(!mkPrefsValid||mkDate.paused()||mk.running);
    ImGui::TextColored({.16f,.32f,.29f,1},"留猫与出征");
    count("最低留猫",preferences.minRoster,0,64,"按入箱前数量判断。低于下限会先询问，0 表示关闭下限。");
    count("出征数量",preferences.pureParty,1,4,"只负责把猫放入出征箱，出发由你决定。");
    count("额外留猫",preferences.pureExtra,0,4,"在育种所需的猫之外，再保留几只候选猫。");
    toggle("归队猫自动上锁",preferences.autoLockRetired,"默认开启，保护已退休的猫。关闭不会解锁已锁的猫，手动解锁的选择会保留。");
    toggle("允许借用亲本",preferences.allowBorrow,"人手不够时可以选亲本出征，入箱前会询问。");
    ImGui::Spacing();ImGui::Separator();ImGui::Spacing();
    ImGui::TextColored({.16f,.32f,.29f,1},"一键布置");
    toggle("自动摆家具",preferences.furnish,"按房间用途摆放、移动或收起已有家具。");
    toggle("投送前逐只确认",preferences.confirmGive,preferences.confirmGive?
        "超过留猫下限才会投送。每只活猫都要你同意。":"直接投送，含新猫和特殊猫。丢弃活猫仍需确认。");
    if(preferences.confirmGive)ImGui::TextWrapped("送出后无法撤销。没有 NPC 接收时，丢弃活猫也要单独确认。");
    ImGui::EndDisabled();
    ImGui::Spacing();ImGui::TextWrapped("一键布置先清便、处理遗体，再接新猫、摆家具、处理富余猫，最后调房。遗体不逐只询问。");
    ImGui::TextWrapped("锁定只保护活猫，不投送、不丢弃、不自动出征。照常分房和繁育，可手动入箱。");
#ifndef MK_PANEL_TEST
    if(auto plugin=GetModuleHandleW(L"MewKitPantry.dll")){
        using Control=int (__cdecl*)(int);
        if(auto control=reinterpret_cast<Control>(GetProcAddress(plugin,"MKPantryControl"))){
            int state=control(-1);bool enabled=state==1;
            ImGui::Spacing();ImGui::Separator();ImGui::Spacing();
            if(state<0)ImGui::TextWrapped("自动补粮暂不可用，请检查插件是否与游戏版本匹配。");
            else{
                if(ImGui::Checkbox("自动补粮 (F8)",&enabled))control(enabled?1:0);
                ImGui::TextWrapped("在家园补到当前口粮上限。仅本次游戏生效，重启后默认关闭。");
            }
        }
    }
#endif
    ImGui::EndChild();
}
void playerRooms(float em,bool busy){
    using namespace roomcats;
    auto& s=g_snapshot;auto& p=playerPanel;
    for(auto it=p.picks.begin();it!=p.picks.end();)
        if(!playerMovable(*it))it=p.picks.erase(it);else ++it;
    const float width=ImGui::GetContentRegionAvail().x;
    const float side=std::clamp(width*.265f,10.5f*em,14*em);
    const float list=width-side-ImGui::GetStyle().ItemSpacing.x;
    std::map<std::string,std::vector<const Cat*>> groups;
    std::vector<std::string> order;
    for(auto& l:s.locations)if(mewkit::findPlace(s,l.key))order.push_back(l.key);
    for(auto& c:s.cats)if(c.active&&!c.record_only){
        auto key=mewkit::findPlace(s,c.location_key)?c.location_key:std::string();
        groups[key].push_back(&c);
    }
    if(groups.count(""))order.insert(order.begin(),"");
    ImGui::BeginChild("cats",{list,0},ImGuiChildFlags_Borders);
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##search","搜索猫名或编号",p.query,sizeof p.query);
    const auto find=MKLower(p.query);
    const bool stats=ImGui::GetContentRegionAvail().x>27*em;
    const float rowHeight=ImGui::GetFrameHeight()+.12f*em;
    size_t shown=0;
    ImGui::BeginChild("rows",{0,0});
    for(auto& key:order){
        bool first=true;
        for(auto* cat:groups[key]){
            const auto& c=*cat;const auto id=c.id;
            auto number=std::to_string(id);
            if(!find.empty()&&MKLower(c.name).find(find)==std::string::npos&&number.find(find)==std::string::npos&&!p.picks.count(id))continue;
            auto name=c.name.empty()?"#"+number:c.name;
            float avail=ImGui::GetContentRegionAvail().x;
            float lockWidth=4.2f*em;
            float w=avail-lockWidth-ImGui::GetStyle().ItemSpacing.x;
            if(first){
                first=false;
                ImGui::Spacing();
                auto label=key.empty()?"屋外":MKLabel(key);
                ImGui::TextColored({.16f,.32f,.29f,1},"%s   %zu 只",label.c_str(),groups[key].size());
                if(stats){
                    const char* labels[]={"力","敏","体","智","速","魅","运"};
                    auto anchor=ImGui::GetItemRectMin();
                    for(int j=0;j<7;++j){
                        float x=anchor.x+w+(-8.65f+1.24f*j)*em;
                        x+=(ImGui::CalcTextSize("7").x-ImGui::CalcTextSize(labels[j]).x)*.5f;
                        ImGui::GetWindowDrawList()->AddText({x,anchor.y},IM_COL32(101,79,60,255),labels[j]);
                    }
                }
                ImGui::Separator();
            }
            ++shown;
            ImGui::PushID(number.c_str());
            const bool dead=playerDead(id);
            bool locked=!dead&&preferences.locked.count(id),chosen=p.picks.count(id);
            auto pos=ImGui::GetCursorScreenPos();
            bool movable=playerMovable(id)&&!busy;
            if(ImGui::InvisibleButton("select",{w,rowHeight})&&movable){
                if(chosen)p.picks.erase(id);else p.picks.insert(id);
                chosen=!chosen;p.notice.clear();
            }
            playerHit("pick"+number);
            bool hover=ImGui::IsItemHovered();
            auto* draw=ImGui::GetWindowDrawList();
            auto fg=IM_COL32(56,41,30,255),muted=IM_COL32(101,79,60,255),teal=IM_COL32(32,96,78,255);
            draw->AddRectFilled(pos,{pos.x+w,pos.y+rowHeight},chosen?IM_COL32(187,220,196,255):
                hover&&movable?IM_COL32(255,230,179,255):IM_COL32(255,249,231,168),.24f*em);
            float y=pos.y+(rowHeight-em)*.5f;
            const auto& d=c.details;
            std::string info=
#ifdef MK_PX_LIVE
                mewkit::px::unreadable(c,profiles)?"资料不全":
#endif
                playerDead(id)?"已故":profiles.count(id)&&profiles.at(id).retired?"退休":
                !d.valid?"":std::string(d.sex==0?"公 ":d.sex==1?"母 ":"无 ")+std::to_string(d.age)+" 岁";
            float right=pos.x+w-(stats?9.f*em:0);
            if(movable){
                auto a=ImVec2(pos.x+.32f*em,y+.13f*em);
                draw->AddRect(a,{a.x+.76f*em,a.y+.76f*em},chosen?teal:muted,3,0,1.5f);
                if(chosen)draw->AddRectFilled({a.x+3,a.y+3},{a.x+.76f*em-3,a.y+.76f*em-3},teal,2);
            }
            draw->PushClipRect({pos.x,y-2},{right-4.4f*em,pos.y+rowHeight},true);
            draw->AddText({pos.x+1.45f*em,y},fg,name.c_str());draw->PopClipRect();
            draw->AddText({right-4.3f*em,y},muted,info.c_str());
            if(stats&&d.valid)for(int j=0;j<7;++j)
                draw->AddText({right+(.35f+1.24f*j)*em,y},d.genetic[j]==7?teal:fg,std::to_string(d.genetic[j]).c_str());
            if(hover){
                ImGui::BeginTooltip();
                ImGui::Text("%s   #%s",name.c_str(),number.c_str());
                if(d.valid){
                    ImGui::Text("遗传   %d %d %d %d %d %d %d",d.genetic[0],d.genetic[1],d.genetic[2],d.genetic[3],d.genetic[4],d.genetic[5],d.genetic[6]);
                    if(c.parents.valid)ImGui::Text("双亲   #%llu / #%llu",(unsigned long long)c.parents.ids[0],(unsigned long long)c.parents.ids[1]);
                    for(auto& t:d.good)ImGui::Text("+ %s",t.name.c_str());
                    for(auto& t:d.bad)ImGui::Text("- %s",t.name.c_str());
                    for(auto& t:d.diseases)ImGui::Text("疾病   %s",t.name.c_str());
                }
                if(!movable&&!busy)ImGui::TextUnformatted("当前无法移动这只猫");
                ImGui::EndTooltip();
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(dead||busy||!mkPrefsValid||mkDate.paused());
            if(catButton(dead?"遗体":locked?"已锁":"锁定",lockWidth,locked,rowHeight)){
                playerHouse.setLock(id,!locked);
                MKSave();controller.updated=0;
            }
            playerHit("lock"+number);
            ImGui::EndDisabled();
            if(dead&&ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("生前锁定不影响遗体处理。");
            else if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",locked?"点击解锁，退休猫解锁后也会记住":"活着时禁止投送、丢弃和自动出征。死亡后照常处理遗体");
            ImGui::PopID();
        }
    }
    if(!shown)ImGui::TextDisabled("没有符合条件的猫咪");
    ImGui::EndChild();ImGui::EndChild();
    ImGui::SameLine();ImGui::BeginChild("destinations",{side,0},ImGuiChildFlags_Borders);
    if(p.picks.empty())ImGui::TextUnformatted("目标房间");
    else ImGui::Text("已选 %zu 只，移到",p.picks.size());
    ImGui::Separator();
    for(auto& key:order){
        auto dst=mewkit::findPlace(s,key);if(!dst)continue;
        ImGui::PushID(key.c_str());
        auto title=MKLabel(key)+"    "+std::to_string(groups[key].size())+" 只";
        ImGui::BeginDisabled(busy);
        if(catButton(title.c_str(),-1,!busy&&!p.picks.empty(),2.05f*em)&&!busy){
            if(p.picks.empty())p.notice="请先点左侧的猫咪";
            else playerMove(*dst);
        }
        playerHit(key);
        ImGui::EndDisabled();
        ImGui::PopID();
    }
    if(!p.picks.empty()&&catButton("取消选择",-1)){p.picks.clear();p.notice.clear();}
    if(!busy&&p.picks.empty()){
        ImGui::Spacing();
        ImGui::TextWrapped("锁猫照常分房、繁育，可手动入箱。可点“已锁”解除。");
    }
    if(mk.running){
        ImGui::Text("移动中  %zu / %zu",mk.history.size(),mk.total);
        ImGui::BeginDisabled(mkStop);
        if(catButton(mkStop?"正在停止":"停止移动",-1))mkStop=true;
        ImGui::EndDisabled();
    }
    ImGui::EndChild();
}
void DrawMK(){
    auto& s=g_snapshot;auto& p=playerPanel;
    if(mewkit::lab::probe()||(mewkit::lab::staged&&!mewkit::lab::matched)){
        ImGui::TextWrapped("请从 Steam 正常启动游戏。");return;
    }
    if(!mk.same(s)){ImGui::TextUnformatted("正在读取家园…");return;}
    if(ImGui::IsWindowAppearing())p.leave();
    mkModalOrigin=ImGui::GetWindowPos();mkModalSize=ImGui::GetWindowSize();
    auto em=ImGui::GetFontSize();
    bool busy=mk.running||clickRun.mode||mkRemains.id||delivery.pending||mewkit::furniture::busy();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{.42f*em,.30f*em});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{.45f*em,.32f*em});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{.62f*em,.53f*em});
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,.25f*em);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding,.36f*em);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,0.f);
    ImGui::PushStyleColor(ImGuiCol_Text,ImVec4{.14f,.10f,.07f,1});
    ImGui::PushStyleColor(ImGuiCol_TextDisabled,ImVec4{.34f,.29f,.23f,1});
    ImGui::PushStyleColor(ImGuiCol_ChildBg,ImVec4{.98f,.95f,.88f,.94f});
    ImGui::PushStyleColor(ImGuiCol_Border,ImVec4{.35f,.25f,.15f,.36f});
    ImGui::PushStyleColor(ImGuiCol_FrameBg,ImVec4{.91f,.87f,.78f,1});
    ImGui::PushStyleColor(ImGuiCol_CheckMark,ImVec4{.16f,.32f,.29f,1});
    const auto end=ImGui::GetCursorPosX()+ImGui::GetContentRegionAvail().x;
    if(catButton("分房",5*em,!p.settings)&&p.settings)p.leave();
    playerHit("rooms");ImGui::SameLine();
#ifdef MK_PX_LIVE
    if(catButton("旧档初始化",7*em,p.settings&&p.setup)){p.leave();p.setup=p.settings=true;}
    playerHit("setup");ImGui::SameLine();
#endif
    if(catButton("设置",5*em,p.settings&&!p.setup)){p.leave();p.settings=true;}
    playerHit("settings");ImGui::SameLine();ImGui::AlignTextToFramePadding();
    ImGui::Text("   第 %d 天",s.game_day);
    if(end>43*em){
        const auto locks=std::count_if(s.cats.begin(),s.cats.end(),[](const auto& c){
            return c.active&&!c.record_only&&preferences.locked.count(c.id)&&!playerDead(c.id);
        });
        ImGui::SameLine();ImGui::TextDisabled("   已锁 %d 只",int(locks));
    }
    ImGui::SameLine(end-7*em);ImGui::BeginDisabled(busy||mkDate.paused());
#ifdef MK_PX_LIVE
    if(p.setup){
        const bool ready=mkPrefsValid&&watchError.empty()&&profileDb==s.cat_database&&
            profileMenu==mewkit::clean::menuGeneration.load()&&mkStudy.matches(s,slotName,profileMenu);
        const bool changed=p.draftSlot!=slotName||p.draftDay!=s.game_day||p.draftMenu!=profileMenu;
        if(ready&&changed){
            p.draftSlot=slotName;p.draftDay=s.game_day;p.draftMenu=profileMenu;
            p.goals=mkStudy.record.history.targets.goals;p.explore=mkStudy.record.history.explore;
            p.notice.clear();
        }
        ImGui::BeginDisabled(!ready);
        if(catButton("下一步",7*em,true))ImGui::OpenPopup("确认初始化");
        playerHit("setup_next");
        ImGui::EndDisabled();
        if(mkConfirmModal("确认初始化",true)){
            if(changed)ImGui::CloseCurrentPopup();
            ImGui::TextColored({.61f,.17f,.09f,1},"将收起全屋可移动家具，原布局不会保留。");
            ImGui::TextWrapped("请先备份存档。确认后保存所选的 %d 项变异，启动一键布置，按分房需求全屋重摆。即使关闭自动摆家具，本次也会重摆。",int(p.goals.size()));
            ImGui::TextWrapped("可收纳的雕像和储藏柜也会收起。用不上的家具留在抽屉，自动喂食器不动。");
            if(preferences.confirmGive)ImGui::TextWrapped("投送富余猫前仍会逐只询问。");
            else ImGui::TextColored({.61f,.17f,.09f,1},"已关闭投送确认，富余猫将直接送走！");
            if(MKButton("返回修改"))ImGui::CloseCurrentPopup();
            ImGui::SameLine();
            ImGui::BeginDisabled(!ready||changed);
            if(MKButton("确认收起并布置")){
                if(mkSaveTargets(p.goals,p.explore)){p.leave();playerPanelArrange(true);}
                else p.notice="未能保存目标，请检查家园资料和目录权限后重试。";
                ImGui::CloseCurrentPopup();
            }
            playerHit("setup_confirm");
            ImGui::EndDisabled();
            ImGui::EndPopup();
        }
    }else
#endif
    {
        if(catButton("一键布置",7*em,true)){p.leave();playerPanelArrange();}
        playerHit("arrange");
    }
    ImGui::EndDisabled();
#ifdef MK_PX_LIVE
    int skipped=0;
    MKId firstSkipped=0;
    for(const auto& c:s.cats)if((mewkit::home(c.location_key)||c.location_key.rfind("box:",0)==0)&&
                                  mewkit::px::unreadable(c,profiles)){
        if(!skipped++)firstSkipped=c.id;
    }
    if(skipped)ImGui::TextColored({.61f,.17f,.09f,1},"资料不全 %d 只（#%llu），自动操作将保留原位。",skipped,(unsigned long long)firstSkipped);
#endif
    if(!preferences.confirmGive&&mkPrefsValid&&!mkDate.paused())
        ImGui::TextColored({.61f,.17f,.09f,1},"一键布置会直接投送富余猫，包括新猫、特殊来猫和永久幼猫。请先锁定想留下的猫。");
    if(mkDate.paused()){
        ImGui::TextWrapped("当前第 %d 天，上次记录第 %d 天。请先采用当前日期，再使用自动操作。",s.game_day,mkDate.latest);
        if(!watchError.empty())ImGui::TextWrapped("%s",watchError.c_str());
        ImGui::BeginDisabled(!mkPrefsValid||busy);
        if(MKButton("采用当前日期"))ImGui::OpenPopup("确认回档");
        if(mkConfirmModal("确认回档")){
            ImGui::TextWrapped("保留锁猫名单并停止旧进度的自动操作。采用后请到设置查看繁育记录，若仍超前，可按当前进度重建。");
            if(MKButton("取消"))ImGui::CloseCurrentPopup();
            ImGui::SameLine();
            if(MKButton("确认采用")){
                if(!mkAdoptDate(s)&&watchError.empty())watchError="未能采用当前日期，请清空选择并等待家园加载后重试。";
                ImGui::CloseCurrentPopup();
            }
            ImGui::EndPopup();
        }
        ImGui::EndDisabled();
    }else if(!watchError.empty())ImGui::TextWrapped("%s",watchError.c_str());
    else if(mkLiveOnly()&&playerHouse.failed)ImGui::TextWrapped("无法读写锁猫记录，请检查插件目录权限");
    else if(p.setup)ImGui::TextWrapped("%s",p.notice.c_str());
    else if(mkLiveOnly()&&p.settings)ImGui::TextDisabled("按家园猫咪记录设置和锁定     v" MK_PLAYER_VERSION);
    else if(p.settings)ImGui::TextDisabled("设置随当前存档自动保存     v" MK_PLAYER_VERSION);
    else if(!p.notice.empty())ImGui::TextWrapped("%s",p.notice.c_str());
    else ImGui::TextWrapped("点左边的猫咪，可多选。再点右边的房间，立即移动。");
    if(p.settings)playerSettings(em);else playerRooms(em,busy);
    ImGui::PopStyleColor(6);ImGui::PopStyleVar(6);
}
