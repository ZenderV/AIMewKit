namespace {
struct MKHitRow {
    MKId id=0;
    int unread=0;
    std::vector<std::string> keys;
};
std::vector<MKHitRow> mkInboxRows(const mewkit::Watch& tracking){
    std::vector<MKHitRow> list;
    for(auto& [id,key]:tracking.known){
        if(list.empty()||list.back().id!=id)list.push_back({id});
        auto& row=list.back();
        row.keys.push_back(key);
        row.unread+=int(tracking.unread.count({id,key}));
    }
    std::sort(list.begin(),list.end(),[](auto& a,auto& b){
        return std::make_tuple(a.unread>0,a.id)>std::make_tuple(b.unread>0,b.id);
    });
    return list;
}
std::vector<MKId> mkSameTrait(const roomcats::Cat& cat,const mewkit::Profiles& genes,const std::string& key){
    std::vector<MKId> ids;
    if(!cat.parents.valid)return ids;
    for(auto id:cat.parents.ids){
        auto it=genes.find(id);
        if(id&&id!=cat.id&&it!=genes.end()&&it->second.complete&&it->second.has(key)&&
           (ids.empty()||ids.front()!=id))ids.push_back(id);
    }
    return ids;
}
void MKInbox(){
    auto& s=g_snapshot;
    const auto rows=mkInboxRows(watch);
    if(MKButton("返回分房"))mkPage=0;
    ImGui::SameLine();if(MKButton("管理关注")){mkPage=1;category=5;traitQuery[0]=0;}
    ImGui::SameLine();ImGui::Text("目标提醒   %zu 只携带   未读 %zu 只 / %zu 项",rows.size(),
        size_t(std::count_if(rows.begin(),rows.end(),[](auto& r){return r.unread>0;})),watch.unread.size());
    ImGui::SameLine();ImGui::BeginDisabled(watch.unread.empty());
    if(MKButton("全部已读"))mkMarkRead();
    ImGui::EndDisabled();
    ImGui::TextWrapped("未读优先。已读不取消关注或保护。亲子同项只表示两者都有这项特征，不能确认遗传来源。配对仅预览，不改托管目标。");
    if(mkAlerts.failed)ImGui::TextWrapped("未能保存提醒状态，读档后可能再次提醒。");
    if(watch.missing)ImGui::TextWrapped("仍有 %d 只资料不全，保留原提醒。",watch.missing);
    if(rows.empty()){ImGui::TextDisabled("当前没有已知携带者。可在管理关注中添加变异、疾病或技能。");return;}
    if(!ImGui::BeginTable("##inbox",4,ImGuiTableFlags_RowBg|ImGuiTableFlags_ScrollY|ImGuiTableFlags_BordersInnerH,
                           {0,std::max(4.f*ImGui::GetFontSize(),ImGui::GetContentRegionAvail().y-4)}))return;
    ImGui::TableSetupScrollFreeze(0,1);
    ImGui::TableSetupColumn("猫咪与位置",ImGuiTableColumnFlags_WidthStretch,14);
    ImGui::TableSetupColumn("关注项",ImGuiTableColumnFlags_WidthStretch,17);
    ImGui::TableSetupColumn("同项亲本",ImGuiTableColumnFlags_WidthStretch,14);
    ImGui::TableSetupColumn("提醒",ImGuiTableColumnFlags_WidthFixed,6*ImGui::GetFontSize());
    ImGui::TableHeadersRow();
    for(auto& row:rows){
        auto it=std::find_if(s.cats.begin(),s.cats.end(),[&](auto& c){return c.id==row.id;});
        if(it==s.cats.end())continue;
        auto& c=*it;
        auto entry=profiles.find(c.id);
        bool ready=entry!=profiles.end()&&entry->second.complete;
        bool pair=ready&&mewkit::findRoom(s,c.location_key)&&mewkit::eligible(c,entry->second)&&
            mk.selected.empty()&&mk.plans.empty()&&!preferences.locked.count(c.id);
        ImGui::PushID(std::to_string(c.id).c_str());
        for(auto& key:row.keys){
            bool first=&key==&row.keys.front();
            ImGui::PushID(key.c_str());
            ImGui::TableNextRow();ImGui::TableNextColumn();
            if(first){
                ImGui::TextWrapped("%s",mkName(c.id).c_str());
                auto place=c.location_key.empty()?"房外":mkDest(c.location_key);
                ImGui::TextWrapped("%s   %s",place.c_str(),!ready?"资料待核对":c.details.age<=1?"幼猫":
                    entry->second.aging==2?"老年":"成猫");
                if(preferences.locked.count(c.id))ImGui::TextDisabled("已锁定");
            }
            ImGui::TableNextColumn();
            auto title=MKTitle(key);
            if(ready&&entry->second.skills.count(key))title+="   等级 "+std::to_string(entry->second.skills.at(key));
            if(watch.unread.count({c.id,key}))ImGui::TextColored({.64f,.21f,.03f,1},"新   %s",title.c_str());
            else ImGui::TextWrapped("%s",title.c_str());
            if(ImGui::IsItemHovered())ImGui::SetTooltip("%s\n%s",key.c_str(),catalog.count(key)?catalog.at(key).effect.c_str():"");
            if(pair&&key!="P/SKILLSHARE"&&MKButton("看配对")){
                pinned=c.id;focus=key;mkPage=2;rerank=true;chosenA=chosenB=0;mk.message.clear();
            }
            ImGui::TableNextColumn();
            auto parents=mkSameTrait(c,profiles,key);
            if(!parents.empty())ImGui::TextWrapped("%s",mkTeam(parents).c_str());
            else ImGui::TextDisabled("未确认");
            ImGui::TableNextColumn();
            if(first){
                if(!row.unread)ImGui::TextDisabled("已读");
                else if(MKButton(("已看 "+std::to_string(row.unread)+" 项##readCat"+std::to_string(c.id)).c_str()))mkMarkRead(c.id);
            }
            ImGui::PopID();
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
}
}
