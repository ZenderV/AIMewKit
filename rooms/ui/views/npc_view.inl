bool mkOnlyReserved=false;
std::string MKRecipientNames(){
    std::string list;
    for(int i=0;i<6;++i)if(preferences.recipients&(1<<i)){
        if(!list.empty())list+="、";
        list+=mewkit::npcName(i);
    }
    return list.empty()?"无":list;
}
void MKScope(){
    using namespace mewkit;
#ifdef MK_PANEL_TEST
    ImGui::SetNextItemOpen(true);
#endif
    if(!ImGui::TreeNode("本档接收范围"))return;
    ImGui::TextWrapped("限制指定投送和自动匹配。只保存范围，换档后仍需重新授权。");
    ImGui::BeginDisabled(delivery.armed||delivery.pending||slotName.empty());
    bool changed=false;
    for(int i=0;i<6;++i){
        if(i%3)ImGui::SameLine();
        bool active=(preferences.recipients&(1<<i))!=0;
        ImGui::PushID(i);
        if(ImGui::Checkbox(npcName(i),&active)){
            preferences.recipients^=1<<i;changed=true;
        }
#ifdef MK_PANEL_TEST
        if(i==3)frankScope={ImGui::GetItemRectMin().x+5,ImGui::GetItemRectMin().y+5};
#endif
        ImGui::PopID();
    }
    if(ImGui::Checkbox("跳过满级阶段",&preferences.unlocksOnly))changed=true;
#ifdef MK_PANEL_TEST
    onlyUnlocks={ImGui::GetItemRectMin().x+5,ImGui::GetItemRectMin().y+5};
#endif
    ImGui::EndDisabled();
    ImGui::TextWrapped("满级阶段按游戏配置识别，包括博士后续任务、布奇后续扩仓和其他满级奖励。");
    if(changed){MKSave();controller.stableSince=0;mkUpdate(true);}
    ImGui::TreePop();
}
void MKNpcs(){
    using namespace mewkit;
    auto& d=delivery;auto& s=g_snapshot;
    if(MKButton("返回托管")){mkPage=3;return;}
    ImGui::SameLine();ImGui::Text("第 %d 天   NPC 任务   /   逐只复核，当天不限量",s.game_day);
    ImGui::TextWrapped("先选择接收人和范围。仅考虑双亲记录完整、无标记的非保护猫。守家日暂停。");
    if(!mkDeliveryStatus.empty())ImGui::TextWrapped("%s",mkDeliveryStatus.c_str());
    else if(!mkYesterdayStatus.empty())ImGui::TextWrapped("%s",mkYesterdayStatus.c_str());
    MKScope();
    if(preferences.recipients!=63||preferences.unlocksOnly)
        ImGui::TextWrapped("允许   %s%s",MKRecipientNames().c_str(),preferences.unlocksOnly?"   跳过满级阶段":"");
    ImGui::BeginDisabled(d.armed||d.pending);
    ImGui::Checkbox("幼猫",&d.rules.kittens);ImGui::SameLine();
    ImGui::Checkbox("未退休成猫",&d.rules.adults);ImGui::SameLine();
    ImGui::Checkbox("退休猫",&d.rules.retired);ImGui::SameLine();
    ImGui::Checkbox("退休且守过家",&d.rules.veterans);
    ImGui::SameLine();ImGui::Checkbox("仅限已变老",&d.rules.eldersOnly);
    ImGui::Checkbox("退休猫允许放弃未关注的技能，包括仅剩一份的技能",&d.rules.retiredSkills);
    if(ImGui::Checkbox("允许分开保留未关注的变异，可能失去整套组合",&d.rules.splitParts)){
        controller.stableSince=0;mkUpdate(true);
    }
#ifdef MK_PANEL_TEST
    partsBox={ImGui::GetItemRectMin().x+5,ImGui::GetItemRectMin().y+5};
#endif
    if(ImGui::Checkbox("仅在分房完成且普通房缺预留空位时投送",&d.rules.tightOnly)){
        controller.stableSince=0;mkUpdate(true);
    }
#ifdef MK_PANEL_TEST
    tightBox={ImGui::GetItemRectMin().x+5,ImGui::GetItemRectMin().y+5};
#endif
    ImGui::EndDisabled();
    if(d.rules.tightOnly){
        auto beds=forecast(s,world,today);
        ImGui::TextWrapped("按箱内 %d 只、每对预留两只幼猫计算。计划普通房空位 %d，缺 %d。执行时以实际分房为准。",
            beds.returning,beds.spare,beds.shortfall());
    }
    OfferAudit audit;
    auto candidates=offers(s,profiles,world,today,preferences,watch.goals,d.rules,&audit,true);
    if(d.rules.splitParts)ImGui::TextWrapped("分房稳定、有后备亲本且可育全 7 至少八只时，每个部位单独核对两只备份及不同配偶。技能仍须成套保留。");
    auto showProof=[&](MKId id){
        if(!audit.split.count(id))return;
        ImGui::TextWrapped("分项保留   每行列出两只备份及各自可选的配偶，不保证遗传。");
        for(auto& [k,p]:audit.split.at(id)){
            auto bits=profiles.at(id).limb(k);
            ImGui::TextWrapped("%s %s%s   #%llu × #%llu   #%llu × #%llu",MKTitle(k).c_str(),k.c_str(),
                bits==3?" 双肢位":bits==1?" 肢位 1":bits==2?" 肢位 2":"",
                (unsigned long long)p[0],(unsigned long long)p[1],(unsigned long long)p[2],(unsigned long long)p[3]);
        }
    };
    if(ImGui::BeginTable("##npcProgress",6,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH)){
        const char* heads[]={"接收人","状态","进度与奖励","原生","可送","去重"};
        float widths[]={10,6,14,4,7,4};
        for(int i=0;i<6;++i)ImGui::TableSetupColumn(heads[i],ImGuiTableColumnFlags_WidthStretch,widths[i]);
        ImGui::TableHeadersRow();
        for(int i=0;i<6;++i){
            auto& t=world.tasks[i];ImGui::TableNextRow();ImGui::TableNextColumn();
            bool allowed=permits(preferences,i,t);
            ImGui::BeginDisabled(d.armed||d.pending||!allowed);
            if(ImGui::RadioButton(npcName(i),i==d.chosen))d.chosen=i;
            ImGui::EndDisabled();ImGui::TableNextColumn();
            ImGui::TextUnformatted(!t.valid||t.quests<0?"未读取":!t.unlocked?"未解锁":t.reward?"待领奖":
                t.quests==5?"任务已满":!allowed?"已排除":t.ready()?"可接收":"暂停");
            if(i==0&&t.valid&&t.quests>=0&&ImGui::IsItemHovered())
                ImGui::SetTooltip("博士任务 %d / 5。满五项时需先完成任务。",t.quests);
            ImGui::TableNextColumn();
            auto info=rewardInfo(t);
            if(t.valid&&t.goal)ImGui::TextWrapped("%d / %d   %s",t.points,t.goal,info?info->title:"");else ImGui::TextDisabled("—");
            if(ImGui::IsItemHovered()&&!t.key.empty()){
                ImGui::BeginTooltip();ImGui::TextUnformatted(t.key.c_str());
                if(info){
                    ImGui::Text("%s   还差 %d 点",info->maximum?"满级阶段":"常规阶段",std::max(0,t.goal-t.points));
                    if(info->price)ImGui::Text("上架后售价 %d 金币",info->price);
                    if(info->age)ImGui::Text("要求年龄至少 %d",info->age);
                    if(info->act)ImGui::Text("要求进度   幕 %d   章 %d   难度 %d",info->act,info->chapter,info->difficulty);
                }
                ImGui::EndTooltip();
            }
            int total=0;for(auto& [id,choices]:world.canGive)total+=std::count(choices.begin(),choices.end(),i);
            ImGui::TableNextColumn();ImGui::Text("%d",total);
            int available=int(std::count_if(candidates.begin(),candidates.end(),[&](auto& o){return o.npc==i;}));
            ImGui::TableNextColumn();
            ImGui::PushID(i);
            if(total>0){
                auto label=std::to_string(available)+"  查看";
                if(ImGui::Selectable(label.c_str()))ImGui::OpenPopup("##giveDetails");
#ifdef MK_PANEL_TEST
                if(i==3)frankDetail=ImVec2(ImGui::GetItemRectMin().x+7,ImGui::GetItemRectMin().y+5);
#endif
                if(ImGui::BeginPopup("##giveDetails")){
                    ImGui::Text("%s   可送 %d / %d",npcName(i),available,total);
                    if(!audit.pause.empty())ImGui::TextUnformatted(audit.pause.c_str());
                    else {
                        ImGui::TextDisabled("每只猫只列首个保留原因。");
                        if(ImGui::BeginChild("##giveCats",ImVec2(29*ImGui::GetFontSize(),12*ImGui::GetFontSize()),false)){
                            auto row=[](Id id,const char* why){
                                ImGui::Separator();
#ifdef MK_PANEL_TEST
                                detailWidth=ImGui::GetContentRegionAvail().x/ImGui::GetFontSize();
#endif
                                ImGui::TextWrapped("%s   ·   %s",mkName(id).c_str(),why);
                            };
                            for(auto& o:candidates)if(o.npc==i){
                                auto it=audit.allocation.assigned.find(o.cat);
                                if(it==audit.allocation.assigned.end())row(o.cat,"备选");
                                else if(it->second==i)row(o.cat,"本段匹配");
                                else row(o.cat,(std::string("另有安排   ")+npcName(it->second)).c_str());
                                showProof(o.cat);
                            }
                            for(auto& [id,why]:audit.excluded[i])row(id,why.c_str());
                        }
                        ImGui::EndChild();
                    }
                    ImGui::EndPopup();
                }
            }else ImGui::TextDisabled("0");
            ImGui::PopID();
            ImGui::TableNextColumn();
            auto& ids=audit.allocation.picks[i];
            ImGui::Text("%zu",ids.size());
            if(!ids.empty()&&ImGui::IsItemHovered()){
                ImGui::BeginTooltip();ImGui::PushTextWrapPos(ImGui::GetFontSize()*28);
                ImGui::TextWrapped("%s",mkTeam(ids).c_str());ImGui::PopTextWrapPos();ImGui::EndTooltip();
            }
        }
        ImGui::EndTable();
    }
    ImGui::TextWrapped("可送名单有 %d 只同时符合多位要求。去重后分配 %zu 只，仅比较当前资格。每送一只重算，名单可能变化。",
        audit.allocation.shared,audit.allocation.assigned.size());
    ImGui::BeginDisabled(d.armed||d.pending);
    if(ImGui::RadioButton(routingName(autoNpc),d.chosen==autoNpc))d.chosen=autoNpc;
    ImGui::SameLine();ImGui::Checkbox("连续三天（含今天）",&d.follow);
    if(d.follow){ImGui::SameLine();ImGui::Checkbox("首次达标即停",&d.stopAtReward);}
    else d.stopAtReward=false;
    ImGui::EndDisabled();
    ImGui::TextWrapped("优先扩房、基础信息与扩仓，满级奖励靠后。");
    auto pick=std::find_if(candidates.begin(),candidates.end(),[&](auto& o){return o.npc==d.chosen||d.chosen==autoNpc;});
    auto preview=audit.previewFor(d.chosen,d.follow);
    const Offer* next=pick!=candidates.end()?&*pick:preview;
    bool possible=next&&!d.slot.empty()&&d.slot==world.slot&&d.last<=s.game_day&&today.complete&&
        !mkReturns.failed&&watchError.empty()&&!mkJournal.failed&&!mkDeliveryBlocked&&!d.pending;
    if(mkReturns.failed)ImGui::TextWrapped("出征技能记录读写失败，暂不允许自动投送。");
    if(mkDeliveryBlocked||d.pending)ImGui::TextDisabled("等待投送核对。");
    else if(next){
        if(preview)ImGui::TextWrapped("%s   可提前授权，只有实际缺位时才会重选并投送。",audit.pause.c_str());
        ImGui::TextWrapped("%s   %s   →   %s",preview?"缺位预览，当前不送":"当前首选",mkName(next->cat).c_str(),npcName(next->npc));
        if(audit.split.count(next->cat)&&ImGui::TreeNode("查看分项备份和配偶")){
            showProof(next->cat);ImGui::TreePop();
        }
        if(!preview&&!audit.allocation.assignedTo(*next))
            ImGui::TextWrapped("指定投送覆盖了联合分配，请检查其他任务的候选。");
    }
    else if(d.chosen>=0&&d.chosen<6&&!permits(preferences,d.chosen,world.tasks[d.chosen]))
        ImGui::TextWrapped("当前接收人已排除，请更换接收人或选择按解锁进度匹配。");
    else ImGui::TextWrapped("%s",!audit.pause.empty()?audit.pause.c_str():world.canGive.empty()&&!world.denial.empty()?world.denial.c_str():"当前没有满足保护条件的富余猫。");
    if(!d.follow&&audit.previewFor(d.chosen,true)&&!d.armed&&d.last<=s.game_day&&!mkDeliveryBlocked)
        ImGui::TextWrapped("勾选连续三天可先看缺位预览，再决定是否提前授权。");
    ImGui::TextWrapped("关面板后按剩余住户逐只重选，当天不限只数。投送不可撤销。默认仅当前家园，连续模式回主菜单或换档停止。");
    if(d.armed&&d.follow)ImGui::Text("连续投送截至第 %d 天",d.startDay+2);
    if(d.armed){
        ImGui::BeginDisabled(d.pending);
        if(MKButton("停止自动投送"))d.stop("已停止后续投送");
        ImGui::EndDisabled();
    }
    else{
        ImGui::BeginDisabled(!possible);
        if(MKButton("设置自动投送"))ImGui::OpenPopup("永久投送确认");
        ImGui::EndDisabled();
        if(mkConfirmModal("永久投送确认",true)){
            ImGui::BeginChild("##giveReview",{0,-ImGui::GetFrameHeightWithSpacing()});
            if(ImGui::IsWindowAppearing())ImGui::SetScrollY(0);
            ImGui::PushTextWrapPos(0);
            ImGui::Text("投送规则   %s。可同日永久送出多只，每只送出后重算。",routingName(d.chosen));
            ImGui::Text("当前存档   %s   %s",d.slot.c_str(),d.rules.eldersOnly?"仅限已变老":"");
            if(d.follow)ImGui::Text("包含今天，至第 %d 天。每天重新筛选，无数量上限。",s.game_day+2);
            if(d.follow&&d.stopAtReward)ImGui::TextUnformatted("本次投送使任一任务达标后停止。");
            if(d.chosen==autoNpc)ImGui::Text("允许自动匹配   %s",MKRecipientNames().c_str());
            if(preferences.unlocksOnly)ImGui::TextUnformatted("跳过满级阶段。");
            if(d.rules.tightOnly)ImGui::TextWrapped("实际分房完成后，普通房不足以安置箱内成员和每对两只幼猫时才会投送。空位足够时等待，当天再次缺位也可能送出。等待不延长授权。");
            if(preview)ImGui::TextWrapped("当前空位足够。本次提前授权后，缺位时不再单独询问。");
            ImGui::TextWrapped("取消授权时已有的锁定或关注、改变指定目标，会停止后续自动投送。");
            ImGui::TextUnformatted("发送前按授权范围重新选择，实际送出的猫可能变化。");
            if(d.rules.retiredSkills)ImGui::TextUnformatted("警告   可能永久失去退休猫的独有技能。请先关注需要传承的技能。");
            if(d.rules.splitParts)ImGui::TextWrapped("警告   允许变异分散在不同猫身上，原有整套组合可能永久消失。分项保留不能同时豁免退休猫技能。");
            if(possible)ImGui::Text("%s %s → %s",preview?"缺位预览，当前不送":"目前首选",mkName(next->cat).c_str(),npcName(next->npc));
            if(possible)showProof(next->cat);
            if(possible&&profiles.count(next->cat))for(auto& [key,level]:profiles.at(next->cat).skills){
                if(key.rfind("P/",0)==0)ImGui::Text("%s   %s   等级 %d",MKTitle(key).c_str(),key.c_str(),level);
                else ImGui::Text("%s   %s",MKTitle(key).c_str(),key.c_str());
            }
            ImGui::PopTextWrapPos();
            ImGui::EndChild();
            if(MKButton("取消"))ImGui::CloseCurrentPopup();
            ImGui::SameLine();ImGui::BeginDisabled(!possible);
            if(MKButton("确认启用永久投送")){
                d.authorize(s);controller.stableSince=0;ImGui::CloseCurrentPopup();
            }
            ImGui::EndDisabled();ImGui::EndPopup();
        }
    }
    ImGui::SameLine();ImGui::TextWrapped("%s",d.note.c_str());
}
