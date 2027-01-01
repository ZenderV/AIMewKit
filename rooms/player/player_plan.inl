inline std::string playerReleaseWarning(const Cat& c,const Genes& v){
    std::string note;
    if(c.parents.valid&&!c.parents.ids[0]&&!c.parents.ids[1]&&!branch_policy::ordinaryFounder(c,v))note="特殊来猫";
    if(v.has("D/EternalYouth"))note+=note.empty()?"永久幼猫":"、永久幼猫";
    if(v.banned)note+=note.empty()?"禁育":"、禁育";
    return note;
}

// The roster floor is measured BEFORE departure. It is never subtracted
// from the native pool, and never changes the player's requested party size.
inline bool playerConsent(const Today& a,const Options& cfg,const World& w){
    return w.food<a.housed||a.housed<cfg.minRoster||!a.borrowed.empty()||a.playerRisk;
}
inline void playerOffer(const RoomSnapshot& s,const Profiles& genes,const World& w,const Options& cfg,
                        const std::set<std::string>& goals,Today& a,BoxForecast& post){
    const int n=cfg.pureParty;
    if(!a.complete||a.remains||!w.effects||!w.resources||!w.defenseKnown||w.defense()||
       w.box.empty()||returnCount(s,w)||n<1||n>4)return;
    const auto planned=a.team;
    auto parent=[&](Id id){
        if(id==a.pair.a||id==a.pair.b)return 2;
        if(id==a.backup.a||id==a.backup.b)return 1;
        for(const auto& entry:a.additionalPairs)if(id==entry.second.a||id==entry.second.b)return 1;
        return 0;
    };
    std::vector<Id> pool;
    for(const auto& c:s.cats){
        Id id=c.id;
        if(!home(c.location_key)||!c.active||c.record_only||!c.details.valid||c.details.age<2||
           !w.canBox.count(id)||cfg.locked.count(id)||!genes.count(id)||!a.cats.count(id)||
           !w.rooms.count(c.location_key)||!w.aura.count(id))continue;
        const auto& v=genes.at(id);
        if(!v.complete||v.dead||!v.seed||v.seed==UINT64_MAX||v.retired||v.banned||
           v.has("D/EternalYouth")||(!cfg.allowBorrow&&parent(id)))continue;
        pool.push_back(id);
    }
    auto preferred=[&](Id id){return std::find(planned.begin(),planned.end(),id)!=planned.end();};
    auto rank=[&](Id id){
        const auto& g=genes.at(id);const auto& v=a.cats.at(id);
        return std::make_tuple(-parent(id),preferred(id),!g.injuries,!v.preserveDisease,
            !a.essential.count(id),v.power,id);
    };
    std::stable_sort(pool.begin(),pool.end(),[&](Id x,Id y){return rank(x)>rank(y);});
    a.team.clear();a.borrowed.clear();a.playerExact=false;a.playerRisk=false;post={};
    if(int(pool.size())<n){
        post.issue="当前可入箱 "+std::to_string(pool.size())+" / "+std::to_string(n)+
            " 只，请调低人数。锁猫、退休猫、幼猫和游戏禁止入箱的猫不可选。";
        if(!cfg.allowBorrow)post.issue+=" 已关闭借用亲本。";
        return;
    }
    a.team.assign(pool.begin(),pool.begin()+n);
    a.retained=a.supply;
    for(Id id:a.team){
        const auto& g=genes.at(id);auto c=findCat(s,id);
        if(parent(id))a.borrowed.push_back(id);
        if(g.injuries||a.cats.at(id).preserveDisease||a.essential.count(id))a.playerRisk=true;
        if(c&&eligible(*c,g))for(int j=0;j<7;++j)if(c->details.genetic[j]==7){
            if(--a.retained[j]==0)a.playerRisk=true;
        }
    }
    a.squad=selectTeam({},a.team,a.cats,{},{},a.emphasis());
    a.purePreview=true;a.playerExact=true;
    // Forecast breeding consequences for the warning. Native slot and
    // identity checks remain mandatory even after the player confirms.
    post=afterBox(s,genes,w,cfg,goals,a);
    a.playerRisk|=a.holdBox||!post.issue.empty()||!post.safe||post.added!=n||
        !a.mission.issue.empty()||(!w.boss.empty()&&w.countdown<=1);
}
inline std::string playerStage(const Today& a,const Options& cfg){
    if(cfg.minRoster>0&&a.housed<=cfg.minRoster){
        std::string status="种群积累期 · 在家 "+std::to_string(a.housed)+"/"+std::to_string(cfg.minRoster)+" 只 · 暂停自动投送";
        if(a.pure&&int(a.pureKeep.size())<a.housed)status+="。留猫预算不足，请检查口粮和幼猫、归队空位";
        return status;
    }
    return std::string(a.pureStable?"稳定繁育期":"培育期")+" · 在家 "+std::to_string(a.housed)+" 只 · "+
        (cfg.minRoster?"至少留 "+std::to_string(cfg.minRoster)+" 只":"留猫下限已关闭");
}
inline std::string playerObstacle(const Today& a,const World& w){
    std::string msg;
    if(w.food<a.housed)msg="食物不足 "+std::to_string(w.food)+"/"+std::to_string(a.housed)+"，请补粮。";
    int crowded=0;
    for(const auto& item:w.rooms)if(item.second.count&&item.second.net()<0)++crowded;
    if(crowded)msg+=std::to_string(crowded)+" 间房舒适度不足，请腾出空间或增加舒适度。";
    if(!msg.empty())return msg;
    if(!a.safe)return "房间无法安全布置，请检查空位、房间效果。";
    if(!a.pair.a)return "未找到合适亲本，请检查成年猫、亲缘和繁殖条件。";
    return "当前配对无法完成分房，请检查可用房间和猫咪状态。";
}
