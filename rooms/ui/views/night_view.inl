void MKSetHistory(const std::vector<mewkit::nights::Day>& days){
    namespace n=mewkit::nights;
    if(watch.goals.size()<2||!ImGui::TreeNode("组合留存 · 按幼猫核对"))return;
    ImGui::TextWrapped("按当前关注回看前夜同房亲本身上的组合，另查指定的主动与被动。每只幼猫分别核对，次晨才出现的项目不计入留存。只记录采样时已关注的项目，未见可能是缺记录。同项不能证明来源。");
    auto rows=n::setHistory(days,watch.goals,preferences);
    if(rows.empty())ImGui::TextDisabled("近 30 晚暂无可核对的组合。");
    for(int trial:{0,1}){
        std::set<std::pair<int,MKId>> born,held,seen;
        for(auto& row:rows)if(row.trial==trial){
            auto key=std::make_pair(row.day,row.child);
            seen.insert(key);
            if(row.complete())born.insert(key);
            if(row.retained())held.insert(key);
        }
        if(!seen.empty())ImGui::TextWrapped("%s   涉及幼猫 %zu   初见至少一套齐全 %zu   同一套次晨仍齐 %zu",
            trial?"有试验标记":"无试验标记",seen.size(),born.size(),held.size());
    }
    for(auto it=rows.rbegin();it!=rows.rend();++it){
        auto& r=*it;
        ImGui::Separator();
        auto source=!r.owners?std::string("双亲合计"):r.owners==3?std::string("双亲各自带齐"):
            "亲本 #"+std::to_string(r.parents[r.owners-1])+" 带齐";
        ImGui::TextWrapped("第 %d 天%s   幼猫 #%llu%s   %s   %s",r.day,r.trial?" · 试验":"",
            (unsigned long long)r.child,r.full?" 全 7":"",source.c_str(),mkSetTitle(r.keys).c_str());
        auto follow=r.follow==n::FollowUp::Pending?std::string("待次晨核对"):
            r.follow==n::FollowUp::Gap?std::string("日期、身份或试验标记不连续"):
            r.follow==n::FollowUp::Absent?std::string("次晨未在房内核对到"):
            r.retained()?std::string("次晨仍齐"):"次晨仍见   "+mkSetTitle(r.held);
        ImGui::TextWrapped("初见   %s   /   %s",r.complete()?"齐全":mkSetTitle(r.first).c_str(),follow.c_str());
    }
    ImGui::TreePop();
}
void MKNights(){
    namespace n=mewkit::nights;
    if(!mewkit::same_day::valid(slotName)||slotName!=mkNights.slot||world.slot!=slotName)return;
    if(mkNights.failed){ImGui::TextWrapped("跨夜记录读写失败，保留原文件。");return;}
    const auto& days=mkNights.days;
    if(days.empty()||days.back().last.day!=g_snapshot.game_day){
        ImGui::TextDisabled("等待两次一致的家园读数。");return;
    }
    if(days.size()==1){ImGui::TextDisabled("已记录今天。次日进入托管可核对新生猫。");return;}
    int nights[2]{},born[2]{},full[2]{},shared[2]{},missed=0;
    std::vector<n::Result> results;
    for(size_t j=1;j<days.size();++j){
        auto& before=days[j-1].last;auto& after=days[j].first;
        auto r=n::compare(before,after,j+1<days.size()?&days[j+1].first:nullptr);
        results.push_back(r);
        missed+=after.day-before.day-int(r.day!=0);
        if(!r.day)continue;
        int i=int(r.trial);++nights[i];born[i]+=r.born;full[i]+=r.full;shared[i]+=r.shared;
    }
    for(int i:{0,1})if(nights[i]){
        auto percent=born[i]?std::to_string(int(std::round(100.*full[i]/born[i])))+"%":"—";
        ImGui::TextWrapped("%s   %d 晚   核对幼猫 %d   全 7 %d（%s）   亲子关注同项 %d 只",
            i?"有试验标记":"无试验标记",nights[i],born[i],full[i],percent.c_str(),shared[i]);
    }
    if(missed)ImGui::TextDisabled("缺读或身份不符，跳过 %d 晚。",missed);
    MKSetHistory(days);
    if(ImGui::TreeNode("三代同项 · 孙代次晨复查")){
        ImGui::TextWrapped("只列连续观察到两次出生、亲本持续带有目标、孙代次晨仍有同项的路径。多条路径可指向同一只猫，不能据此确定技能来源。");
        auto paths=n::lineages(days);
        if(paths.empty())ImGui::TextDisabled("近 30 晚尚未核对到完整的三代记录。");
        for(auto i=paths.rbegin();i!=paths.rend();++i)
            ImGui::TextWrapped("第 %d 天%s   %s   #%llu → #%llu → #%llu%s",i->day,i->trial?" · 试验":"",
                MKTitle(i->key).c_str(),(unsigned long long)i->ancestor,(unsigned long long)i->parent,
                (unsigned long long)i->child,i->full?"   孙代全 7":"");
        ImGui::TreePop();
    }
    if(!ImGui::TreeNode("逐夜核对 · 最近 30 晚"))return;
    ImGui::TextWrapped("比较上日最后一次与次日首次稳定读数。仅计新见、双亲可核对的房内幼猫。亲子同项不能证明遗传。试验标记来自来猫来源文件，无法识别所有辅助改动。");
    auto pair=[](const n::Frame& a,const n::Parents& p,int count,const char* role){
        if(!p[0]||!p[1])return;
        ImGui::TextWrapped("%s #%llu × #%llu   %s   核对 %d 只",role,(unsigned long long)p[0],(unsigned long long)p[1],
            a.together(p)?"上次同房":"未确认同房",count);
    };
    for(size_t j=days.size()-1;j>0;--j){
        auto& a=days[j-1].last;auto& b=days[j].first;auto& r=results[j-1];
        ImGui::Separator();
        if(!r.day){ImGui::TextDisabled("第 %d → %d 天   无法连续核对",a.day,b.day);continue;}
        ImGui::TextWrapped("第 %d → %d 天%s   %d → %d 房   住户 %d → %d   食物 %d → %d",a.day,b.day,
            r.trial?" · 试验标记":"",a.houses,b.houses,a.residents(),b.residents(),a.food,b.food);
        pair(a,a.main,r.primary,"主");pair(a,a.backup,r.secondary,"副");
        if(!r.children.empty())ImGui::TextWrapped("全屋新增   %s",r.children.c_str());
        else ImGui::TextDisabled("未核对到新增幼猫。");
        if(r.unknown)ImGui::TextDisabled("双亲资料不足，另有 %d 只未计。",r.unknown);
        if(r.shared){
            if(r.rechecked)ImGui::TextWrapped("次晨仍见至少一项 %d / %d 只。未核对到也可能是已离家或取消关注。",r.held,r.shared);
            else ImGui::TextDisabled("尚无连续的次日读数可复查。");
        }
    }
    ImGui::TreePop();
}
bool MKBedCurrent(){
    if(mk.running||delivery.pending||mewkit::pipeOccupant(g_snapshot)||mkDate.paused()||
       world.slot!=slotName||profileDb!=g_snapshot.cat_database||!mkBed.current(g_snapshot))return false;
#ifndef MK_PANEL_TEST
    if(roomcats::NewbornBatchActive()||roomcats::HasPendingCatAction()||roomcats::HasPendingCatMove())return false;
#endif
    return true;
}
void MKBedtime(){
    auto& r=mkBed;auto& w=world;auto& a=today;
    if(MKButton("回到今日安排"))mkSection=0;
    ImGui::SameLine();
    if(MKButton("重新核对"))mkUpdate(true);
    ImGui::SameLine();
    if(MKButton("检查布置"))mkSection=4;
    ImGui::SameLine();
    if(MKButton("查看队伍"))mkSection=3;
    if(!MKBedCurrent()){
        ImGui::TextWrapped("正在等待稳定的家园资料。移出管道中的猫，等搬动或结算结束后重新核对。%s",a.problem.c_str());
        return;
    }
    if(!r.defenseKnown)ImGui::TextWrapped("守家状态未确认，先检查游戏内的倒计时。");
    else if(r.today)ImGui::TextWrapped("今天守家，无法直接过夜。%s   实际入箱 %d / 4，请手动开战。",w.boss.c_str(),r.places.returning);
    else if(r.tomorrow){
        ImGui::TextWrapped("守家倒计时 1 天   %s",w.boss.c_str());
        MKDefenseOutlook(true);
        if(a.tomorrow.checked&&r.guardGap)ImGui::TextWrapped("试排距四只还差 %d 只，出发前检查队伍。",r.guardGap);
    }else if(!w.boss.empty())ImGui::TextWrapped("守家倒计时 %d 天   %s",w.countdown,w.boss.c_str());
    else ImGui::TextUnformatted("当前没有守家倒计时。");
    if(!r.foodKnown)ImGui::TextWrapped("未读到存粮，请先在游戏内核对。");
    else{
        ImGui::TextWrapped("存粮 %d   在房活猫 %d   按每只预留一份还差 %d 份。仅作预算。",w.food,r.living,r.foodGap);
        if(a.remains)ImGui::TextWrapped("另有 %d 条死亡记录，按实际占位计入拥挤，不计口粮。",a.remains);
    }
    auto& f=r.places;
    ImGui::TextWrapped("独立亲本已到位 %d / %d 组   组外可用 %d 位   箱内返家预留 %d 位   幼猫预留 %d 位",
        f.breeders,r.planned,f.spare,f.returning,f.breeders*2);
    if(f.shortfall())ImGui::TextWrapped("维持独立房还差 %d 位，请补舒适或调整分房。",f.shortfall());
    ImGui::TextWrapped("按当前房效、每个已到位组预留两只幼猫估算。未计其他同房配对、返家后的房效变化和未执行的操作。");
    if(!mk.plans.empty()||!mk.selected.empty())ImGui::TextWrapped("有手动选择或待执行的搬动，请返回分房核对。");
    if(a.safe&&a.shifts)ImGui::TextWrapped("分房建议还有 %d 只未到位，当前按原房间计算。",a.shifts);
    if(!r.planned)ImGui::TextWrapped("今天没有独立繁育房方案。%s",a.problem.c_str());
    if(mewkit::clean::state.failed)ImGui::TextWrapped("清理失败，请手动清便后重新核对。");
    else if(mewkit::clean::state.once)ImGui::TextWrapped("清便请求待处理，请在清理后重新核对净舒适。");
    if(delivery.armed)ImGui::TextWrapped("已授权 NPC 投送。关闭面板后名单可能改变，请在托管结束后复查。");
    for(auto& [key,room]:r.rooms){
        auto& cap=w.rooms.at(key);auto& e=cap.sum;
        ImGui::Separator();
        ImGui::TextWrapped("%s   %d 只   净舒适 %g   刺激 %g   卫生 %g   突变 %g   吸引 %g   %s",
            mkDest(key).c_str(),cap.count,cap.net(),e.stim,e.health,e.evolution,e.appeal,e.suppress>0?"已禁繁":"未禁繁");
        if(room.group){
            auto& p=room.group==1?a.pair:room.group==3?a.additionalPairs.at(key):a.backup;
            ImGui::TextWrapped("%s   %s   %s",room.group==1?"主组":room.group==3?"并行组":"后备",mkTeam({p.a,p.b}).c_str(),
                room.matched?"两只已独住":e.suppress>0?"检查禁繁家具":"核对两只的位置、同住猫和房效");
        }
        if(room.otherA)ImGui::TextWrapped("%s   %s   若不希望繁育，请分开或摆禁繁家具。",
            room.kin?"同房近亲可能配对":"计划外同房配对候选",mkTeam({room.otherA,room.otherB}).c_str());
        if(room.uncertain)ImGui::TextWrapped("配对权重资料不全，能否配对待确认。");
        if(cap.count&&cap.net()<0)ImGui::TextWrapped("净舒适不足，先清便或减员。");
        if(e.risk>0)ImGui::TextWrapped("打架风险 %g，请检查家具。",e.risk);
        if(e.health<0)ImGui::TextWrapped("卫生偏低，建议补卫生。");
        if(e.health>10&&room.keepDisease)ImGui::TextWrapped("要保留目标疾病，建议把卫生降到 10 以内。");
        if(cap.count&&e.evolution!=0)ImGui::TextWrapped("存在突变房效，请确认住户适合留在这里。");
    }
}
