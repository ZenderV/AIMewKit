namespace {
// Presets use the same exact IDs and eligibility rules as custom goals.
struct MKBuildGoal {
    const char *label,*passive,*active,*tip;
};
constexpr MKBuildGoal mkBuildGoals[]={
    {"通用行动","P/GOOFBALL","","小丑被动。每轮开始额外行动一次，升级后两次。可配不同主动。"},
    {"通用幸运","P/SUPERLUCK","","小丑被动。幸运加 21，升级后加 77。可另留一条活宝血线。"},
    {"近战突入","P/GOOFBALL","A/FISTOFFATE","命运之拳传送到随机敌人旁自动攻击。升级后的连续攻击要求不同目标。"},
    {"法术成长","P/GOOFBALL","A/LIGHTNINGSURGE","闪电涌动随回合增强。额外回合的具体结算以战斗为准。"},
    {"随机增益","P/SUPERLUCK","A/POWERUP","小丑主动耗尽魔能换随机增益。不要选成灵能士同名被动。"},
    {"搜集资源","P/SUPERLUCK","A/LOOTCORPSE","搜刮尸体获得资源。需要尸体的队伍要留意消耗。"},
    {"灵能士群攻","P/OMNISCIENCE","A/VENOMBARRAGE","毒钉如雨攻击视线内的敌人，全知解除视线限制。也可以先遗传主动，出征再找全知。"},
    {"猎手普攻","P/SOOTHINGSONG","","德鲁伊被动扩大基础行动区域。猎手可搭配制作箭矢换奖励攻击。"},
    {"德鲁伊辅助","P/PURIFIER","","牧师被动让普通攻击移除友方减益。结合德鲁伊的范围普攻。"},
    {"德鲁伊召唤","P/LEECHMOTHER","","死灵法师被动让普通攻击生成水蛭。召唤过多可能堵路。"},
    {"坦克移动","P/RUNNINGJAB","","武僧被动。移动结束时范围内有敌人就普攻。高机动近战也可以尝试。"}
};
MKBuildGoal mkBuildVersion(MKBuildGoal goal,bool plus){
    if(plus&&*goal.active){
        if(auto key=mewkit::upgradedActive(goal.active))goal.active=key;
    }
    return goal;
}
struct MKBuildCount {
    int active=0,upgraded=0,passive=0,unknown=0;
    std::vector<MKId> both,full,fertile;
};
MKBuildCount mkBuildCount(const MKBuildGoal& goal,const roomcats::RoomSnapshot& s,const mewkit::Profiles& all){
    MKBuildCount result;
    auto plus=mewkit::upgradedActive(goal.active);
    for(auto& c:s.cats){
        if(!mewkit::home(c.location_key))continue;
        auto it=all.find(c.id);
        if(it==all.end()||!it->second.complete){++result.unknown;continue;}
        auto& g=it->second;
        if(g.dead)continue;
        if(!c.active||c.record_only||!c.component||!c.details.valid){++result.unknown;continue;}
        bool passive=g.skills.count(goal.passive),active=*goal.active&&g.skills.count(goal.active);
        result.passive+=passive;result.active+=active;
        if(plus&&g.skills.count(plus))++result.upgraded;
        if(!passive||(*goal.active&&!active))continue;
        result.both.push_back(c.id);
        if(mewkit::genetic7(c)!=7)continue;
        result.full.push_back(c.id);
        if(mewkit::eligible(c,g))result.fertile.push_back(c.id);
    }
    return result;
}
// Only report observations. A parent carrying a skill does not prove how
// the newborn acquired it. Do not infer a birth from adult skill slots.
struct MKRouteHistory {
    std::vector<MKId> newborn,retained,returned,upgraded,unknown;
};
MKRouteHistory mkRouteHistory(const MKBuildGoal& goal,const MKBuildCount& count,
        const roomcats::RoomSnapshot& s,const mewkit::Profiles& all,
        const mewkit::nights::Book& book,const mewkit::ReturnBook& returns,const std::string& slot,bool trial){
    using namespace mewkit;
    MKRouteHistory out;
    const auto& days=book.days;
    bool live=s.valid&&s.in_house&&!s.suspended&&same_day::valid(slot);
    bool logged=live&&!book.failed&&book.slot==slot&&days.size()>=2&&days.back().last.day==s.game_day;
    auto has=[&](const auto& keys){return keys.count(goal.passive)&&(!*goal.active||keys.count(goal.active));};
    for(auto id:count.full){
        auto c=findCat(s,id);
        auto it=all.find(id);
        if(!live||!c||!c->parents.valid||it==all.end()||!it->second.seed||it->second.seed==UINT64_MAX){
            out.unknown.push_back(id);continue;
        }
        auto& g=it->second;
        auto added=[&](const char* k){return *k&&g.gains.count(k)&&g.gains.at(k)==-1;};
        // A rank increase alone does not complete a missing skill pair.
        bool learned=added(goal.passive)||added(goal.active);
        bool ranked=*goal.active&&g.gains.count(goal.active)&&g.gains.at(goal.active)==-2;
        if(learned||ranked){
            auto e=returns.before.find(id);
            if(!returns.failed&&returns.slot==slot&&e!=returns.before.end()&&e->second.seed==g.seed&&
               e->second.parents==c->parents.ids&&e->second.reported==s.game_day&&!has(e->second.skills)){
                if(learned)out.returned.push_back(id);
                else out.upgraded.push_back(id);
            }
            else out.unknown.push_back(id);
            continue;
        }
        auto sameCat=[&](const nights::Frame& f){
            auto row=f.cats.find(id);
            return f.trial==trial&&row!=f.cats.end()&&row->second.seed==g.seed&&
                row->second.parents==c->parents.ids&&row->second.full;
        };
        bool seen=false;
        if(logged)for(size_t i=days.size()-1;i>0;--i){
            auto& prev=days[i-1].last;auto& morning=days[i].first;
            if(!sameCat(morning)||!sameCat(days[i].last)||prev.trial!=trial||
               prev.day+1!=morning.day)break;
            if(prev.cats.count(id))continue;
            auto& row=morning.cats.at(id);auto p=row.parents;
            if(!row.young||!home(row.room)||!has(row.hits)||!p[0]||!p[1]||
               p[0]>=id||p[1]>=id||!prev.together(p)||!prev.consistent(morning))break;
            auto fromParent=[&](const char* k){
                return !*k||prev.cats.at(p[0]).hits.count(k)||prev.cats.at(p[1]).hits.count(k);
            };
            if(!fromParent(goal.active)||!fromParent(goal.passive))break;
            seen=true;out.newborn.push_back(id);
            if(i+1<days.size()){
                auto& next=days[i+1].first;
                auto& later=next.cats.at(id);
                if(morning.consistent(next)&&home(later.room)&&has(later.hits))out.retained.push_back(id);
            }
            break;
        }
        if(!seen)out.unknown.push_back(id);
    }
    return out;
}
void MKGraduation(){
    static int selected=0;
    if(MKButton("返回繁育目标")){mkPage=1;return;}
    ImGui::SameLine();if(MKButton(mkShowUpgrade?"查看基础主动":"查看升级主动"))mkShowUpgrade=!mkShowUpgrade;
    ImGui::SameLine();ImGui::TextUnformatted(mkShowUpgrade?"毕业路线   /   升级主动":"毕业路线   /   基础主动");
    ImGui::TextWrapped("全 7 指七项遗传值。同猫要求全部指定技能在一只猫身上。可育仅检查个体条件，不保证有配偶。");
    auto& s=g_snapshot;
    float em=ImGui::GetFontSize();
    if(ImGui::BeginTable("##buildGoals",6,ImGuiTableFlags_RowBg|ImGuiTableFlags_ScrollY|ImGuiTableFlags_BordersInnerH,
                         {0,std::max(6*em,ImGui::GetContentRegionAvail().y*.54f)})){
        ImGui::TableSetupScrollFreeze(0,1);
        for(auto title:{"路线","被动","主动","同猫","全 7 同猫","其中可育"})ImGui::TableSetupColumn(title);
        ImGui::TableHeadersRow();
        int i=0;
        for(auto& route:mkBuildGoals){
            auto goal=mkBuildVersion(route,mkShowUpgrade);
            auto count=mkBuildCount(goal,s,profiles);
            ImGui::TableNextRow();ImGui::TableNextColumn();
            if(ImGui::Selectable(goal.label,selected==i,ImGuiSelectableFlags_SpanAllColumns))selected=i;
#ifdef MK_PANEL_TEST
            if(i==2)buildRoute=ImGui::GetItemRectMin();
#endif
            ImGui::TableNextColumn();ImGui::TextUnformatted(MKTitle(goal.passive).c_str());
            ImGui::TableNextColumn();
            if(*goal.active)ImGui::Text("%s%s",MKTitle(route.active).c_str(),mkShowUpgrade?" +":"");
            else ImGui::TextUnformatted("不限");
            for(auto n:{count.both.size(),count.full.size(),count.fertile.size()}){
                ImGui::TableNextColumn();ImGui::Text("%zu",n);
            }
            ++i;
        }
        ImGui::EndTable();
    }
    auto& route=mkBuildGoals[selected];
    auto goal=mkBuildVersion(route,mkShowUpgrade);auto count=mkBuildCount(goal,s,profiles);
    if(ImGui::BeginChild("##buildDetails",{0,0},false)){
        if(mkShowUpgrade&&*goal.active)
            ImGui::TextWrapped("%s   升级主动 %s。基础版另计。只切换查看不会改变选种目标。",goal.label,goal.active);
        else ImGui::TextWrapped("%s   %s",goal.label,goal.tip);
        if(selected<6)ImGui::TextWrapped("小丑通过墓园解锁活宝和超幸运。解锁后还要获得技能。");
        if(count.unknown)ImGui::TextWrapped("资料未读全的住户有 %d 只，未计入。",count.unknown);
        ImGui::TextWrapped("关注只会追加对应编号，任何单项的携带者都会受到保护，可能减少出征人选。不会指定配对或改变当前优先目标。");
        if(!watchError.empty())ImGui::TextWrapped("%s",watchError.c_str());
        if(*goal.active){
            bool on=preferences.focus==goal.passive&&preferences.mateSkill==goal.active;
            ImGui::BeginDisabled(on||!catalog.count(goal.passive)||!catalog.count(goal.active)||
                slotName.empty()||profileDb!=s.cat_database||!watchError.empty());
            if(MKButton(on?"已设为选种组合":"设为选种组合")){
                watch.goals.insert(goal.passive);watch.goals.insert(goal.active);
                preferences.focus=goal.passive;preferences.mateSkill=goal.active;
                preferences.resetSkillPolicy();
                MKSave();MKRefresh(s);controller.stableSince=0;mkUpdate(true);
            }
            ImGui::EndDisabled();
            ImGui::SameLine();ImGui::TextWrapped("同时关注两项并改变选种优先级。可在「今日托管」解除。");
        }else{
            bool on=preferences.focus==goal.passive&&preferences.mateSkill.empty()&&preferences.skillFallback;
            ImGui::BeginDisabled(on||!catalog.count(goal.passive)||slotName.empty()||profileDb!=s.cat_database||!watchError.empty());
            if(MKButton(on?"已优先此被动":"优先此被动")){
                watch.goals.insert(goal.passive);preferences.focus=goal.passive;preferences.mateSkill.clear();
                preferences.resetSkillPolicy();preferences.skillFallback=true;
                MKSave();MKRefresh(s);controller.stableSince=0;mkUpdate(true);
            }
            ImGui::EndDisabled();
            ImGui::SameLine();ImGui::TextWrapped("关注并优先繁育这项被动。暂无可配亲本时先养全 7，暂停投送。");
        }
        auto track=[&](std::string key,int n,const char* kind){
            ImGui::PushID(key.c_str());
            bool on=watch.goals.count(key)>0;
            ImGui::BeginDisabled(on||!catalog.count(key)||slotName.empty()||profileDb!=s.cat_database||!watchError.empty());
            if(MKButton(on?"已关注":"加入关注")){
                watch.goals.insert(key);MKSave();MKRefresh(s);controller.stableSince=0;
            }
            ImGui::EndDisabled();
            ImGui::SameLine();ImGui::TextWrapped("%s   %s   %s   %d 只",kind,MKTitle(key).c_str(),key.c_str(),n);
            ImGui::PopID();
        };
        track(goal.passive,count.passive,"被动");
        if(*goal.active){
            track(goal.active,count.active,mkShowUpgrade?"升级主动":"基础主动");
            if(!mkShowUpgrade&&count.upgraded)ImGui::TextWrapped("另有 %d 只带升级主动。点击上方「查看升级主动」可查看名单并单独设为目标。",count.upgraded);
            if(count.passive&&count.active&&count.both.empty())ImGui::TextWrapped("两种技能分散在不同猫身上，尚未集齐。");
        }
        auto names=[&](const char* title,const std::vector<MKId>& ids){
            if(!ids.empty())ImGui::TextWrapped("%s   %s",title,mkTeam(ids).c_str());
        };
        if(!count.full.empty()){
            bool trial=mkOriginCard.trial();
            auto evidence=mkRouteHistory(goal,count,s,profiles,mkNights,mkReturns,profileDb==s.cat_database?slotName:"",trial);
            ImGui::Separator();
            ImGui::TextWrapped("全 7 同猫 %zu 只%s   幼猫首次记录已齐 %zu 只，其中次晨仍齐 %zu 只。今日返家补齐 %zu 只。",
                count.full.size(),trial?"（来猫试验）":"",evidence.newborn.size(),evidence.retained.size(),evidence.returned.size());
            names("幼猫首次记录已齐",evidence.newborn);names("其中次晨仍齐",evidence.retained);
            names("今日返家补齐",evidence.returned);names("今日主动升级后集齐",evidence.upgraded);names("来源待核",evidence.unknown);
            ImGui::TextWrapped("按近 30 晚已关注的技能核对，要求前夜双亲同房且合计有全部目标。缺记录时不推断来源。返家只计当天新增技能，升级另算。");
        }
        names("可育全 7",count.fertile);names("全 7 同猫",count.full);names("全部同猫",count.both);
    }
    ImGui::EndChild();
}
}
