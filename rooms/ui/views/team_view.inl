// Game input capture follows the top-level panel, even with an ImGui modal up.
ImVec2 mkModalOrigin,mkModalSize;
bool mkConfirmModal(const char* name,bool details=false){
    if(!ImGui::IsPopupOpen(name))return false;
    ImVec2 cap{std::max(80.f,mkModalSize.x-16),std::max(65.f,mkModalSize.y-16)};
    ImGui::SetNextWindowPos({mkModalOrigin.x+.5f*mkModalSize.x,mkModalOrigin.y+.5f*mkModalSize.y},
                            ImGuiCond_Always,{.5f,.5f});
    ImGuiWindowFlags flags=ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings;
    if(details){
        ImGui::SetNextWindowSize({std::min(cap.x,40*ImGui::GetFontSize()),std::min(cap.y,20*ImGui::GetTextLineHeightWithSpacing())});
        flags|=ImGuiWindowFlags_NoResize;
    }else{
        ImGui::SetNextWindowSizeConstraints({0,0},cap);
        flags|=ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_HorizontalScrollbar;
    }
    return ImGui::BeginPopupModal(name,nullptr,flags);
}
int mkSection=0;
char mkRosterQuery[96]{};
char mkDiaryQuery[96]{};
void MKQuest(){
    using namespace mewkit;
    auto& gear=world.gear;
    auto label=[](const std::string& key)->std::string{
        if(key.empty())return "不限任务物品";
        auto item=lookupItem(key);
        return item?std::string(item->title)+" · "+item->label:key;
    };
    ImGui::SetNextItemWidth(14*ImGui::GetFontSize());
    if(ImGui::BeginCombo("博士任务",label(preferences.quest).c_str())){
        auto next=preferences.quest;
        if(ImGui::Selectable("不限任务物品",next.empty()))next.clear();
        if(gear.quests)for(auto& key:gear.active){
            auto item=lookupItem(key);
            if(!item||!item->quest){ImGui::TextDisabled("%s",key.c_str());continue;}
            auto m=locateItem(gear,profiles,key);
            auto text=label(key)+" · "+(m.issue.empty()?m.area+" · "+m.source:m.issue)+"##"+key;
            if(ImGui::Selectable(text.c_str(),next==key))next=key;
        }
        ImGui::EndCombo();
        if(next!=preferences.quest){preferences.quest=next;MKSave();mkUpdate(true);}
    }
    auto number=[](int n){return n<0?std::string("?"):std::to_string(n);};
    ImGui::SameLine();ImGui::Text("空白项圈 %s   背包 %s   仓库 %s",number(gear.blanks).c_str(),
        number(gear.inventory?int(gear.backpack.size()):-1).c_str(),number(gear.inventory?int(gear.storage.size()):-1).c_str());
    auto& m=today.mission;
    if(world.defense())ImGui::TextDisabled("守家日跳过博士任务。");
    else if(!m.issue.empty())ImGui::TextWrapped("暂停补队 · %s  %s",m.issue.c_str(),m.holder?mkName(m.holder).c_str():"");
    else if(m.wearer)ImGui::TextWrapped("目的地 %s   奖励 %d 金币   %s · %s  %s",m.area.c_str(),m.reward,
        m.source.c_str(),mkName(m.wearer).c_str(),m.holder?"已佩戴":"请手动装备");
    else if(!gear.quests)ImGui::TextDisabled("未读到当前任务列表。");
}
void MKRoute(){
    using namespace mewkit;
    auto selected=route(preferences.chapter);
    ImGui::SetNextItemWidth(14*ImGui::GetFontSize());
    bool open=ImGui::BeginCombo("常规目的地",selected?selected->area:"通用配队");
#ifdef MK_PANEL_TEST
    if(!open)routeCombo=ImVec2(ImGui::GetItemRectMin().x+7,ImGui::GetItemRectMin().y+5);
#endif
    if(open){
        int next=preferences.chapter;
        if(ImGui::Selectable("通用配队",!next))next=0;
        for(auto& e:encounters)if(e.chapter){
            auto label=std::string(e.area)+" · "+coverage(e.emphasis)+"##"+e.key;
            if(ImGui::Selectable(label.c_str(),next==e.chapter))next=e.chapter;
#ifdef MK_PANEL_TEST
            if(e.chapter==5)routeCaves=ImVec2(ImGui::GetItemRectMin().x+7,ImGui::GetItemRectMin().y+5);
#endif
        }
        ImGui::EndCombo();
        if(next!=preferences.chapter){preferences.chapter=next;MKSave();mkUpdate(true);}
    }
    ImGui::SameLine();
    ImGui::TextDisabled("%s",world.defense()?"今日按守家首领备队":today.mission.selected?
        "博士任务优先，任务异常时暂停补队":"按档保存，仅影响队伍评分");
    auto explain=[](const Encounter& e,const Formation& team,const char* kind){
        int gap=e.emphasis&~team.mask;
        auto missing=gap?"   缺 "+coverage(gap):std::string();
        ImGui::TextWrapped("%s · %s   侧重 %s   适配 +%d%s",kind,e.area,coverage(e.emphasis).c_str(),
            matchupBonus(team.mask,e.emphasis),missing.c_str());
        if(ImGui::IsItemHovered()){
            ImGui::BeginTooltip();
            ImGui::Text("首领配置   %s",e.bosses);
            ImGui::Text("可能出现   %s",e.reasons);
            ImGui::TextUnformatted("按各布局共同需要的能力加分，每类最多 +3。\n控制用于应对增援，不假设首领可控。");
            ImGui::EndTooltip();
        }
    };
    if(today.destination)explain(*today.destination,today.squad,world.defense()?"今日":"出征");
    else if(world.defense())ImGui::TextDisabled("未识别守家首领，使用通用配队。");
    if(!world.defense()&&today.defenseBoss){
        if(today.tomorrow.checked)explain(*today.defenseBoss,today.tomorrow.squad,"明日试排");
        else explain(*today.defenseBoss,today.defenders,"退休后备");
    }
}
void MKDefenseOutlook(bool details){
    auto& d=today.tomorrow;
    if(!d.due)return;
    if(!d.checked){ImGui::TextWrapped("明日守家试排暂停   %s",d.reason.c_str());return;}
    ImGui::TextWrapped("明日守家试排   %zu / 4   退休 %d 只   %s",d.team.size(),d.retired,mkTeam(d.team).c_str());
    if(!d.provisional.empty()){
        ImGui::TextWrapped("未退休，资格待确认   %s",mkTeam(d.provisional).c_str());
        ImGui::TextWrapped("只用退休猫可排 %zu / 4   %s",d.veterans.size(),mkTeam(d.veterans).c_str());
    }
    if(d.swapped)ImGui::TextWrapped("调整今日出征队后，守家试排从 %d 席增至 %zu 席。",d.original,d.team.size());
    if(!details)return;
    ImGui::TextWrapped("%s按现有年龄、履历和房效估算，不计返家增援。当天仍由游戏确认入箱资格。",
        d.staged?"假定今日建议队已出发。":"排除已入箱和已保留的队员。");
    if(d.trials)ImGui::TextWrapped("复查了 %d 种出征排除方案，保留手选成员。",d.trials);
    if(!d.reason.empty())ImGui::TextWrapped("%s",d.reason.c_str());
}
void MKBoxProjection(bool details){
    auto& b=mkAfter;
    if(!today.homeSupport.empty())ImGui::TextWrapped("为保留独立繁育房，调整后留家   %s",mkTeam(today.homeSupport).c_str());
    if(!b.issue.empty()){ImGui::TextWrapped("暂缓入箱   %s",b.issue.c_str());return;}
    if(!b.added)return;
    const char* state=!b.safe?"无安全分房方案":b.hungry?"粮食不足，暂停分房":b.relief?"分散拥挤":
        !b.secondary.empty()?"双房繁育":!b.primary.empty()?"单房繁育":"保留现状";
    ImGui::TextWrapped("入箱后预演   补 %d 席，留家 %d 只   %s   预计再搬 %d 只%s",
        b.added,b.residents,state,b.shifts,b.changed?"   方案有变化":"");
    if(!details)return;
    if(!b.primary.empty())ImGui::TextWrapped("主房   %s   %s × %s",mkDest(b.primary).c_str(),
        mkName(b.main.a).c_str(),mkName(b.main.b).c_str());
    if(!b.secondary.empty())ImGui::TextWrapped("副房   %s   %s × %s",mkDest(b.secondary).c_str(),
        mkName(b.backup.a).c_str(),mkName(b.backup.b).c_str());
    if(b.gap)ImGui::TextWrapped("副房试排还缺 %d 个预留位置。",b.gap);
    if(!b.reason.empty())ImGui::TextWrapped("%s",b.reason.c_str());
    ImGui::TextWrapped("普通房空位 %d，预留 %d 只返家后结余 %+d。每组再留两只幼猫的位置还缺 %d 个。",
        b.beds.spare,b.beds.returning,b.beds.spare-b.beds.returning,b.beds.shortfall());
    if(!b.moves.empty()&&ImGui::TreeNode("查看入箱后预计搬动名单")){
        for(auto& [id,dest]:b.moves)ImGui::TextWrapped("%s → %s",mkName(id).c_str(),mkDest(dest).c_str());
        ImGui::TreePop();
    }
    ImGui::TextDisabled("预演不执行移动。入箱后按真实房间效果重新规划。");
}
void MKTraining(bool compact){
    using namespace mewkit;
    using namespace mewkit::training;
    if(!skill(preferences.focus)||mkDate.paused())return;
    auto tasks=mewkit::training::plan(g_snapshot,profiles,world,today,preferences,mkSkillRecord);
    int next=0;
    for(auto& t:tasks){
        if(compact&&t.stage==Stage::Owned)continue;
        std::string info=MKTitle(t.goal)+"   ";
        auto label=[](const std::string& role)->std::string{return classes().at(role).label;};
        if(t.stage==Stage::Owned){
            info+="在房 "+std::to_string(t.residents)+"   已入箱 "+std::to_string(t.boxed);
        }else{
            if(t.upgrade)info+="基础主动 "+MKTitle(t.source)+"   ";
            if(t.stage==Stage::Class){
                info+=label(t.role)+"尚未开放";
                if(t.destination)info+=std::string("，完成")+t.destination->area+"后留意职业事件";
            }else if(t.stage==Stage::Unlock||t.stage==Stage::Verify){
                info+=t.stage==Stage::Unlock?"待解锁   ":"解锁条件   ";
                info+=label(t.role)+"完成"+(t.destination?t.destination->area:"待核实章节");
                if(t.pool!=t.role)info+="   解锁后看"+label(t.pool)+"技能池";
            }else if(t.stage==Stage::Learn){
                info+=std::string(*pools().at(t.source).chapter?"磁盘已解锁   ":"")+label(t.pool)+"技能池";
                if(t.upgrade)info+=t.hasBase?"   已有基础主动，留意升级":"   先学基础主动再升级";
            }
            if(t.learner)info+="   建议 "+mkName(t.learner)+" 选"+label(t.role);
            if(!t.issue.empty())info+="   "+t.issue;
        }
        ImGui::TextWrapped("目标技能   %s",info.c_str());
        if(!compact&&(t.stage==Stage::Class||t.stage==Stage::Unlock)&&t.destination&&
           t.destination->chapter!=preferences.chapter&&!today.mission.selected&&world.defenseKnown&&!world.defense()){
            ImGui::PushID(t.goal.c_str());
            ImGui::BeginDisabled(slotName.empty()||!watchError.empty()||mk.running||!mk.plans.empty()||
                                 mkOriginCard.preparing||!mk.selected.empty());
            if(MKButton((std::string("按")+t.destination->area+"备队").c_str()))next=t.destination->chapter;
            ImGui::EndDisabled();ImGui::PopID();
        }
    }
    if(!compact&&!tasks.empty()){
        ImGui::TextWrapped("只从推荐的四只里选人。按章节备队会保存常规目的地并重算，不会换项圈或出发。技能出现和传给幼猫需另行确认。");
        if(next){preferences.chapter=next;controller.stableSince=0;MKSave();mkUpdate(true);}
    }
}
void MKFormation(){
    using namespace mewkit;
    auto& a=today;auto& w=world;
    if(graduateGoal(preferences,watch.goals)){
        ImGui::BeginDisabled(slotName.empty()||!watchError.empty()||mk.running);
        if(ImGui::Checkbox("普通出征优先带一只毕业猫",&preferences.fieldGraduate)){
            if(!preferences.fieldGraduate)preferences.balanceLines=false;
            controller.stableSince=0;MKSave();mkUpdate(true);
        }
#ifdef MK_PANEL_TEST
        fieldCheck=ImGui::GetItemRectMin();
#endif
        ImGui::EndDisabled();
        std::string goal=MKTitle(preferences.focus);
        if(!preferences.mateSkill.empty())goal+=" + "+MKTitle(preferences.mateSkill);
        ImGui::SameLine();ImGui::TextWrapped("全 7 + %s。开启后影响自动备队，可能降低队伍评分。",goal.c_str());
        if(preferences.fieldGraduate){
            ImGui::BeginDisabled(slotName.empty()||!watchError.empty()||mk.running);
            if(ImGui::Checkbox("优先降低两组中较高的近交系数",&preferences.balanceLines)){
                controller.stableSince=0;MKSave();mkUpdate(true);
            }
#ifdef MK_PANEL_TEST
            balanceCheck=ImGui::GetItemRectMin();
#endif
            ImGui::EndDisabled();
            ImGui::SameLine();ImGui::TextDisabled("只影响新备队，可能提高平均值。");
            ImGui::TextWrapped("%s",a.graduateNote.c_str());
            if(a.graduate){
                auto& p=a.graduateKeep;
                ImGui::Text("%s   %s",a.graduateBoxed?"已入箱":"优先出征",mkName(a.graduate).c_str());
                if(!a.graduateBoxed){ImGui::SameLine();ImGui::Text("与原建议分差 %+d",a.graduateDelta);}
                if(p[0]){
                    auto& f=a.graduateF;
                    ImGui::TextWrapped("备用配对   %s × %s   %.2f%%   /   %s × %s   %.2f%%   平均 %.2f%%",
                        mkName(p[0]).c_str(),mkName(p[1]).c_str(),100*f[0],mkName(p[2]).c_str(),mkName(p[3]).c_str(),100*f[1],50*(f[0]+f[1]));
                    ImGui::TextWrapped("以上为预计子代近交系数。%s实际分房见今日安排。",
                        a.sourceKin>0?"两只携带者有共同血缘。":a.sourceKin<0?"两只携带者的亲缘未核实。":"");
                    if(a.otherGraduate){
                        auto& other=a.alternativeF;
                        ImGui::TextWrapped("改用%s可带 %s   最高 %.2f%%   平均 %.2f%%   队伍分差 %+d",
                            preferences.balanceLines?"战力优先":"低近交优先",mkName(a.otherGraduate).c_str(),
                            100*std::max(other[0],other[1]),50*(other[0]+other[1]),a.alternativeDelta);
                    }
                }
            }
        }
    }else ImGui::TextDisabled("在今日安排指定一个技能或组合后，可选择优先带毕业猫出征。");
    if(mkDefenseSwitch())ImGui::TextWrapped("已核对同日返家记录。守家队可另补一次，今天带回新技能的猫会留家。");
    if(!w.defenseKnown)ImGui::TextWrapped("守家状态未知，停止自动备队。");
    if(!a.complete)ImGui::TextWrapped("部分住户资料缺失，停止自动备队。");
    if(!a.departureNote.empty())ImGui::TextWrapped("%s",a.departureNote.c_str());
    ImGui::TextWrapped("%s   %zu / %d   个人合计 %d   互补加分 %d   %s",w.defense()?"今日守家":"出征建议",
        a.team.size(),a.teamLimit(preferences),a.squad.power,coverageBonus(a.squad.mask),coverage(a.squad.mask).c_str());
    if(!w.defense())ImGui::TextWrapped("退休后备   %zu / 4   %s",a.guard.size(),coverage(a.defenders.mask).c_str());
    MKDefenseOutlook(true);
    if(a.complete&&w.defenseKnown&&int(a.team.size())<a.teamLimit(preferences)&&a.mission.issue.empty()){
        int held=0,rare=0;
        for(auto id:w.canBox)if(a.cats.count(id)){
            auto& v=a.cats.at(id);
            if(v.reserve&&std::find(a.team.begin(),a.team.end(),id)==a.team.end())++held;
            if(v.role=="留家补缺"||v.role=="唯一单项 7"||v.role=="单项 7 关键配对")++rare;
        }
        ImGui::TextWrapped("还缺 %d 席，暂不自动装箱。游戏允许入箱 %zu 只，其中留家保护 %d 只，单项保种 %d 只。",
            a.teamLimit(preferences)-int(a.team.size()),w.canBox.size(),held,rare);
    }
    if(a.complete){
        auto& n=a.retained;
        ImGui::TextWrapped("按此队出发，留家未锁定的可育单项 7   力 %d   敏 %d   体 %d   智 %d   速 %d   魅 %d   运 %d",
            n[0],n[1],n[2],n[3],n[4],n[5],n[6]);
    }
    ImGui::TextWrapped("每种已知效果只计一次。回复 +5，控制 +4，防护 +3，远程 +3，近战 +2。已入箱成员固定。");
    MKBoxProjection(true);
    MKQuest();
    MKRoute();
    MKTraining(false);
    ImGui::TextWrapped("按实战属性计分。职业参考按已有项圈或已解锁职业估算。悬停姓名看装备，不自动换装。");
    if(ImGui::BeginTable("##lineup",5,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_ScrollY,
                         {0,std::max(ImGui::GetFontSize()*6,ImGui::GetContentRegionAvail().y-ImGui::GetFontSize())})){
        ImGui::TableSetupScrollFreeze(0,1);
        const char* cols[]={"安排","猫咪","战力分","职业参考","已识别效果"};
        float widths[]={7,12,4,6,15};
        for(int i=0;i<5;++i)ImGui::TableSetupColumn(cols[i],ImGuiTableColumnFlags_WidthStretch,widths[i]);
        ImGui::TableHeadersRow();
        auto row=[&](Id id,bool alt){
            if(!a.cats.count(id))return;
            auto& v=a.cats.at(id);
            ImGui::TableNextRow();ImGui::TableNextColumn();ImGui::TextUnformatted(alt?"可替补":v.role.c_str());
            ImGui::TableNextColumn();ImGui::TextUnformatted(mkName(id).c_str());
            if(ImGui::IsItemHovered()&&profiles.count(id)){
                ImGui::BeginTooltip();
                for(auto& [k,lv]:profiles.at(id).skills)ImGui::Text("%s   %s",MKTitle(k).c_str(),k.c_str());
                ImGui::Text("伤势 %d",profiles.at(id).injuries);
                auto& g=profiles.at(id);
                if(!g.gearKnown)ImGui::TextDisabled("装备读取不全");
                for(auto& key:g.worn){
                    auto item=lookupItem(key);
                    ImGui::Text("%s   %s",item?item->label:"?",item?item->title:key.c_str());
                }
                ImGui::EndTooltip();
            }
            ImGui::TableNextColumn();ImGui::Text("%d",v.power);
            ImGui::TableNextColumn();ImGui::TextUnformatted(v.combat.specialty.c_str());
            ImGui::TableNextColumn();ImGui::TextWrapped("%s",coverage(v.combat.mask).c_str());
        };
        for(auto id:a.team)row(id,false);
        for(auto id:a.guard)row(id,false);
        for(auto id:a.tomorrow.team)if(std::find(a.guard.begin(),a.guard.end(),id)==a.guard.end())row(id,false);
        std::vector<Id> candidates;
        for(auto id:w.canBox)if(a.cats.count(id)&&!a.cats.at(id).reserve)candidates.push_back(id);
        std::stable_sort(candidates.begin(),candidates.end(),[&](Id x,Id y){return a.cats.at(x).power>a.cats.at(y).power;});
        for(auto id:candidates)row(id,true);
        ImGui::EndTable();
    }
}
