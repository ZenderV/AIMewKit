void MKBoard(const mewkit::decor::Board& board,const mewkit::decor::Piece& item,int x,int y,bool dest){
    using namespace mewkit::decor;
    auto draw=ImGui::GetWindowDrawList();
    auto origin=ImGui::GetCursorScreenPos();
    float side=std::min(ImGui::GetFontSize()*.68f,std::max(2.f,ImGui::GetContentRegionAvail().x/board.width));
    auto tile=[&](int col,int row,ImU32 color){
        float x0=origin.x+side*col,y0=origin.y+side*(board.height-1-row);
        draw->AddRectFilled({x0,y0},{x0+side-.8f,y0+side-.8f},color);
    };
    for(int j=0;j<board.height;++j)for(int i=0;i<board.width;++i){
        char v=board.tiles[board.at(i,j)];
        tile(i,j,v=='0'?IM_COL32(48,51,65,255):v=='2'?IM_COL32(146,147,161,255):IM_COL32(96,99,115,255));
    }
    cells(item,x,y,[&](int i,int j,char type){
        if(type!='3')tile(i,j,dest?IM_COL32(96,225,167,255):IM_COL32(255,190,90,255));
        return true;
    });
    ImGui::Dummy({board.width*side,board.height*side});
}
#include "decor_ui.inl"
void MKRoomUses(){
    using namespace mewkit;
    auto next=preferences.uses;
    bool busy=mk.running||!mk.plans.empty()||delivery.pending;
    ImGui::Separator();
    ImGui::TextUnformatted("本档房间用途");
    ImGui::SameLine();
    ImGui::BeginDisabled(busy||slotName.empty()||world.slot!=slotName||mkDate.paused()||!watchError.empty());
    if(MKButton("全部恢复自动"))next.clear();
    if(ImGui::BeginTable("##roomUses",5,ImGuiTableFlags_RowBg|ImGuiTableFlags_SizingStretchProp)){
        for(auto head:{"房间","自动","主繁育","副繁育","只安置"})ImGui::TableSetupColumn(head);
        ImGui::TableHeadersRow();
        for(auto& [key,cap]:world.rooms){
            ImGui::PushID(key.c_str());
            ImGui::TableNextRow();ImGui::TableNextColumn();ImGui::TextUnformatted(mkDest(key).c_str());
            for(auto role:{RoomUse::Auto,RoomUse::Main,RoomUse::Second,RoomUse::Housing}){
                ImGui::TableNextColumn();ImGui::PushID(int(role));
                if(ImGui::RadioButton("##role",roomUse(next,key)==role))setUse(next,key,role);
#ifdef MK_PANEL_TEST
                if(key=="room:Attic")roomUseButtons[int(role)]=ImGui::GetItemRectMin();
#endif
                ImGui::PopID();
            }
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::EndDisabled();
    if(next!=preferences.uses){
        preferences.uses=std::move(next);
        if(delivery.armed)delivery.stop("房间用途已变更，请重新授权投送");
        mkForgetMoves();controller.stableSince=0;MKSave();mkUpdate(true);
    }
    ImGui::TextWrapped("主、副房各限一间，改选后旧房恢复自动。只安置不安排配对或变异探索，防止自然交配仍需禁繁家具。");
    if(busy)ImGui::TextWrapped("请先处理待办，待移动或投送结束后再改用途。");
    if(delivery.armed)ImGui::TextWrapped("更改用途会停止本次 NPC 投送授权。");
    bool possible=false;
    for(auto& [key,cap]:world.rooms)possible|=allowNursery(preferences.uses,key);
    if(!possible)ImGui::TextWrapped("当前没有房间可作主繁育房。请指定主房或留一间自动。");
    if(!preferences.uses.empty())ImGui::TextWrapped("只有自动房可用于变异探索。指定的繁育房不接纳新来猫，未配对时仍可安置现有住户。");
    for(auto& [key,role]:preferences.uses){
        auto title=mkDest(key);
        if(!world.rooms.count(key)){
            ImGui::TextWrapped("%s 当前未开放，保留设置。可用全部恢复自动解除。",title.c_str());continue;
        }
        if(!breedingUse(role))continue;
        if(role==RoomUse::Second&&(!preferences.parallel||world.rooms.size()<3))
            ImGui::TextWrapped("%s 暂作候补，副组需至少三房并开启两房并行繁育。",title.c_str());
        if(key==today.nursery||key==today.secondary)continue;
        auto& sum=world.rooms.at(key).sum;
        if(sum.suppress>0)ImGui::TextWrapped("%s 当前禁繁，准备配对前先移走禁繁家具。",title.c_str());
        if(sum.evolution!=0||sum.risk>0||sum.health<0)
            ImGui::TextWrapped("%s 请检查突变、打架风险和卫生，达标后再配对。",title.c_str());
    }
}
void MKHomePlan(){
    using namespace mewkit;
    auto& w=world;auto& a=today;
    if(!w.effects||!a.complete||w.rooms.empty()){ImGui::TextDisabled("等待房间和住户资料完整");return;}
    static const char* guide[]={"","先补舒适，双亲和幼猫按夜轮换。","优先两房并行补项，避免把大部分猫挤在一间。",
      "阁楼已扩大。先争取两房并行，第三间按缺项、接班或疗养需要安排。",
      "量产后保留一组全 7，其他房可用于旁系、指定传承或探索。",
      "按现有亲本和家具分配繁育、探索与战备空间。无需为填满房间而留猫。"};
    MKRoomUses();
    if(!w.effects||!a.complete||w.rooms.empty())return;
    auto& frank=w.tasks[3];
    if(w.rooms.size()<5&&frank.valid&&frank.unlocked&&frank.key.rfind("house_upgrade_",0)==0&&frank.goal>0){
        if(frank.reward||frank.points>=frank.goal)
            ImGui::TextWrapped("弗兰克 · 请完成扩房对话。返回家园后，按实际开放房间重新规划。");
        else ImGui::TextWrapped("弗兰克 · %zu 间房，扩房还需 %d 只符合条件的退休猫。",w.rooms.size(),frank.goal-frank.points);
    }
    if(preferences.uses.empty())ImGui::TextWrapped("%s",guide[std::min(size_t(5),w.rooms.size())]);
    MKDecor();
    auto space=forecast(g_snapshot,w,a);
    ImGui::TextWrapped("%s空位 %d 个，另有繁育房空位 %d 个。按每屋前四只不扣舒适计算，未计返家后的属性变化。",
        a.safe?"按计划安置后普通房":"按当前实际分布普通房",space.spare,space.shared);
    if(space.blocked)ImGui::TextWrapped("%d 间有住户的房间存在风险，暂不计其余量。",space.blocked);
    if(space.returning){
        if(space.remaining())ImGui::TextWrapped("箱内 %d 只全部回家，即使混住仍缺 %d 个空位。先补舒适或腾出安全空间。",
            space.returning,space.remaining());
        else if(space.lack())ImGui::TextWrapped("箱内 %d 只全部回家，普通房还差 %d 个空位。补足前需暂时混住，可能干扰配对。",
            space.returning,space.lack());
        else ImGui::TextWrapped("箱内 %d 只全部回家后，普通房还可再住 %d 只。",space.returning,space.spare-space.returning);
    }
    if(space.breeders)ImGui::TextWrapped("若每对各留两只幼猫，次日转出幼猫并安置全部箱内成员，普通房还需 %d 个空位。",
        space.shortfall());
    if(a.parallelGap)ImGui::TextWrapped("暂不开副房。试排两组时按箱内全员和每对一只幼猫预留，普通房还缺 %d 个安全位置。",a.parallelGap);
    if(!a.parallelNote.empty())ImGui::TextWrapped("%s",a.parallelNote.c_str());
    if(a.missing)ImGui::TextWrapped("缺少 %d 项可育的 7，利用空位补全屋吸引力，留意室外新血。",a.missing);
    if(!a.safe)ImGui::TextWrapped("当前仅供参考。%s",a.problem.c_str());
    if(!a.hazards.empty())ImGui::TextWrapped("请先处理保护猫的突变、卫生或冲突风险   %s",mkTeam(a.hazards).c_str());
    auto alt=retrofit(g_snapshot,w,preferences,a);
    if(!alt.key.empty()){
        ImGui::TextWrapped("独立繁育改造参考   %s 腾出 %d 只，双亲入住房间后补舒适 %d、刺激 %d、卫生 %d。",
            mkDest(alt.key).c_str(),alt.redistribute,alt.comfort,alt.stim,alt.health);
        ImGui::TextWrapped("其余房间按此试排共缺 %d 点舒适。先补负值并检查卫生、疾病和副作用，再重算。此参考不会直接执行。",alt.extra);
    }
    ImGui::TextWrapped("下列建议按计划搬完后的净值计算。数字是建议补足的属性，摆放时请同时检查副作用。");
    for(auto& [key,cap]:a.projected){
        bool preserve=false;
        for(auto& [id,v]:a.cats)if(!v.dead&&v.target==key&&v.preserveDisease)preserve=true;
        auto tip=furnishing(a,key,preserve);
        ImGui::Separator();
        ImGui::Text("%s   %s   %d 只   净舒适 %g   刺激 %g   卫生 %g   突变 %g",mkDest(key).c_str(),
            tip.role.c_str(),cap.count,cap.net(),cap.sum.stim,cap.sum.health,cap.sum.evolution);
        if(cap.sum.risk>0)ImGui::TextWrapped("先移走增加打架风险的家具。");
        if(tip.preserve)ImGui::TextWrapped("目标疾病在这里。卫生保持 0 至 10，建议 3 至 8。");
        if(cap.sum.evolution>0)ImGui::TextWrapped("已有目标的猫请保持突变为 0。突变试验只留一只可替代的猫。");
        if(cap.sum.suppress>0&&w.rooms.size()==1&&preferences.uses.empty())ImGui::TextWrapped("唯一房间禁繁，准备育种时请移出禁欲家具。");
        if(tip.comfort||tip.stim||tip.health)
            ImGui::Text("建议补足   舒适 +%d   刺激 +%d   卫生 +%d",tip.comfort,tip.stim,tip.health);
        else ImGui::TextDisabled("舒适、刺激与卫生已达建议下限");
    }
    ImGui::Separator();
    bool explore=preferences.explore;
    ImGui::BeginDisabled(slotName.empty());
    if(ImGui::Checkbox("允许分房时探索变异",&explore)){
        if(!explore){preferences.explore=preferences.repeatParts=preferences.wideExplore=false;MKSave();mkUpdate(true);}
        else ImGui::OpenPopup("变异探索确认");
    }
    if(mkConfirmModal("变异探索确认")){
        ImGui::TextUnformatted("可能随机改变猫的部位，搬回原房无法撤销。\n本档五房、两对全 7 亲本和余粮充足时，才考虑安排一只富余全 7 猫。");
        if(MKButton("取消"))ImGui::CloseCurrentPopup();
        ImGui::SameLine();
        if(MKButton("确认本档允许探索")){preferences.explore=true;preferences.wideExplore=false;MKSave();mkUpdate(true);ImGui::CloseCurrentPopup();}
        ImGui::EndPopup();
    }
    if(preferences.explore){
        if(ImGui::Checkbox("允许三房起探索，突变大于 10 至 30，仍须两对全 7",&preferences.wideExplore)){
            MKSave();mkUpdate(true);
        }
        if(ImGui::Checkbox("允许已有未关注变异的猫探索空部位，每项需另有两只安全留家全 7 携带者",&preferences.repeatParts)){
            MKSave();mkUpdate(true);
        }
        if(preferences.repeatParts)ImGui::TextWrapped("还需至少一只安全留家的可育全 7 猫同时拥有整套变异编号，前后腿也要对应。关注任一部位可保护整只猫。");
    }
    ImGui::EndDisabled();
    ImGui::TextWrapped("需一间空房，突变%s，净舒适至少 2。取得目标后转到零突变房传承。",preferences.wideExplore?"大于 10 且不超过 30":"10 至 20");
#ifdef MK_BETA_PURE
    if(preferences.explore&&preferences.rush&&preferences.phased)
        ImGui::TextWrapped("目标部位已占用时跳过。找双头需要进化大于 10。家中已有目标后优先传承。");
#endif
    if(!a.exploreNote.empty())ImGui::TextWrapped("%s",a.exploreNote.c_str());
    if(a.explorer)ImGui::Text("探索候选   %s",mkName(a.explorer).c_str());
    if(w.rooms.size()>=3&&ImGui::TreeNode("手动打架培养 · 查看候选")){
        ImGui::TextWrapped("可能重伤或死亡。奖励只提高这只猫的战力，不能遗传。仅预览，由你手动安排。");
        if(controller.rooms||controller.team||delivery.armed||delivery.pending)
            ImGui::TextWrapped("请先停用自动分房、备队和投送，再查看候选，避免与托管冲突。");
        else{
            auto trial=mewkit_surplus::fightPreview(g_snapshot,profiles,w,preferences,a,watch.goals);
            if(trial.first)ImGui::TextWrapped("可用空房   %s   候选 %s   净舒适 %g   卫生 %g   打架风险 %g",
                mkDest(trial.room).c_str(),mkTeam({trial.first,trial.second}).c_str(),trial.after.net(),
                trial.after.sum.health,trial.after.sum.risk);
            else ImGui::TextWrapped("需要可配全 7 储备、两只健康富余成猫和一间无变异的空房。配对相容时还需禁繁。");
        }
        ImGui::TreePop();
    }
}
