void MKToday(){
    auto& s=g_snapshot;auto& a=today;auto& w=world;auto& ctl=controller;
    const float em=ImGui::GetFontSize();
    if(MKButton("返回分房")){mkPage=0;return;}
    ImGui::SameLine();ImGui::Text("第 %d 天   %s   /   %s   /   %d 房   %d 住户",
        s.game_day,slotName.empty()?"临时":slotName.c_str(),a.stage.c_str(),int(w.rooms.size()),a.housed);
    if(w.resources){ImGui::SameLine();ImGui::Text("食物 %d / %d   金币 %d",w.food,w.limit,w.gold);}
    ImGui::Separator();
    if(ImGui::RadioButton("今日安排",mkSection==0))mkSection=0;
    ImGui::SameLine();if(ImGui::RadioButton("名单与锁定",mkSection==1))mkSection=1;
    ImGui::SameLine();if(ImGui::RadioButton("队伍",mkSection==3))mkSection=3;
    ImGui::SameLine();if(ImGui::RadioButton("布置",mkSection==4))mkSection=4;
    ImGui::SameLine();if(ImGui::RadioButton("记录",mkSection==2))mkSection=2;
#ifdef MK_PLAYER
#include "player_version.hpp"
    ImGui::TextWrapped("玩家版 v" MK_PLAYER_VERSION "   %s",mewkit::playerStage(a,preferences).c_str());
    ImGui::TextWrapped("锁定的活猫仍可调房和繁育，禁止自动送走或入箱。");
    if(w.resources&&w.food<a.housed)ImGui::TextWrapped("%s",mewkit::playerObstacle(a,w).c_str());
    ImGui::SetNextItemWidth(150);
    if(ImGui::InputInt("最低留猫（0 关闭）",&preferences.minRoster)){
        preferences.minRoster=std::clamp(preferences.minRoster,0,64);MKSave();ctl.updated=0;
    }
    if(ImGui::Checkbox("缺人时询问是否借用亲本",&preferences.allowBorrow)){MKSave();ctl.updated=0;}
    ImGui::SameLine();
    if(ImGui::Checkbox("自动摆家具",&preferences.furnish)){MKSave();ctl.updated=0;}
    ImGui::TextWrapped("清便和处理遗体后，先接新猫入屋。开启自动摆家具后，再按房间用途取用、移动或收起家具。");
    ImGui::TextWrapped("一键布置先清便，遗体自动交给风琴师（包括生前上锁的猫），未解锁时丢弃。下方确认只针对活猫。");
    if(ImGui::Checkbox("投送前逐只确认",&preferences.confirmGive)){MKSave();ctl.updated=0;}
    if(!preferences.confirmGive)ImGui::TextWrapped("已关闭确认。一键布置将直接永久投送富余猫，含幼猫。");
    else ImGui::TextWrapped("送猫前自动打开猫咪面板，逐只询问。出征按入箱前数量判断，低于下限时需确认。");
    ImGui::SetNextItemWidth(110);
    if(ImGui::Combo("额外留猫",&preferences.pureExtra,"+0\0+1\0+2\0+3\0+4\0")){
        MKSave();ctl.updated=0;
    }
    ImGui::SameLine();ImGui::Text("已锁定 %zu 只",preferences.locked.size());
#else
    ImGui::SameLine();if(MKButton(delivery.armed?"NPC 投送 · 开":"NPC 任务")){mkPage=4;mkUpdate(true);return;}
    ImGui::SameLine();if(MKButton("暂停托管")){
        ctl.pause("已暂停");mewkit::clean::state.automatic=false;mewkit::clean::state.once=false;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(slotName.empty()||ctl.owner!=profileDb||!a.complete||!w.effects||
        !mk.selected.empty()||!mk.plans.empty()||mewkit::clean::state.failed);
    if(MKButton("基础托管"))ImGui::OpenPopup("本档基础托管");
    if(mkConfirmModal("本档基础托管")){
        ImGui::TextUnformatted("按本档启用自动备队、分房和清理便便，关闭面板后生效。\n保留已有锁定和出征箱成员。出发与过夜仍由你决定。\n不会开启接纳、永久投送或变异探索，已开启的选项保持原样。");
        if(MKButton("取消"))ImGui::CloseCurrentPopup();
        ImGui::SameLine();
        if(MKButton("启用三项")){
            ctl.rooms=ctl.team=preferences.autoClean=true;
            ctl.stableSince=0;ctl.save();mkSyncClean(s);
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(!ctl.rooms||mkRemains.id||slotName.empty()||ctl.owner!=profileDb||!watchError.empty());
    if(ImGui::Checkbox("优先冲全 7，多房繁殖，允许近亲配对",&preferences.rush)){
        ctl.stableSince=0;ctl.save();
    }
#ifdef MK_BETA_PURE
    if(mewkit::branch_policy::enabled(preferences)){
        ImGui::TextUnformatted("猫口策略");
        ImGui::SameLine();
        bool lean=ImGui::RadioButton("Pure 省粮",!preferences.comfortMax);
        ImGui::SameLine();
        bool expand=ImGui::RadioButton("舒适度满养",preferences.comfortMax);
        if((lean&&preferences.comfortMax)||(expand&&!preferences.comfortMax)){
            preferences.comfortMax=expand;
            ctl.stableSince=0;ctl.save();
        }else if(a.pure){
            ImGui::Text("在家 %d    基础预算 %d    计划保留 %d（含后备）",a.housed,a.pureBudget,int(a.pureKeep.size()));
        }else ImGui::TextWrapped("当前未生成分房方案，猫口预算待重算。");
        ImGui::TextWrapped(preferences.comfortMax?
            "按安全房间的舒适度和口粮留猫，不预留幼猫位。次晨可能超员，切回 Pure 前请先锁定自留猫。":
            "先选亲本和留种后备，再给出征猫留位。幼猫位和归队位优先。");
        if(!preferences.comfortMax){
            ImGui::SetNextItemWidth(160);
            bool changed=ImGui::Combo("全屋额外留猫",&preferences.pureExtra,"+0\0+1\0+2\0+3\0+4\0");
            int count=preferences.pureParty-1;
            ImGui::SetNextItemWidth(160);
            if(ImGui::Combo("建议出征人数",&count,"1\0" "2\0" "3\0" "4\0")){
                preferences.pureParty=count+1;changed=true;
            }
            if(changed){ctl.stableSince=0;ctl.save();}
            if(ctl.team)ImGui::TextWrapped("请关闭旧版自动备队，Pure 才会按所选人数推荐。");
            else if(a.purePreview&&!changed){
                ImGui::TextWrapped("额外留猫 %zu / %d   %s",a.pureExtras.size(),preferences.pureExtra,mkTeam(a.pureExtras).c_str());
                if(!a.purePart.empty())ImGui::TextWrapped("%s   目标配对 %d 组，离队后健康成年全 7 携带者（近交 <=10%%）%d 只",
                    a.pureStable?"已可派毕业猫":"先留种",a.purePairs,a.pureClean);
                ImGui::TextWrapped("手动出征建议   %s   毕业猫 %zu 只",mkTeam(a.team).c_str(),a.pureFighters.size());
            }
        }
    }
#endif
    if(preferences.rush&&preferences.phased&&preferences.newBlood)
        ImGui::TextWrapped("未指定目标时优先量产和旁系洗血。指定单一目标后，保留全 7 组合并争取另房传承。");
    bool autoCull=preferences.autoCull;
    if(ImGui::Checkbox("自动淘汰富余活猫，优先捐赠，无人接收则遗弃",&autoCull)){
        if(autoCull)ImGui::OpenPopup("本档自动淘汰");
        else{preferences.autoCull=false;ctl.stableSince=0;ctl.save();}
    }
    if(mkConfirmModal("本档自动淘汰")){
        ImGui::TextUnformatted("仅对当前档生效，关闭面板后可同日送走多只，包含幼猫。\n每送走一只后重算留种与接收资格。无人接收时遗弃。\n操作不可撤销，请先锁定要保留的猫。暂停分房会关闭此项。");
        if(MKButton("取消"))ImGui::CloseCurrentPopup();
        ImGui::SameLine();
        if(MKButton("允许自动淘汰")){
            preferences.autoCull=true;ctl.stableSince=0;ctl.save();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    if(ImGui::Checkbox("处理已确认的遗体：优先捐给 NPC，无人接收才遗弃",&preferences.autoRemains)){
        ctl.stableSince=0;ctl.save();
    }
    ImGui::EndDisabled();
#endif
    if(!watchError.empty())ImGui::TextWrapped("%s",watchError.c_str());
    if(!mkOrigin.note.empty())ImGui::TextWrapped("%s",mkOrigin.note.c_str());
    if(mkReturns.failed)ImGui::TextWrapped("出征技能记录读写失败，暂停自动投送。");
    if(!legacyGoals.empty()){
        if(MKButton("导入旧版关注项")){
            watch.goals.insert(legacyGoals.begin(),legacyGoals.end());
            MKSave();
            if(watchError.empty())legacyGoals.clear();
            MKRefresh(s);mkUpdate(true);
        }
        ImGui::SameLine();ImGui::TextWrapped("共 %zu 项。旧版锁定和自动开关不会导入。",legacyGoals.size());
    }
    if(ImGui::BeginChild("##summary",{0,0},false)){
      if(mkSection==0){
        if(MKButton("过夜核对")){mkUpdate(true);mkSection=5;}
        ImGui::SameLine();
        if(!MKBedCurrent())ImGui::TextWrapped("等待家园资料");
        else if(!mkBed.defenseKnown||!mkBed.foodKnown)ImGui::TextWrapped("守家或存粮待确认");
        else if(mkBed.today)ImGui::TextWrapped("今天先守家");
        else ImGui::TextWrapped("%s口粮缺 %d   预留缺 %d 位   房效风险 %d 间   计划外配对 %d 间",
            mkBed.tomorrow?"明日守家   ":"",mkBed.foodGap,mkBed.places.shortfall(),mkBed.risks,mkBed.unplanned);
        if(!mkDeliveryStatus.empty())ImGui::TextWrapped("%s",mkDeliveryStatus.c_str());
        if(w.defense()){
            ImGui::TextWrapped("今天守家，无法直接过夜。请核对守家队伍后手动开战。暂停接纳、投送和第二间繁育房。");
            if(std::any_of(profiles.begin(),profiles.end(),[](auto& it){return !it.second.gains.empty();}))
                ImGui::TextWrapped("刚带回新技能或升级技能的猫会留家，缺员时可手动让它入箱。");
        }
        for(auto& [id,g]:profiles)for(auto& [key,lv]:g.gains){
            auto title=MKTitle(key);
            auto change=mewkit::gainText(key,lv,g.skills.at(key));
            ImGui::TextWrapped("归来技能   %s   %s   %s   今日保留",mkName(id).c_str(),title.c_str(),change.c_str());
            if(!watch.goals.count(key)&&catalog.count(key)){
                ImGui::SameLine();
                if(MKButton(("长期关注##gain"+std::to_string(id)+"/"+key).c_str())){
                    watch.goals.insert(key);MKSave();MKRefresh(s);mkUpdate(true);
                    ImGui::EndChild();return;
                }
            }
        }
        ImGui::SetNextItemWidth(15*em);
        auto target=preferences.focus.empty()?std::string(preferences.phased?"按阶段选种":"优先全 7"):MKTitle(preferences.focus);
        if(ImGui::BeginCombo("##goal",target.c_str())){
            for(bool phased:{true,false})if(ImGui::Selectable(phased?"按阶段选种":"优先全 7",preferences.focus.empty()&&preferences.phased==phased)){
                preferences.focus.clear();preferences.mateSkill.clear();preferences.resetSkillPolicy();
                preferences.phased=phased;MKSave();mkUpdate(true);
            }
            for(auto& key:watch.goals){
                auto title=MKTitle(key)+"##"+key;
                if(ImGui::Selectable(title.c_str(),preferences.focus==key)){
                    if(preferences.focus!=key){preferences.mateSkill.clear();preferences.resetSkillPolicy();}
                    preferences.focus=key;MKSave();mkUpdate(true);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();if(MKButton("添加目标")){mkPage=1;category=4;}
        ImGui::SameLine();ImGui::Text("未锁定可育全 7 共 %d 只   缺 %d 项",a.perfect,a.missing);
        if(a.elderly){ImGui::SameLine();ImGui::Text("老年 %d 只",a.elderly);}
        auto& mate=preferences.mateSkill;
        if(preferences.focus!="P/SKILLSHARE"&&(preferences.focus.rfind("A/",0)==0||preferences.focus.rfind("P/",0)==0)){
            ImGui::SetNextItemWidth(15*em);
            auto label=mate.empty()?std::string("只选单项"):MKTitle(mate);
            if(ImGui::BeginCombo("组合选种",label.c_str())){
                if(ImGui::Selectable("只选单项",mate.empty())&&!mate.empty()){
                    preferences.resetSkillPolicy();mate.clear();MKSave();mkUpdate(true);
                }
                int choices=0;
                for(auto& key:watch.goals)if(mewkit::complementarySkills(preferences.focus,key)){
                    ++choices;
                    if(ImGui::Selectable((MKTitle(key)+"   "+key).c_str(),mate==key)&&mate!=key){
                        preferences.resetSkillPolicy();mate=key;MKSave();mkUpdate(true);
                    }
                }
                if(!choices)ImGui::TextDisabled("先关注一个%s技能",preferences.focus[0]=='P'?"主动":"被动");
                ImGui::EndCombo();
            }
            if(mate.empty()){
                if(ImGui::Checkbox("指定技能暂时无亲本时先养全 7",&preferences.skillFallback)){
                    MKSave();controller.stableSince=0;mkUpdate(true);
                }
#ifdef MK_PANEL_TEST
                fallbackCheck=ImGui::GetItemRectMin();
#endif
                if(a.waitingSkill&&a.lines.count(preferences.focus)){
                    auto& line=a.lines.at(preferences.focus);
                    ImGui::TextWrapped("等待 %s   在房 %zu 只，其中幼猫 %zu 只，箱中 %zu 只。继续保护携带者，暂缓投送。有可配亲本时自动恢复技能优先。",MKTitle(preferences.focus).c_str(),line.residents.size(),line.young.size(),line.boxed.size());
                }
            }else{
                ImGui::SameLine();ImGui::Text("%s全 7 同猫 %d 只   可同配 %d 对",a.breedingAlternate.empty()?"":"替补版   ",a.combinedFull,a.combinedPairs);
                if(!a.combinedPairs)ImGui::TextWrapped("%s",a.priority.empty()?"两项都暂时没有可用亲本，先按七项选种，继续保护携带者。":"两项暂时不能同配，先保可配且更紧缺的一项。");
            }
            auto other=mewkit::alternateFor(preferences);
            if(!other.empty()&&catalog.count(other)){
                bool on=!preferences.alternateActive.empty();
                ImGui::BeginDisabled(mk.running||!mk.plans.empty()||mkOriginCard.preparing||!watchError.empty());
                if(ImGui::Checkbox("指定主动缺配时改用另一版本选种",&on)){
                    preferences.alternateActive=on?other:std::string();
                    if(on)watch.goals.insert(other);
                    MKSave();MKRefresh(s);controller.stableSince=0;mkUpdate(true);
                }
#ifdef MK_PANEL_TEST
                alternateCheck=ImGui::GetItemRectMin();
#endif
                ImGui::EndDisabled();
                ImGui::TextWrapped("替补   %s   %s。开启会同时关注两版，关闭后保留关注。毕业、出征学习和统计仍按指定版本。",MKTitle(other).c_str(),other.c_str());
                if(!a.breedingAlternate.empty())ImGui::TextWrapped("今日选种采用 %s，指定版再次有同等配对机会时自动恢复。%s",
                    MKTitle(a.breedingAlternate).c_str(),preferences.skillFallback?"指定版仍缺配，暂缓投送。":"");
            }
        }
        if(a.remains)ImGui::TextWrapped("房内有 %d 具遗体。%s",a.remains,
            preferences.autoRemains&&ctl.rooms?"关掉面板后优先捐给 NPC，无人接收才遗弃。已锁定的跳过。":
            "自动处理未开启。可在今日托管中启用。");
        if(ImGui::Checkbox("允许两房并行繁育",&preferences.parallel)){MKSave();mkUpdate(true);}
        ImGui::SameLine();ImGui::TextDisabled("%s",a.stable?"有两对全 7 可选，已排除已知亲子和同胞":"暂未找到两对可用的全 7 亲本");
        if(!a.priority.empty()){
            auto urgent=a.lines.count(a.priority)&&a.lines.at(a.priority).urgent();
            auto title=MKTitle(a.priority);
            if(!a.companion.empty())title+=" + "+MKTitle(a.companion);
            ImGui::TextWrapped("本轮优先   %s%s",title.c_str(),urgent?"   首项仅老年携带者可配":"");
        }
        if(!a.secondGoal.empty()){
            auto title=MKTitle(a.secondGoal);
            if(!a.companion.empty())title+=" + "+MKTitle(a.companion);
            ImGui::TextWrapped("%s   %s",a.safe&&!a.secondary.empty()?"副房目标":"后备目标，未隔离",title.c_str());
        }
        if(a.successor)ImGui::TextWrapped("二代选种   %s 已保留目标，考虑与另一只全 7 配对。",mkName(a.successor).c_str());
        if(!a.successorSet.empty())ImGui::TextWrapped("该后代初见、次晨和当前均带齐   %s",mkSetTitle(a.successorSet).c_str());
        if(a.parallelGap)ImGui::TextWrapped("暂停副房，试排后普通房还缺 %d 个预留空位。详见布置。",a.parallelGap);
        if(!a.parallelNote.empty())ImGui::TextWrapped("%s",a.parallelNote.c_str());
        if(a.successorStim&&a.safe&&!a.secondary.empty()){
            double main=a.projected.at(a.nursery).sum.stim,child=a.projected.at(a.secondary).sum.stim;
            ImGui::TextWrapped("主组有二级技能共享，刺激 %.1f。子代组优先用高刺激房，刺激 %.1f，普通被动抽取检查 %.1f%%。这不是最终遗传率。",main,child,100*mewkit::passiveCheck(child));
        }
        MKLines();
        auto statNames=[](int mask){
            const char* names[]={"力","敏","体","智","速","魅","运"};
            std::string text;
            for(int j=0;j<7;++j)if(mask&(1<<j)){if(!text.empty())text+="、";text+=names[j];}
            return text;
        };
        int gaps=0;for(int j=0;j<7;++j)if(!a.supply[j])gaps|=1<<j;
        if(gaps)ImGui::TextWrapped("未锁定可育猫还缺这些单项 7   %s。留意来猫。",statNames(gaps).c_str());
        if(gaps&a.lockedSevens)ImGui::TextWrapped("仅锁定猫可提供   %s。助手会保留锁定。",statNames(gaps&a.lockedSevens).c_str());
        int unmatched=127&~(gaps|a.sevens.mask);
        if(unmatched)ImGui::TextWrapped("已有单项 7，暂时没有合适配偶   %s。可留意新血或检查手选队员。",statNames(unmatched).c_str());
        if(!a.essential.empty()&&ImGui::TreeNode("留家关键配对")){
            ImGui::TextWrapped("按当前队伍和变异探索安排，移走下列任一只会使对应单项 7 失去最后的可配组合。");
            for(auto& [id,bits]:a.essential)ImGui::TextWrapped("%s   %s",mkName(id).c_str(),statNames(bits).c_str());
            ImGui::TreePop();
        }
        if(a.pair.a)ImGui::TextWrapped("主亲本   %s  ×  %s    覆盖 %d    双方为 7 共 %d 项",
            mkName(a.pair.a).c_str(),mkName(a.pair.b).c_str(),a.pair.cover,a.pair.fixed);
        if(a.roomBlocked.a)ImGui::TextWrapped("原首选 %s × %s 无法安全独住，改试保留原目标和七项覆盖的组合。",
            mkName(a.roomBlocked.a).c_str(),mkName(a.roomBlocked.b).c_str());
        if(a.limitedRecheck)ImGui::TextWrapped("已试排前 32 组替补，仍未找到安全独立房。其余候选尚未试排。");
        if(a.alternateLayout&&a.safe&&!a.secondary.empty())
            ImGui::TextWrapped("主组改用 %s，给副组留出 %s，两组均可独住。",mkDest(a.nursery).c_str(),mkDest(a.secondary).c_str());
        if(a.backup.a)ImGui::TextWrapped("后备亲本   %s  ×  %s",mkName(a.backup.a).c_str(),mkName(a.backup.b).c_str());
        if(a.urgentSevens)ImGui::TextWrapped("老龄保种   主亲本含唯一可育来源   %s",statNames(a.urgentSevens).c_str());
        if(a.rested.a)ImGui::TextWrapped("轮换留种   #%llu × #%llu 近期连续 %d 晚单独同房未见子代，改试另一组。",
            (unsigned long long)a.rested.a,(unsigned long long)a.rested.b,a.dry);
        else if(a.dry)ImGui::TextWrapped("主亲本近期连续 %d 晚单独同房未见子代，暂未找到合适替代。",a.dry);
        if(a.retainedYoung)ImGui::TextWrapped("延续主组   近五晚有 %d 只全 7 幼猫与亲本同有当前目标，次晨仍保留。",a.retainedYoung);
        MKPartFit("主亲本变异",a.pair,a.mainParts);
        MKPartFit("后备变异",a.backup,a.backupParts);
        if(a.nextMate){
            if(a.neededFromChild)
                ImGui::TextWrapped("下代留种   %s。留意 %s 均为 7 的幼猫。",mkName(a.nextMate).c_str(),
                    statNames(a.neededFromChild).c_str());
            else ImGui::TextWrapped("下代留种   %s。已有全 7，等待合适配偶。",mkName(a.nextMate).c_str());
            if(!a.nextYoung.empty())ImGui::TextWrapped("已留住符合数值条件的幼猫   %s",mkTeam(a.nextYoung).c_str());
            ImGui::TextWrapped("两次各生一只、刺激均为 0、后代能配对时，孙代全 7 基准 %.2f%%。实际出生后按名单重算。",
                100.*a.throughTwo/16384.);
        }
        if(a.pair.a){
            auto f=[](double value){return value<0?std::string("未知"):std::to_string(int(std::round(value*1000))/10)+"."+std::to_string(int(std::round(value*1000))%10)+"%";};
            ImGui::TextWrapped("预计子代近交系数   主 %s   后备 %s   %s",f(a.mainF).c_str(),f(a.backupF).c_str(),
                std::max(a.mainF,a.backupF)>=.25?"亲缘较近，建议引入新血":"");
        }
        if(a.safe&&!a.nursery.empty()){
            double stim=a.projected.at(a.nursery).sum.stim;
            ImGui::TextWrapped("规划房间 %s   普通遗传下每只已出生幼猫全 7 估算 %.2f%%",
                mkDest(a.nursery).c_str(),100*mewkit::perfectChance(a.pair,stim));
            auto forecast=[&](const char* label,const mewkit::Pair& pair,const std::string& room){
                if(room.empty()||!a.projected.count(room))return;
                auto& cap=a.projected.at(room);
                if(cap.count!=2||cap.sum.suppress>0)return;
                double chance=pair.attempts(cap.net());
                if(chance<0){ImGui::TextWrapped("%s   配对参数未读全，暂不估算。",label);return;}
                ImGui::TextWrapped("%s   净舒适 %+.1f   双向通过 %.1f%%   每次预计 %.2f 只，其中全 7 %.2f 只",
                    label,cap.net(),100*chance,chance*pair.litter,
                    chance*pair.litter*mewkit::perfectChance(pair,cap.sum.stim));
            };
            forecast("主组",a.pair,a.nursery);
            forecast("后备",a.backup,a.secondary);
            ImGui::TextWrapped("按游戏已选中这两只、尝试一次估算。每晚尝试次数和技能传承另算。");
        }
        if(!a.problem.empty())ImGui::TextWrapped("%s",a.problem.c_str());
        if(w.effects){
            const auto& rooms=a.safe?a.projected:w.rooms;
            double gap=mewkit::worstShortfall(rooms);
            if(gap>0){
                std::string deficits;
                for(auto& [key,r]:rooms)if(r.count&&r.net()<0)
                    deficits+=mkDest(key)+" 缺 "+std::to_string(int(std::ceil(-r.net())))+"   ";
                ImGui::TextWrapped("%s净舒适不足，夜间打架可能致死。%s请补舒适或减少住户。",
                    a.safe&&a.shifts?"分房后仍有房间":"当前房间",deficits.c_str());
            }
        }
        if(a.explorer)ImGui::TextWrapped("变异探索   %s   →   %s",mkName(a.explorer).c_str(),mkDest(a.cats.at(a.explorer).target).c_str());
        if(!a.hazards.empty())ImGui::TextWrapped("保护猫仍有房间风险，详见布置   %s",mkTeam(a.hazards).c_str());
        if(w.resources&&w.food<a.housed)ImGui::TextWrapped("存粮少于住户数，暂缓自动繁育，仍可撤离突变房、缓解拥挤和备队。");
        if(!a.arrivals.empty()){
            ImGui::Separator();
            ImGui::TextWrapped("房外 %zu 只   %s",a.arrivals.size(),ctl.admitDay==s.game_day?"今日已接纳":a.incoming?"已按本档设置优先选出一只":a.entryReason.c_str());
            for(auto& row:a.arrivals){
                ImGui::PushID(std::to_string(row.id).c_str());
                std::string detail=mkName(row.id);
                if(auto c=mewkit::visitor(s,row.id);c&&row.regular){
                    detail+="   力敏体智速魅运 ";
                    for(auto n:c->details.genetic)detail+=std::to_string(n)+" ";
                    if(row.gaps)detail+="  补 "+statNames(gaps&mewkit::sevenMask(*c));
                    for(auto& key:row.hits)detail+="  "+MKTitle(key);
                }
                if(!row.room.empty())detail+="  → "+mkDest(row.room);
                ImGui::TextWrapped("%s%s   %s",a.incoming==row.id?"优先  ":"",detail.c_str(),row.reason.c_str());
                if(!row.room.empty()){
                    ImGui::BeginDisabled(!mk.selected.empty()||!mk.plans.empty()||ctl.admitDay==s.game_day||mkOriginCard.preparing);
                    if(MKButton("预览接纳"))mkPrepare(MKBatch::Admit,row.id);
                    ImGui::EndDisabled();
                }
                ImGui::PopID();
            }
            ImGui::Separator();
        }else if(a.incoming){
            ImGui::TextWrapped("房外候选   %s → %s   %s",mkName(a.incoming).c_str(),mkDest(a.entry).c_str(),a.entryReason.c_str());
            ImGui::SameLine();ImGui::BeginDisabled(!mk.selected.empty()||!mk.plans.empty()||ctl.admitDay==s.game_day);
            if(MKButton("预览接纳"))mkPrepare(MKBatch::Admit);
            ImGui::EndDisabled();
        }else if(!a.entryReason.empty())ImGui::TextWrapped("%s",a.entryReason.c_str());
        auto review=mkRecheck();
        ImGui::TextWrapped("实际入箱 %d / 4   %s %zu / %d   %s",review.boxed,a.holdBox?"暂停补队":w.defense()?"守家建议":"出征建议",a.team.size(),a.teamLimit(preferences),mkTeam(a.team).c_str());
        MKBoxProjection(false);
        if(mkDefenseSwitch())ImGui::TextWrapped("已核对同日返家记录，守家队可另补一次。");
        if(preferences.fieldGraduate)ImGui::TextWrapped("毕业猫出征   %s   %s",a.graduate?mkName(a.graduate).c_str():"",a.graduateNote.c_str());
        if(!w.defense())MKTraining(true);
        if(!a.mission.issue.empty())ImGui::TextWrapped("博士任务暂停补队   %s",a.mission.issue.c_str());
        else if(a.destination){
            auto gap=a.emphasis()&~a.squad.mask;
            auto warn=gap?"   缺 "+mewkit::coverage(gap):std::string();
            ImGui::TextWrapped("%s   建议覆盖 %s%s",a.destination->area,mewkit::coverage(a.emphasis()).c_str(),warn.c_str());
            if(a.mission.wearer&&!a.mission.holder)if(auto item=mewkit::lookupItem(preferences.quest))
                ImGui::TextWrapped("出发前请手动给 %s 装备 %s",mkName(a.mission.wearer).c_str(),item->title);
        }
        ImGui::BeginDisabled(!mewkit::same_day::valid(slotName)||ctl.recordError||!watchError.empty()||mk.running);
        if(ImGui::Checkbox("允许同日恢复已核对的入箱和分房",&preferences.recoverMoves)){
            mkForgetMoves();ctl.stableSince=0;ctl.save();
        }
        ImGui::EndDisabled();
        if(ctl.recordError)ImGui::TextWrapped("无法保存恢复记录，本次暂停恢复。请检查设置目录。");
        if(preferences.recoverMoves)
            ImGui::TextWrapped("只恢复开启后自动完成的批次。重读后名单、房间和方案都吻合才执行。原生拖动未存盘时无法区分，请先关掉恢复。接纳和投送除外。");
        if(review.rooms||review.team)
            ImGui::TextWrapped("%s",preferences.recoverMoves&&(ctl.checkRooms||ctl.checkTeam)?
                "同日重读后有差异。关闭面板后会核对上次记录，条件不符时跳过恢复。":
                "同日重读后有差异。退出时移动可能未保存，也可能是手动调整。请核对后再预览。");
        if(!a.departureNote.empty())ImGui::TextWrapped("%s",a.departureNote.c_str());
        if(!w.defenseKnown)ImGui::TextDisabled("守家状态未确认，暂不备队");
        else if(!w.defense()){
            if(!w.boss.empty())ImGui::Text("守家倒计时 %d 天   %s",w.countdown,w.boss.c_str());
            if(a.tomorrow.due)MKDefenseOutlook(false);
            else ImGui::TextWrapped("退休后备   %s",mkTeam(a.guard).c_str());
        }
        ImGui::BeginDisabled(!mk.selected.empty()||!mk.plans.empty());
        ImGui::BeginDisabled(!a.safe||!a.shifts);
        if(MKButton(((review.rooms?"重新预览分房 ":"预览分房 ")+std::to_string(a.shifts)+" 只").c_str()))mkPrepare(MKBatch::Rooms);
        ImGui::EndDisabled();ImGui::SameLine();
        ImGui::BeginDisabled(!review.canFill);
        if(MKButton(review.team?"重新预览入箱":"预览入箱"))mkPrepare(MKBatch::Team);
        ImGui::EndDisabled();ImGui::EndDisabled();
#ifndef MK_PLAYER
        ImGui::SameLine();ImGui::BeginDisabled(slotName.empty());
        if(ImGui::Checkbox("自动分房",&ctl.rooms)){ctl.stableSince=0;ctl.save();}
        ImGui::SameLine();if(ImGui::Checkbox("自动备队",&ctl.team)){ctl.stableSince=0;ctl.save();}
        ImGui::SameLine();bool admit=ctl.admit;
        if(ImGui::Checkbox("接纳来猫",&admit)){
            if(!admit){ctl.admit=false;ctl.save();}
            else ImGui::OpenPopup("接纳来猫确认");
        }
        if(mkConfirmModal("接纳来猫确认")){
            ImGui::TextUnformatted("以后每天最多接纳一只目标携带者、能补缺项或全 7 的来猫。\n占用房间与食物，无法用移回上一批放回室外。");
            if(MKButton("取消"))ImGui::CloseCurrentPopup();
            ImGui::SameLine();
            if(MKButton("确认按本档启用")){ctl.admit=true;ctl.stableSince=0;ctl.save();ImGui::CloseCurrentPopup();}
            ImGui::EndPopup();
        }
        if(ctl.admit){
            bool multiple=preferences.autoBatch;
            if(ImGui::Checkbox("多只普通来猫时自动选一只",&multiple)){
                if(multiple)ImGui::OpenPopup("多只来猫确认");
                else {preferences.autoBatch=false;ctl.stableSince=0;ctl.save();mkUpdate(true);}
            }
            if(mkConfirmModal("多只来猫确认")){
                ImGui::TextUnformatted("仅限两至四只均已核对的普通来猫。优先关注目标，再补缺项。\n与单猫共用每天一只的额度，接纳后不能撤回。");
                if(MKButton("取消"))ImGui::CloseCurrentPopup();
                ImGui::SameLine();
                if(MKButton("确认本档多猫接纳")){
                    preferences.autoBatch=true;ctl.stableSince=0;ctl.save();mkUpdate(true);ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
            bool complement=preferences.complement;
            if(ImGui::Checkbox("也接纳能补强亲本组合的来猫",&complement)){
                if(complement)ImGui::OpenPopup("接纳互补来猫");
                else {preferences.complement=false;ctl.stableSince=0;ctl.save();mkUpdate(true);}
            }
            if(mkConfirmModal("接纳互补来猫")){
                ImGui::TextUnformatted("即使全屋不缺单项 7，也可接纳与留家亲本互补的普通来猫。\n新配对需覆盖至少四项 7 且超过现有组合。\n每天共用一只的额度，接纳后不能撤回。");
                if(MKButton("取消"))ImGui::CloseCurrentPopup();
                ImGui::SameLine();
                if(MKButton("同意接纳互补来猫")){
                    preferences.complement=true;ctl.stableSince=0;ctl.save();mkUpdate(true);ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
            bool extra=preferences.newBlood;
            if(ImGui::Checkbox("也接纳可配新血",&extra)){
                if(extra)ImGui::OpenPopup("扩大接纳范围");
                else {preferences.newBlood=false;ctl.stableSince=0;ctl.save();mkUpdate(true);}
            }
            if(mkConfirmModal("扩大接纳范围")){
                ImGui::TextUnformatted("在家不足四只且缺后备亲本，或有关注目标缺配偶时，\n也可接纳能配对的普通来猫。可能没有任何单项 7。\n共用每天一只的额度，接纳后不能撤回。");
                if(MKButton("取消"))ImGui::CloseCurrentPopup();
                ImGui::SameLine();
                if(MKButton("同意接纳新血")){
                    preferences.newBlood=true;ctl.stableSince=0;ctl.save();mkUpdate(true);ImGui::CloseCurrentPopup();
                }
                ImGui::EndPopup();
            }
        }
        ImGui::EndDisabled();
        ImGui::TextWrapped("分房和备队按进度保存，关面板后每日各至多一次。保留已入箱成员，手动出发。%s",ctl.note.c_str());
#endif
        if(a.team.size()<4&&(w.box.empty()||w.canBox.empty()))ImGui::TextDisabled("箱子未开放或无合格猫，等待游戏允许入箱");
        if(!mk.selected.empty()||!mk.plans.empty())ImGui::TextWrapped("请先回分房处理已有选择和待办。");
        if(!w.effects)ImGui::TextDisabled("房间数据未核对");
        else if(ImGui::BeginTable("##rooms",8,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH)){
            for(auto head:{"房间","住户","净舒适","刺激","卫生","突变","吸引","用途"})ImGui::TableSetupColumn(head);
            ImGui::TableHeadersRow();
            for(auto& [name,now]:w.rooms){
                auto& after=a.projected.at(name);
                ImGui::TableNextRow();ImGui::TableNextColumn();ImGui::TextUnformatted(mkDest(name).c_str());
                auto number=[](double x,double y){
                    ImGui::TableNextColumn();if(std::abs(x-y)>.01)ImGui::Text("%.1f→%.1f",x,y);else ImGui::Text("%g",x);
                };
                number(now.count,after.count);number(now.net(),after.net());number(now.sum.stim,after.sum.stim);
                number(now.sum.health,after.sum.health);number(now.sum.evolution,after.sum.evolution);number(now.sum.appeal,after.sum.appeal);
                ImGui::TableNextColumn();ImGui::TextUnformatted(after.sum.risk>0?"高危":after.sum.suppress>0?"禁繁":name==a.nursery?"主繁育":name==a.secondary?"副繁育":after.sum.evolution>0?"突变":"安置");
            }
            ImGui::EndTable();
        }
      }else if(mkSection==5){
        MKBedtime();
      }else if(mkSection==4){

        MKHomePlan();
      }else if(mkSection==3){
        MKFormation();
      }else if(mkSection==2){
        MKNights();
        ImGui::Separator();
        ImGui::SetNextItemWidth(16*em);
        ImGui::InputTextWithHint("##mkDiary","天数、#编号或目标 ID",mkDiaryQuery,sizeof(mkDiaryQuery));
        ImGui::SameLine();ImGui::TextDisabled("本档最近 %zu 条，最新在前",mkJournal.entries.size());
        if(mkJournal.failed)ImGui::TextWrapped("本档记录文件写入失败。");
        ImGui::TextWrapped("左侧为天数。变化按本次运行中同档前后两次完整读数比较，亲子同项无法证明遗传来源。");
        ImGui::Separator();
        auto filter=MKLower(mkDiaryQuery);
        for(auto i=mkJournal.entries.rbegin();i!=mkJournal.entries.rend();++i)
            if(filter.empty()||MKLower(*i).find(filter)!=std::string::npos)ImGui::TextWrapped("%s",i->c_str());
      }else{
        ImGui::SetNextItemWidth(13*em);
        ImGui::InputTextWithHint("##mkRoster","名字、编号或安排",mkRosterQuery,sizeof(mkRosterQuery));
        ImGui::SameLine();ImGui::Checkbox("只看保护名单",&mkOnlyReserved);
        ImGui::TextWrapped("锁定后留家、固定房间。悬停猫名查看技能与履历。NPC 列只显示建议。");
        auto query=MKLower(mkRosterQuery);
        if(ImGui::BeginTable("##all",8,ImGuiTableFlags_ScrollY|ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerH|ImGuiTableFlags_Resizable,
           {0,std::max(9*em,ImGui::GetContentRegionAvail().y-em)})){
            ImGui::TableSetupScrollFreeze(0,1);
            const char* cols[]={"锁定","猫咪","年龄","七值数","战力分","安排","计划位置","NPC"};
            float widths[]={3,11,3,4,4,7,6,6};
            for(int i=0;i<8;++i)ImGui::TableSetupColumn(cols[i],ImGuiTableColumnFlags_WidthStretch,widths[i]);
            ImGui::TableHeadersRow();
            for(auto& c:s.cats){
                if(!a.cats.count(c.id))continue;
                auto& v=a.cats.at(c.id);auto name=mkName(c.id);
                bool elder=!v.dead&&profiles.count(c.id)&&profiles.at(c.id).aging==2;
                auto tag=mkOrigin.label(c.id);
                if((mkOnlyReserved&&!v.reserve)||MKLower(name+" "+v.role+" "+tag+(elder?" 老年":"")).find(query)==std::string::npos)continue;
                ImGui::PushID(std::to_string(c.id).c_str());ImGui::TableNextRow();ImGui::TableNextColumn();
                bool pinned=preferences.locked.count(c.id)>0;
                if(ImGui::Checkbox("##protect",&pinned)){
                    if(pinned)preferences.locked.insert(c.id);else preferences.locked.erase(c.id);
                    MKSave();ctl.updated=0;
                }
                ImGui::TableNextColumn();ImGui::TextUnformatted(name.c_str());
                if(ImGui::IsItemHovered()&&profiles.count(c.id)){
                    auto& g=profiles.at(c.id);
                    ImGui::BeginTooltip();ImGui::Text("%s   伤势 %d   幕 %d 章 %d 难度 %d",
                        !g.complete?"资料不全":g.retired?(g.defended?"退休且有守家记录":"已退休"):"未退休",g.injuries,g.act,g.chapter,g.difficulty);
                    ImGui::Text("战力分按实际七项、额外体质和速度、技能数、伤势及变异防护估算，防护加分 %d",mewkit::extraProtection(profiles.at(c.id)));
                    for(auto& [k,level]:g.skills){
                        if(k[0]=='A')ImGui::Text("主动   %s",MKTitle(k).c_str());
                        else ImGui::Text("被动   %s   等级 %d",MKTitle(k).c_str(),level);
                    }
                    ImGui::EndTooltip();
                }
                if(!tag.empty())ImGui::TextWrapped("%s",tag.c_str());
                ImGui::TableNextColumn();ImGui::Text("%d%s",c.details.age,elder?" 老":"");
                ImGui::TableNextColumn();ImGui::Text("%d",mewkit::genetic7(c));
                ImGui::TableNextColumn();ImGui::Text("%d",v.power);
                ImGui::TableNextColumn();ImGui::TextUnformatted(v.role.c_str());
                bool boxing=std::find(a.team.begin(),a.team.end(),c.id)!=a.team.end();
                ImGui::TableNextColumn();ImGui::TextUnformatted(boxing?"出征箱":mkDest(v.target).c_str());
                ImGui::TableNextColumn();ImGui::TextUnformatted(mewkit::npcName(v.npc));
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
      }
    }
    ImGui::EndChild();
}
