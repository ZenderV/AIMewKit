// Only use the search while the same room, occupant and furnishing inputs
// are present. Re-entering a different scene never reuses the old diagram.
std::string mkDecorKey(const mewkit::decor::Scan& scan,const roomcats::RoomSnapshot& s,
        const mewkit::World& w,const mewkit::Today& a,const mewkit::Profiles& known){
    std::ostringstream out;out.precision(17);
    for(auto& [key,role]:a.uses)out<<key<<" use "<<int(role)<<'\n';
    for(auto& [key,purpose]:a.nests)out<<key<<" nest "<<int(purpose)<<' '<<a.priority<<'\n';
    out<<"child "<<a.successorStim<<'\n';
    out<<"source "<<int(a.decorSource)<<" missing "<<a.missing<<'\n';
    out<<s.scene<<' '<<s.cat_database<<' '<<s.game_day<<' '<<w.slot<<' '<<a.complete<<' '<<a.safe
       <<' '<<a.explorer<<' '<<a.nursery<<' '<<a.secondary<<' '<<w.effects<<'\n';
    for(auto caps:{&w.rooms,&a.projected})for(auto& [k,c]:*caps){
        auto& e=c.sum;
        out<<k<<' '<<c.count<<' '<<e.comfort<<' '<<e.stim<<' '<<e.health<<' '<<e.evolution
            <<' '<<e.appeal<<' '<<e.risk<<' '<<e.suppress<<'\n';
    }
    for(auto& c:s.cats){
        out<<c.id<<' '<<c.location_key;
        if(known.count(c.id))out<<' '<<known.at(c.id).seed<<' '<<known.at(c.id).injuries;
        if(a.cats.count(c.id)){
            auto& v=a.cats.at(c.id);
            out<<' '<<v.target<<' '<<v.dead<<v.preserveDisease<<v.reserve;
        }
        out<<'\n';
    }
    for(auto& p:scan.pieces)out<<p.room<<' '<<p.key<<' '<<p.rare<<' '<<p.x<<' '<<p.y<<'\n';
    out<<"stock "<<scan.stock.valid<<'\n';
    for(auto& p:scan.stock.pieces)out<<p.key<<' '<<p.rare<<'\n';
    return out.str();
}
void mkDecorSteps(const mewkit::decor::Scan& scan,const mewkit::decor::Search& search,
                  const mewkit::decor::Caps& start,size_t& selected){
    using namespace mewkit::decor;
    if(!search.ready){ImGui::TextWrapped("房间或家具资料变化，等待重新核对。");return;}
    if(search.running()){ImGui::Text("正在比较多件摆法，已试算 %d 步。",int(search.depth));return;}
    auto& plan=search.plan;
    auto after=start;
    for(auto& h:plan){
        if(!h.item.room.empty())after.at(h.item.room)=h.source;
        if(!h.to.empty())after.at(h.to)=h.dest;
    }
    if(search.seekVisitors){
        ImGui::Text("全屋吸引力 %g → %g",houseAppeal(start),houseAppeal(after));
        ImGui::TextWrapped("可配种猫仍缺单项 7。其他条件相同时优先提高来猫质量，不能保证补齐指定属性。");
    }
    if(search.bedGoal){
        ImGui::TextWrapped("并行繁育 · 按分房预览估算舒适容量");
        int low=INT_MAX,high=0;
        for(auto& [key,c]:after)if(search.rules.at(key).breeder()){
            low=std::min(low,beds(c));high=std::max(high,beds(c));
            ImGui::Text("%s   计划 %d 只   容量 %d → %d",mkDest(key).c_str(),c.count,beds(start.at(key)),beds(c));
        }
        if(high-low>2&&low<search.bedGoal)
            ImGui::TextWrapped("两房容量仍有差距。等出征或腾出位置后再查一次，避免搬走家具导致拥挤。");
    }
    if(plan.empty()){
        ImGui::TextWrapped("在当前检查范围内未找到更好的摆法。下方仍可查看房间缺口。");return;
    }
    if(selected>=plan.size())selected=0;
    ImGui::TextWrapped("建议 %zu 步。点步骤看摆法，手动摆好一件后请回来看最新建议。",plan.size());
    auto summary=[&](){
    if(ImGui::BeginTable("##decorDelta",5,ImGuiTableFlags_RowBg|ImGuiTableFlags_BordersInnerV)){
        for(auto title:{"全部完成后","净舒适","刺激","卫生","特殊效果"})ImGui::TableSetupColumn(title);
        ImGui::TableHeadersRow();
        for(auto& [key,cap]:after){
            auto& old=start.at(key);auto& x=old.sum;auto& y=cap.sum;
            if(agrees(x,y))continue;
            ImGui::TableNextRow();ImGui::TableNextColumn();ImGui::TextUnformatted(mkDest(key).c_str());
            auto delta=[](double a,double b){
                ImGui::TableNextColumn();
                if(a==b)ImGui::TextDisabled("%g",b);else ImGui::Text("%g → %g",a,b);
            };
            delta(old.net(),cap.net());delta(x.stim,y.stim);delta(x.health,y.health);
            ImGui::TableNextColumn();
            if(x.risk!=y.risk)ImGui::Text("打架 %g → %g",x.risk,y.risk);
            if(x.suppress!=y.suppress)ImGui::Text("禁繁 %g → %g",x.suppress,y.suppress);
            if(x.evolution!=y.evolution)ImGui::Text("突变 %g → %g",x.evolution,y.evolution);
            if(x.appeal!=y.appeal)ImGui::Text("吸引 %g → %g",x.appeal,y.appeal);
        }
        ImGui::EndTable();
    }
    };
    bool split=ImGui::GetContentRegionAvail().x>=ImGui::GetFontSize()*42&&
        ImGui::BeginTable("##decorDirections",2,ImGuiTableFlags_BordersInnerV);
    if(split){
        ImGui::TableSetupColumn("步骤",ImGuiTableColumnFlags_WidthStretch,.39f);
        ImGui::TableSetupColumn("位置",ImGuiTableColumnFlags_WidthStretch,.61f);
        ImGui::TableNextRow();ImGui::TableNextColumn();
    }
    for(size_t i=0;i<plan.size();++i){
        auto& h=plan[i];auto& p=h.item;
        std::string line=std::to_string(i+1)+"   "+(p.rare?"稀有":"")+mewkit::decor::catalog().at(p.key).title+
            "    "+(p.room.empty()?"抽屉":mkDest(p.room))+" → "+(h.to.empty()?"抽屉":mkDest(h.to))+"##step"+std::to_string(i);
        if(ImGui::Selectable(line.c_str(),selected==i))selected=i;
    }
    if(split)ImGui::TableNextColumn();
    auto& h=plan[selected];auto& p=h.item;
    Layout grid;
    std::vector<Hint> prior(plan.begin(),plan.begin()+selected);
    if(!replay(search.items,start,prior,grid)){
        ImGui::TextWrapped("前一步的位置已失效，请等待刷新。");
        if(split)ImGui::EndTable();
        return;
    }
    auto effect=p.stats();
    auto show=[&](const std::string& key,int x,int y,bool dest){
        ImGui::TextWrapped("%s   %s",mkDest(key).c_str(),dest?"绿色为建议位置":"橙色为原位置");
        MKBoard(grid.rooms.at(key),p,x,y,dest);
        std::ostringstream desc;
        auto delta=[&](const char* label,double value){
            if(value==0)return;
            if(!dest)value=-value;
            desc<<label<<(value>0?"+":"")<<value<<"  ";
        };
        delta("舒适",effect.comfort);delta("刺激",effect.stim);delta("卫生",effect.health);
        delta("吸引",effect.appeal);delta("突变",effect.evolution);delta("禁繁",effect.suppress);delta("打架",effect.risk);
        ImGui::TextWrapped("%s",desc.str().empty()?"房间属性不变":desc.str().c_str());
    };
    ImGui::TextWrapped("第 %zu 步   %s%s",selected+1,p.rare?"稀有":"",mewkit::decor::catalog().at(p.key).title);
    if(p.room.empty())show(h.to,h.x,h.y,true);
    else if(h.to.empty())show(p.room,p.x,p.y,false);
    else if(ImGui::BeginTable("##stepGrids",2)){
        ImGui::TableNextRow();ImGui::TableNextColumn();show(p.room,p.x,p.y,false);
        ImGui::TableNextColumn();show(h.to,h.x,h.y,true);ImGui::EndTable();
    }
    if(split)ImGui::EndTable();
    ImGui::TextWrapped("图中已计入此前步骤。以下按分房预览估算。特殊摆法请以游戏提示为准。");
    summary();
    for(auto& [key,c]:after){
        auto& r=search.rules.at(key);
        std::string issues;
        if(c.count&&c.net()<0)issues+=" 舒适不足";
        if(c.count&&c.sum.health<0)issues+=" 卫生不足";
        if(c.count&&c.sum.risk>0)issues+=" 打架";
        if(r.protectedCat&&!r.experiment&&c.sum.evolution>0)issues+=" 保护猫仍有突变风险";
        if(r.breeder()&&c.sum.suppress>0)issues+=" 仍禁繁";
        if(!issues.empty())ImGui::TextWrapped("调整后仍需处理   %s  %s",mkDest(key).c_str(),issues.c_str());
    }
}
void MKDecor(){
    using namespace mewkit;
#ifdef MK_PANEL_TEST
    ImGui::SetNextItemOpen(true);
#endif
    if(!ImGui::TreeNode("现有家具调配"))return;
    ImGui::BeginDisabled(slotName.empty()||world.slot!=slotName||mkDate.paused()||!watchError.empty());
    for(auto mode:{DecorSource::All,DecorSource::Placed,DecorSource::Drawer}){
        if(mode!=DecorSource::All)ImGui::SameLine();
        if(ImGui::RadioButton(mode==DecorSource::All?"全部家具":mode==DecorSource::Placed?"只调在用":"只加抽屉",
                             preferences.decorSource==mode)&&preferences.decorSource!=mode){
            preferences.decorSource=today.decorSource=mode;MKSave();
        }
#ifdef MK_PANEL_TEST
        decorButtons[int(mode)]=ImGui::GetItemRectMin();
#endif
    }
    ImGui::EndDisabled();
    if(today.decorSource==DecorSource::Drawer)ImGui::TextWrapped("保留已摆家具和支撑，只建议从抽屉取出家具。");
    if(today.decorSource==DecorSource::Placed)ImGui::TextWrapped("只建议移动或收起房内家具，忽略抽屉库存。");
    static decor::Scan scan;
    static decor::Search search;
    static size_t selected=0;
#ifndef MK_PANEL_TEST
    static ULONGLONG stamp=0;
    static Id session=0,scene=0;
    static std::string slot,signature;
    static DecorSource source=DecorSource::All;
    static RoomUses lastUses;
    if(source!=today.decorSource||lastUses!=today.uses){stamp=0;source=today.decorSource;lastUses=today.uses;}
    auto& s=g_snapshot;
    if(!s.valid||s.suspended||mk.running||!s.in_house||!controller.updated||!mkDirector(s)){
        scan={};search={};stamp=0;signature.clear();
    }else if(stamp!=controller.updated||session!=s.cat_database||scene!=s.scene||slot!=world.slot){
        MKDecorReader reader;
        scan=decor::read(s,world,reader);
        if(!scan.valid||scan.waste||(source==DecorSource::Drawer&&!scan.stock.valid)){search={};signature.clear();}
        else{
            auto key=mkDecorKey(scan,s,world,today,profiles);
            if(signature!=key){
                signature=std::move(key);selected=0;
                search.begin(scan,s,world,today,profiles);
            }
        }
        stamp=controller.updated;session=s.cat_database;scene=s.scene;slot=world.slot;
    }
#endif
    if(!scan.valid)ImGui::TextWrapped("家具位置、支撑或效果尚未对齐，暂不推荐搬动。");
    else if(scan.waste)ImGui::Text("先清理 %d 件便便，再核对家具。",scan.waste);
    else if(today.decorSource==DecorSource::Drawer&&!scan.stock.valid)
        ImGui::TextWrapped("抽屉库存未核实，暂停建议。已摆家具保持原位。");
    else {
        if(scan.stock.valid)ImGui::Text("已核对在用家具 %zu 件，抽屉 %zu 件。",scan.pieces.size(),scan.stock.pieces.size());
        else ImGui::Text("已核对在用家具 %zu 件。抽屉未核实，仅调配房内家具。",scan.pieces.size());
        if(search.running()){
            search.advance(1300);
            if(!search.running()&&search.ready){
                std::ostringstream line;
                line<<"MK_DECOR "<<world.slot<<" day="<<g_snapshot.game_day<<" placed="<<scan.pieces.size()
                    <<" stock="<<(scan.stock.valid?int(scan.stock.pieces.size()):-1)<<" steps="<<search.plan.size()
                    <<" source="<<int(today.decorSource);
                for(auto& h:search.plan)
                    line<<" ["<<h.item.key<<(h.item.rare?"*":"")<<" "<<(h.item.room.empty()?"drawer":h.item.room)
                        <<","<<h.item.x<<","<<h.item.y<<" -> "<<(h.to.empty()?"drawer":h.to)<<","<<h.x<<","<<h.y<<"]";
                Log(line.str());
            }
        }
        mkDecorSteps(scan,search,today.projected,selected);
    }
    ImGui::TreePop();
}
