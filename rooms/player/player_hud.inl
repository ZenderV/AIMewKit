// Player-only controls. No Run/EndDay/QA entry point in the player frame.
namespace {
#ifndef MK_PANEL_TEST
void mkDailyPoll(){
    static ULONGLONG last=0;
    if(!g_last_poll||last==g_last_poll||profileDb!=g_snapshot.cat_database)return;
    last=g_last_poll;
#ifdef MK_PX_PREVIEW
    if(!mk.running&&!delivery.pending&&!mkRemains.id&&!mewkit::furniture::busy()&&
       !roomcats::HasPendingCatAction()&&!roomcats::HasPendingCatMove()&&!roomcats::NewbornBatchActive()){
        try{
            auto menu=mewkit::clean::menuGeneration.load();
            bool allowed=profileMenu==menu&&mkPrefsValid&&!mkDate.paused()&&!mkOriginCard.preparing&&
                (mkLiveOnly()||(watchError.empty()&&mkDate.slot==slotName&&mkDate.observed==g_snapshot.game_day));
            auto folder=mkPersistent()&&!mkLiveOnly()?MKSettings().parent_path():std::filesystem::path{};
            mkStudy.poll(g_snapshot,profiles,folder,slotName,menu,allowed,
                [](mewkit::Id id,std::array<mewkit::Id,2>& parents){
                    return roomcats::ReadParentIds(g_snapshot.cat_database+0x38,id,parents);
                }
#ifdef MK_PX_LIVE
                ,true
#endif
            );
#ifdef MK_PX_LIVE
            if(!mkStudy.matches(g_snapshot,slotName,menu)||clickRun.mode)mkAvailability={};
            else if(GetTickCount64()>=mkAvailability.next){
                try{mkAvailability.refresh(menu);}catch(...){mkAvailability={};}
                mkAvailability.next=GetTickCount64()+1000;
            }
#endif
        }catch(...){mkStudy={};}
    }
#endif
    auto key=mkLiveOnly()?(mkSaveBase.empty()?std::string("temporary"):mkSaveBase):slotName;
    player_daily::observe(g_snapshot,key,profiles,preferences);
    static std::string previous;
    auto status=mkLiveOnly()?"家园读取 "+mkSaveIssue:std::string(mkSaveIssue=="founder"?"已核实存档 住户":"已核实存档");
    if(previous!=status&&!key.empty()){Log("MK_PLAYER "+status);previous=status;}
}
#endif
void playerStart(PlayerClick::Mode mode,bool initialize=false){
    // Never interrupt a submitted move, a donation or an existing click.
    if(clickRun.mode||mk.running||mkRemains.id||delivery.pending||mewkit::furniture::busy())return;
    const auto& s=g_snapshot;
    Log(mode==PlayerClick::Box?"MK_INPUT 选猫出征":"MK_INPUT 一键布置");
    clickRun={};clickRun.initialize=initialize;clickRun.db=s.cat_database;clickRun.day=s.game_day;clickRun.scene=s.scene;
    clickRun.generation=s.generation;
    clickRun.menu=mewkit::clean::menuGeneration.load();
    if(profileDb==s.cat_database&&profileMenu==clickRun.menu)clickRun.slot=slotName;
    clickRun.mode=mode;clickRun.requested=clickRun.choices();
    clickRun.starting=true;clickRun.expires=GetTickCount64()+6000;
    mkPlayerReady(false);
}
void playerPanelArrange(bool initialize){
    g_open=false;playerStart(PlayerClick::Arrange,initialize);
}
void playerHud(){
    if(!g_open)playerPanel.leave();
    g_mouse.ClearHud();
    auto& s=g_snapshot;
    if(g_open||!g_has_house||!s.in_house||!s.valid||s.suspended||!s.scene||
       mewkit::lab::probe()||!mk.same(s)||g_view.screening||g_view.IsParents())return;
#ifndef MK_PANEL_TEST
    for(auto off:{0x4b0,0x4d8,0x4da,0x4db}){
        unsigned char v=1;if(!mkRead(s.scene+off,v)||v)return;
    }
#endif
    const auto size=ImGui::GetIO().DisplaySize;
    const float unit=std::min(size.x/16.f,size.y/9.f);
    if(unit<30)return;
    const float scale=std::clamp(unit/107.f,.28f,1.32f);
    const float left=(size.x-16*unit)/2,top=(size.y-9*unit)/2;
    const bool busy=mewkit::furniture::busy()||clickRun.mode||mk.running||delivery.pending||mkRemains.id;
    const int flags=ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|
        ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoFocusOnAppearing;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,7*scale);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,4*scale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{4*scale,4*scale});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{4*scale,4*scale});
    ImGui::PushStyleColor(ImGuiCol_WindowBg,ImVec4(.15f,.12f,.10f,.97f));
    ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(.14f,.10f,.08f,1));
    ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(.94f,.85f,.68f,1));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(1,.93f,.77f,1));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive,ImVec4(.96f,.68f,.40f,1));
    auto start=[&](const char* key,float x,float y){
        ImGui::SetNextWindowPos({left+x*unit,top+y*unit},ImGuiCond_Always,{.5f,0});
        ImGui::Begin(key,nullptr,flags);
        ImGui::SetWindowFontScale(scale*.91f);
    };
    auto finish=[&](int i){
        auto p=ImGui::GetWindowPos(),z=ImGui::GetWindowSize();
        g_mouse.hud[i]={int(p.x),int(p.y),int(p.x+z.x),int(p.y+z.y)};
        ImGui::End();
    };
    auto button=[&](const char* name,float width){
        return ImGui::Button(name,{width*scale,34*scale});
    };
    auto hint=[](const char* text){
        if(!ImGui::IsItemHovered())return;
        ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(.14f,.10f,.08f,1));
        ImGui::SetTooltip("%s",text);ImGui::PopStyleColor();
    };
    start("##playerHome",9.72f,1.16f);
    if(clickRun.mode){
        if(button("停止后续操作",172)){
            Log("MK_INPUT 停止后续操作");if(mk.running)mkStop=true;
            clickRun.end("已停止后续操作。已提交的操作仍可能完成，请核对家园。");
        }
    }else{
        ImGui::BeginDisabled(busy);
        if(button("一键布置",108))playerStart(PlayerClick::Arrange);
        hint("先清便、处理遗体、接纳新猫和摆家具，再处理富余猫，最后调房。\n富余猫可能包括新猫、特殊来猫和永久幼猫。送出无法撤销，请先锁定想留下的猫。");
        ImGui::SameLine();
        if(button("分房 / 锁猫",118)){playerPanel.leave();g_open=true;}
        hint("手动分房、锁猫和设置。旧存档可先点旧档初始化，选择要保留的变异。");
        ImGui::EndDisabled();
    }
#ifdef MK_PX_LIVE
    if(!busy&&mkPrefsValid&&!preferences.confirmGive)
        ImGui::TextColored({1.f,.77f,.48f,1},"直接投送，含新猫和特殊猫");
    if(!busy&&mkStudy.matches(s,slotName,profileMenu)&&mkAvailability.full&&
       mkAvailability.party==preferences.pureParty&&GetTickCount64()<=mkAvailability.next+1000)
        ImGui::TextColored({.65f,.95f,.74f,1},mkStudy.record.history.active?
            "当前目标可满配出征 · %d 只":"全 7 可满配出征 · %d 只",preferences.pureParty);
#endif
    finish(0);
    if(clickRun.waiting){
        const bool give=clickRun.mode==PlayerClick::Arrange;
        const bool discard=give&&clickRun.discard;
        const bool ready=!give||clickRun.inspecting(clickRun.inspectId);
        start("##playerConfirm",8.f,give?2.25f:3.9f);
        ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(1,.96f,.84f,1));
        ImGui::PushTextWrapPos(460*scale);
        if(give&&!clickRun.giveWarning.empty()){
            ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(1.f,.53f,.28f,1));
            ImGui::Text("特别提醒 · %s",clickRun.giveWarning.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::TextUnformatted(clickRun.prompt.c_str());
        ImGui::PopTextWrapPos();ImGui::PopStyleColor();
#ifdef MK_PX_LIVE
        if(give)ImGui::TextColored({1,.96f,.84f,1},"点否只跳过这只猫，停止请点上方按钮。");
#endif
        if(button(discard?"否，保留":give?"否，不投送":"取消",110)){
            Log(discard?"MK_INPUT 拒绝丢弃":give?"MK_INPUT 拒绝投送":"MK_INPUT 取消入箱");
#ifdef MK_PX_LIVE
            if(give){
                clickRun.declined.insert(clickRun.inspectId);
                clickRun.resetPrompt();clickRun.giveWarning.clear();
                clickRun.flow.progress(GetTickCount64());
                controller.updated=controller.stableSince=0;g_last_poll=0;
            }else clickRun.end("已取消，未入箱");
#else
            clickRun.end(give?"本次不再投送，已完成的布置保留":"已取消，未入箱");
#endif
        }
        ImGui::SameLine();
        const std::string confirm=discard?"是，永久丢弃这只猫":give?"是，投送这只猫":"确认入箱 "+std::to_string(preferences.pureParty)+" 只";
        ImGui::BeginDisabled(!ready);
        if(button(confirm.c_str(),190)&&ready&&clickRun.waiting){
            Log(std::string(discard?"MK_PLAYER approveDiscard day=":give?"MK_PLAYER approveGive day=":"MK_PLAYER approve day=")+std::to_string(s.game_day)+
                (give?" id="+std::to_string(clickRun.inspectId):
                 " count="+std::to_string(today.team.size())+" borrowed="+std::to_string(today.borrowed.size())));
            clickRun.waiting=false;clickRun.approved=true;
#ifdef MK_PX_LIVE
            clickRun.flow.progress(GetTickCount64());
#endif
            controller.updated=controller.stableSince=0;g_last_poll=0;
        }
        ImGui::EndDisabled();
        finish(1);
    }else{
    start("##playerParty",14.70f,6.63f);
    ImGui::BeginDisabled(busy);
    int& party=preferences.pureParty;
    ImGui::BeginDisabled(mkDate.paused()||!mkPrefsValid||party<=1);
    if(button("-##party",32)&&party>1){--party;MKSave();controller.updated=0;}
    ImGui::SameLine();
    ImGui::EndDisabled();
    std::string label="选猫出征 "+std::to_string(party)+"###sendparty";
    if(button(label.c_str(),120))playerStart(PlayerClick::Box);
    hint("按入箱前数量判断下限。低于下限或可能影响繁育时先确认。只入箱，不出发。");
    ImGui::SameLine();
    ImGui::BeginDisabled(mkDate.paused()||!mkPrefsValid||party>=4);
    if(button("+##party",32)&&party<4){++party;MKSave();controller.updated=0;}
    ImGui::EndDisabled();ImGui::EndDisabled();finish(1);
    }
    ImGui::PopStyleColor(5);ImGui::PopStyleVar(4);
    if(g_open){g_mouse.ClearHud();return;}
#ifdef MK_PX_LIVE
    bool sameScene=clickRun.db==s.cat_database&&clickRun.scene==s.scene&&clickRun.generation==s.generation&&
        clickRun.menu==mewkit::clean::menuGeneration&&clickRun.day==s.game_day&&
        (clickRun.slot.empty()||clickRun.slot==slotName);
    if(clickRun.mode||(GetTickCount64()<clickRun.show&&sameScene)){
#else
    if(clickRun.mode||GetTickCount64()<clickRun.show){
#endif
        ImGui::SetNextWindowPos({size.x*.5f,top+8.15f*unit},ImGuiCond_Always,{.5f,.5f});
        ImGui::SetNextWindowBgAlpha(.95f);
        ImGui::Begin("##playerStatus",nullptr,flags|ImGuiWindowFlags_NoInputs);
        ImGui::SetWindowFontScale(scale*.91f);
        ImGui::PushTextWrapPos(std::min(size.x*.8f,620*scale));
#ifdef MK_PX_LIVE
        auto message=mewkit::workflow::status(clickRun,delivery.pending,
            clickRun.waiting&&clickRun.inspectId&&clickRun.inspecting(clickRun.inspectId),preferences.confirmGive);
#else
        std::string message=clickRun.starting?clickRun.result:clickRun.inspectPending?"正在打开待投送猫咪的面板":
            clickRun.waiting&&clickRun.inspectId&&!clickRun.inspecting(clickRun.inspectId)?"请重新选中待投送的猫，或点否取消":
            mkRemains.id?"正在处理遗体，请等待游戏确认":clickRun.waiting?(clickRun.mode==PlayerClick::Arrange?"等待确认，尚未投送":"等待确认，尚未入箱"):clickRun.mode?(delivery.pending?"正在核对投送，请完成游戏对话":
            mk.running&&executing==MKBatch::Admit?"正在接新猫入屋":
            mk.running?"正在移动猫咪，请稍候":clickRun.mode==PlayerClick::Box?"正在核对出征队伍":
            !clickRun.cleaned?"正在清理所有房间的便便":
            !clickRun.guestsDone?"正在核对今日来猫和可入住房间":
            preferences.furnish&&!clickRun.furnished?"正在规划房间和摆放家具，已调整 "+std::to_string(clickRun.moved.size())+" 件":preferences.confirmGive?"正在布置，投送前会逐只询问":"正在布置，富余猫会永久送给 NPC，请勿结束今天"):clickRun.result;
#endif
        if(delivery.pending&&!clickRun.giveWarning.empty())
            ImGui::TextColored({1.f,.53f,.28f,1},"特别提醒 · %s",clickRun.giveWarning.c_str());
        ImGui::TextUnformatted(message.c_str());ImGui::PopTextWrapPos();ImGui::End();
    }
}
}
