void MKPartFit(const char* label,const mewkit::Pair& pair,const mewkit::PartFit& fit){
    if(!pair.a||(!fit.groups&&!fit.unrated))return;
    auto name=std::string(label)+"   "+std::to_string(fit.groups)+" 类   同类多项 "+std::to_string(fit.competing)+
        "   共同携带 "+std::to_string(fit.common)+"   有未计效果 "+std::to_string(fit.unrated);
    ImGui::PushID(label);
    if(ImGui::TreeNode("##fit","%s",name.c_str())){
        ImGui::TextWrapped("部位参考分 %+.2f   仅在全 7 稳定并启用按阶段选种后参与排序。分数不代表遗传概率。",fit.score/100.);
        ImGui::TextWrapped("体、速按双倍，护盾每两点折一分并向上取整，神圣护盾每层两分。双方相同编号只计一次，同类不同编号取平均。");
        for(auto id:{pair.a,pair.b})if(profiles.count(id)){
            for(auto& key:profiles.at(id).keys)if(key.rfind("M/",0)==0){
                auto p=mewkit::partOf(key);
                auto limb=profiles.at(id).limb(key);
                std::string desc=limb==1?"  后腿":limb==2?"  前腿":limb==3?"  前后腿":"";
                if(p){
                    const char* names[]={"力","敏","体","智","速","魅","运","护盾","神圣护盾"};
                    for(int i=0;i<9;++i){
                        int v=i<7?p->delta[i]:i==7?p->shield:p->divine;
                        if(v)desc+=std::string("  ")+names[i]+(v>0?"+":"")+std::to_string(v);
                    }
                }
                if(!p||p->partial)desc+="  其他效果未计";
                ImGui::TextWrapped("%s   %s   %s%s",mkName(id).c_str(),MKTitle(key).c_str(),key.c_str(),desc.c_str());
            }
        }
        ImGui::TreePop();
    }
    ImGui::PopID();
}
std::string mkSetTitle(const mewkit::TargetSet& keys){
    std::string out;
    for(auto& k:keys)out+=(out.empty()?"":" ＋ ")+MKTitle(k);
    return out.empty()?"未见":out;
}
void MKLines(){
    auto& a=today;
    if(a.lines.empty()||!a.complete)return;
    int aging=0,single=0,stuck=0;
    for(auto& [key,line]:a.lines){
        if(key=="P/SKILLSHARE")continue;
        aging+=line.urgent();single+=line.keptMate!=0;
        stuck+=!line.residents.empty()&&line.partners.empty();
        if(!line.boxed.empty()&&line.residents.empty())
            ImGui::TextWrapped("目标仅在出征箱   %s   %s。请核对手动入箱。",MKTitle(key).c_str(),mkTeam(line.boxed).c_str());
    }
    for(auto& [keys,line]:a.sharedTargets)if(!line.boxed.empty()&&line.residents.empty()){
        auto label=mkSetTitle(keys);
        ImGui::TextWrapped("同猫组合仅在出征箱   %s   %s。请复核手动入箱。",label.c_str(),mkTeam(line.boxed).c_str());
    }
    auto title="留种进度   仅老年可配 "+std::to_string(aging)+"   仅一只配偶 "+std::to_string(single)+
               "   暂无配对 "+std::to_string(stuck)+"###mkGoalLines";
#ifdef MK_PANEL_TEST
    ImGui::SetNextItemOpen(true);
#endif
    if(!ImGui::CollapsingHeader(title.c_str()))return;
    if(!a.sharedTargets.empty()){
        ImGui::TextWrapped("同猫组合   同一只住户身上看到的多项关注。只要原本能配，备队后就保留至少一组配对。各项仍可能分开遗传。");
        for(auto& [keys,line]:a.sharedTargets){
            auto label=mkSetTitle(keys);
            auto state=line.partners.empty()?"暂无可配组合":line.keptMate?"唯一配偶 "+mkName(line.keptMate):
                line.separate?"有两组可配亲本":"已有配偶";
            ImGui::TextWrapped("%s   %s",label.c_str(),state.c_str());
            ImGui::TextWrapped("在家 %s   幼猫 %zu   可配 %zu   可配全 7 %d",mkTeam(line.residents).c_str(),
                line.young.size(),line.partners.size(),line.full);
            if(!line.boxed.empty())ImGui::TextWrapped("已入箱   %s",mkTeam(line.boxed).c_str());
        }
    }
    auto& joint=a.joint;
    if(joint.requested>=2){
        ImGui::TextWrapped("同时携带全部 %d 项关注变异   在家 %d   幼猫 %d   可配 %d   可配全 7 %d",
            joint.requested,int(joint.carriers.size()),int(joint.young.size()),int(joint.viable.size()),joint.full);
        if(!joint.carriers.empty())ImGui::TextWrapped("组合携带者   %s",mkTeam(joint.carriers).c_str());
        if(joint.overlap)ImGui::TextWrapped("同类有多个目标。选种时位置明确的前后腿可分开计分，左右仍合并。是否同时出现请看实际携带者。");
    }
    ImGui::TextWrapped("按建议队伍离家后计算。可配数只计在家且有合适配偶的携带者。幼猫和锁定猫仍受保护。两组可配只排除了已知直接近亲，不能证明远祖无关。");
    if(ImGui::BeginTable("##lineProgress",6,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerV)){
        const char* headers[]={"关注目标","在家","幼猫","可配","可配全 7","当前情况"};
        const float widths[]={10,3,3,3,5,13};
        for(int i=0;i<6;++i)ImGui::TableSetupColumn(headers[i],ImGuiTableColumnFlags_WidthStretch,widths[i]);
        ImGui::TableHeadersRow();
        for(auto& [key,line]:a.lines){
            ImGui::TableNextRow();ImGui::TableNextColumn();
            ImGui::TextWrapped("%s",MKTitle(key).c_str());
            if(ImGui::IsItemHovered()){
                ImGui::BeginTooltip();ImGui::PushTextWrapPos(ImGui::GetFontSize()*32);
                ImGui::TextUnformatted(key.c_str());
                if(line.topLevel)ImGui::Text("在家最高技能等级 %d",line.topLevel);
                if(!line.residents.empty())ImGui::TextWrapped("在家   %s",mkTeam(line.residents).c_str());
                if(!line.boxed.empty())ImGui::TextWrapped("已入箱   %s",mkTeam(line.boxed).c_str());
                for(auto& [id,parents]:line.shared)
                    ImGui::TextWrapped("幼猫 %s 与亲本 %s 具有同项",mkName(id).c_str(),mkTeam(parents).c_str());
                if(!line.shared.empty())ImGui::TextUnformatted("无法单凭同项确认遗传来源。");
                for(auto& [source,mates]:line.partners)
                    ImGui::Text("%s   可选配偶 %zu 只",mkName(source).c_str(),mates.size());
                ImGui::PopTextWrapPos();ImGui::EndTooltip();
            }
            ImGui::TableNextColumn();ImGui::Text("%zu",line.residents.size());
            ImGui::TableNextColumn();ImGui::Text("%zu",line.young.size());
            ImGui::TableNextColumn();ImGui::Text("%zu",line.partners.size());
            ImGui::TableNextColumn();ImGui::Text("%d",line.full);
            ImGui::TableNextColumn();
            const char* status=key=="P/SKILLSHARE"?"仅关注，不作普通遗传":
                line.residents.empty()?"家中未见":line.partners.empty()?"暂时无法配对":
                line.urgent()?"仅老年可配":line.separate?"两组可配":"缺少另一组";
            ImGui::TextWrapped("%s",status);
            if(!line.shared.empty())ImGui::Text("亲子同项 %zu 只",line.shared.size());
            if(line.keptMate)ImGui::TextWrapped("留配偶 %s",mkName(line.keptMate).c_str());
        }
        ImGui::EndTable();
    }
}
