inline double passiveCheck(double stim){return std::clamp((5.+stim)/100.,0.,1.);}
// The parent's SkillShare II write and the ordinary passive draw share slot 0.
// Only compare clean pools. This is a placement heuristic, not a birth model.
inline void prioritizeChild(const RoomSnapshot& s,const Profiles& g,const World& w,const Options& cfg,Today& a){
    if(!allowNursery(cfg.uses,a.secondary)||!allowNursery(cfg.uses,a.nursery,true))return;
    const auto& key=a.priority;
    if(!a.safe||a.relief||!a.successor||!a.companion.empty()||a.secondary.empty()||a.nursery.empty()||
       a.nursery==a.secondary||a.secondGoal!=key||key.rfind("P/",0)!=0||key=="P/SKILLSHARE"||
       a.pair.fixed!=7||a.backup.fixed!=7)return;
    auto main=a.projected.at(a.nursery),child=a.projected.at(a.secondary);
    const auto oldMain=main,oldChild=child;
    bool shared=false,keepMain=false,keepChild=false;
    for(auto id:{a.pair.a,a.pair.b,a.backup.a,a.backup.b}){
        bool parent=id==a.pair.a||id==a.pair.b;
        auto& v=a.cats.at(id);
        if(v.dead||cfg.roomPins().count(id)||v.target!=(parent?a.nursery:a.secondary)||!w.aura.count(id))return;
        auto& x=g.at(id);
        for(auto& [k,lv]:x.skills)if(k.rfind("P/",0)==0&&k!=key&&k!="P/SKILLSHARE")return;
        if(id==a.successor&&!x.skills.count(key))return;
        if(x.skills.count("P/SKILLSHARE")&&x.skills.at("P/SKILLSHARE")==2&&x.skills.count(key)){
            if(!parent)return;
            shared=true;
        }
        (parent?keepMain:keepChild)|=v.preserveDisease;
        main.adjust(w.aura.at(id),parent?-1:1);
        child.adjust(w.aura.at(id),parent?1:-1);
    }
    // 'main' now houses the child and vice versa.
    if(!shared||!nurseryOK(main,keepChild)||!nurseryOK(child,keepMain)||child.sum.stim<0||
       passiveCheck(main.sum.stim)<=passiveCheck(oldChild.sum.stim))return;
    if(a.pair.measured()&&a.backup.measured()){
        auto score=[&](const Capacity& p,const Capacity& q){
            return a.pair.attempts(p.net())*a.pair.litter+
                a.backup.attempts(q.net())*a.backup.litter*passiveCheck(q.sum.stim);
        };
        if(score(child,main)<=score(oldMain,oldChild))return;
    }else if(child.net()<oldMain.net()||main.net()<oldChild.net())return;
    a.projected.at(a.nursery)=main;a.projected.at(a.secondary)=child;
    std::swap(a.nursery,a.secondary);
    for(auto id:{a.pair.a,a.pair.b})a.cats.at(id).target=a.nursery;
    for(auto id:{a.backup.a,a.backup.b})a.cats.at(id).target=a.secondary;
    a.shifts=0;
    for(auto& c:s.cats)if(a.cats.at(c.id).target!=c.location_key)++a.shifts;
    a.successorStim=true;
}
