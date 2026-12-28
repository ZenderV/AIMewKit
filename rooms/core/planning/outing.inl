// Forecast the next independent planning pass. Do not put staged occupants
// into the current room plan or use the forecast as a movement instruction.
struct BoxForecast {
    int added=0,residents=0,shifts=0,gap=0;
    bool safe=false,relief=false,changed=false,hungry=false;
    CapacityForecast beds;
    Pair main,backup;
    std::string primary,secondary,issue,reason;
    std::array<Id,4> keep{};
    std::map<Id,std::string> moves;
};
inline BoxForecast afterBox(const RoomSnapshot& s,const Profiles& genes,const World& w,
                            const Options& cfg,const std::set<std::string>& goals,const Today& a){
    BoxForecast out;
    int party=4;
#ifdef MK_PLAYER
    if(a.purePreview)party=std::clamp(cfg.pureParty,1,4);
#endif
    if(!a.complete||int(a.team.size())!=party||!w.effects||!w.defenseKnown||w.box.empty()||
       !a.mission.issue.empty()||returnCount(s,w)>=party)return out;
    std::set<Id> team(a.team.begin(),a.team.end());
    auto stop=[&](const char* why){out.issue=why;return out;};
    auto leave=departures(s,w,a,team);
    if(int(team.size())!=party||!leave.conflict.empty())return stop("入箱后房间效果或成员冲突");
    auto boxed=s;
    auto next=w;
    next.rooms=std::move(leave.rooms);
    auto dest=findPlace(s,w.box);
    for(auto& c:boxed.cats)if(team.count(c.id)&&c.location_key!=w.box){
        if(!home(c.location_key)||!w.canBox.count(c.id)||cfg.locked.count(c.id))
            return stop("入箱资格有变化");
        c.location_key=w.box;
        if(dest)c.location=dest->component;
        next.aura.erase(c.id);next.canGive.erase(c.id);
        ++out.added;
    }
    if(returnCount(boxed,next)!=party||!out.added)return stop("入箱后的队员数不符");
    next.canBox.clear();
    auto b=planHouse(boxed,genes,next,cfg,goals);
    if(!b.complete||std::set<Id>(b.team.begin(),b.team.end())!=team||b.housed+out.added!=a.housed||
       b.supply!=a.retained||!b.mission.issue.empty())return stop("入箱后名单、任务或留家单项 7 不符");
    if(a.graduate&&!a.graduateBoxed&&(!b.graduateBoxed||b.graduate!=a.graduate||!b.graduateKeep[0]))
        return stop("入箱后无法保留两组毕业猫亲本");
    for(auto& [key,line]:a.lines)if(!line.partners.empty()&&
       (!b.lines.count(key)||b.lines.at(key).partners.empty()))return stop("入箱后关注目标失去可配亲本");
    for(auto& [keys,line]:a.sharedTargets)if(!line.partners.empty()){
        // Rebuild from current carriers, including a strict superset that
        // may now be the only surviving combination.
        if(keys.empty()||!b.lines.count(keys.front()))return stop("入箱后同猫组合失去可配亲本");
        auto& possible=b.lines.at(keys.front()).partners;
        bool viable=false;
        for(auto& [id,mates]:possible)if(hasSet(genes.at(id),keys)){viable=true;break;}
        if(!viable)return stop("入箱后同猫组合失去可配亲本");
    }
    if(a.combinedPairs&&(!b.combinedPairs||a.breedingAlternate!=b.breedingAlternate))
        return stop("入箱后指定组合无法同配");
    if(a.sevens.mask&~b.sevens.mask)return stop("入箱后单项 7 失去可配亲本");
    out.keep=b.graduateKeep;
    out.residents=b.housed;out.safe=b.safe;out.relief=b.relief;
#ifdef MK_PLAYER
    // No mating layout is necessary for a starter roster with no pair.
    // The departure above has already checked all native room effects.
    if(a.purePreview&&!a.pure&&!a.pair.a&&!b.pair.a&&b.housed>0&&
       !a.remains&&!b.remains&&!w.defense()&&w.resources&&
       std::all_of(next.rooms.begin(),next.rooms.end(),[](const auto& it){
           auto& r=it.second;return !r.count||(compatible(r,false)&&r.stress()<=0);
       }))out.safe=true;
#endif
    out.hungry=b.safe&&b.shifts&&!b.relief&&(!w.resources||w.food<b.housed);
    out.beds=forecast(boxed,next,b);
    out.main=b.pair;out.backup=b.backup;
    out.gap=b.parallelGap;
    out.reason=b.problem.empty()?b.parallelNote:b.problem;
    if(b.safe){
        out.primary=b.nursery;out.secondary=b.secondary;
        for(auto& c:boxed.cats){
            auto& target=b.cats.at(c.id).target;
            if(target==c.location_key)continue;
            if(team.count(c.id)||!home(c.location_key)||!home(target)||cfg.roomPins().count(c.id)||b.cats.at(c.id).dead)
                return stop("入箱后分房与受保护的位置冲突");
            out.moves[c.id]=target;
        }
        out.shifts=int(out.moves.size());
        if(out.shifts!=b.shifts)return stop("入箱后分房数量不符");
    }
    out.changed=a.pair.a!=b.pair.a||a.pair.b!=b.pair.b||a.backup.a!=b.backup.a||a.backup.b!=b.backup.b||
        a.safe!=b.safe||a.nursery!=out.primary||a.secondary!=out.secondary||a.shifts!=out.shifts;
    return out;
}
// A departure can be safe now but leave too little room health after the
// parents also move out. Check the real second planning pass before settling
// on four. Staged passes call planHouse directly and never search recursively.
inline Today chooseOuting(const RoomSnapshot& s,const Profiles& genes,const World& w,
                     const Options& cfg,const std::set<std::string>& goals,BoxForecast* preview=nullptr){
    auto initial=planHouse(s,genes,w,cfg,goals);
#ifdef MK_PLAYER
    if(!initial.pure&&!initial.pair.a&&!initial.remains&&initial.complete&&w.effects&&w.resources&&
       w.defenseKnown&&!w.defense()&&!returnCount(s,w)&&(w.boss.empty()||w.countdown>1)){
        auto options=initial.team;
        initial.team.clear();initial.retained=initial.supply;initial.purePreview=true;
        for(auto id:options){
            if(int(initial.team.size())>=cfg.pureParty||int(initial.team.size())+1>=initial.housed)break;
            auto c=findCat(s,id);if(!c||!genes.count(id)||cfg.locked.count(id)||!w.canBox.count(id))continue;
            auto& v=genes.at(id);
            if(!v.seed||v.seed==UINT64_MAX||v.retired||v.banned||v.injuries||c->details.age<2||
               !v.gearKnown||!v.worn.empty()||v.has("D/EternalYouth")||initial.cats.at(id).preserveDisease)continue;
            auto left=initial.retained;bool ok=true;
            if(eligible(*c,v))for(int j=0;j<7;++j)if(c->details.genetic[j]==7&&--left[j]<1)ok=false;
            if(ok){initial.retained=left;initial.team.push_back(id);}
        }
        initial.squad=selectTeam({},initial.team,initial.cats,{},{},initial.emphasis());
    }
#endif
#ifdef MK_BETA_PURE
    if(initial.purePreview){
        if(preview)*preview=afterBox(s,genes,w,cfg,goals,initial);
        return initial;
    }
#endif
    const bool check=initial.complete&&initial.safe&&!initial.relief&&!initial.nursery.empty()&&
        initial.team.size()==4&&w.resources&&w.food>=initial.housed&&returnCount(s,w)<4;
    if(!check&&!preview)return initial;
    auto post=afterBox(s,genes,w,cfg,goals,initial);
    auto independent=[](const BoxForecast& b){
        return b.added&&b.issue.empty()&&b.safe&&!b.relief&&!b.primary.empty();
    };
    if(!check||!post.issue.empty()||!post.added||independent(post)){
        if(preview)*preview=std::move(post);
        return initial;
    }
    // Every different squad omits at least one non-fixed member. Exclude
    // candidates from the native eligibility copy, never lock or move them.
    // Try single exclusions before combinations. Preserve the mission,
    // manual seats, graduation preference and its kinship ordering.
    const size_t limit=s.cats.size()<=24?24:s.cats.size()<=48?8:4;
    std::set<Id> fixed;
    for(auto& c:s.cats)if(c.location_key==w.box)fixed.insert(c.id);
    std::set<std::set<Id>> seen,teams;
    std::vector<std::set<Id>> queue;
    bool limited=false;
    auto expand=[&](const std::set<Id>& omitted,const Today& plan){
        for(auto id:plan.team)if(!fixed.count(id)&&w.canBox.count(id)){
            auto more=omitted;more.insert(id);
            if(!seen.insert(more).second)continue;
            if(queue.size()<limit)queue.push_back(std::move(more));else limited=true;
        }
    };
    expand({},initial);
    auto better=[&](const Today& a,const Today& b){
        if(b.team.empty())return true;
        if(cfg.fieldGraduate&&bool(a.graduate)!=bool(b.graduate))return bool(a.graduate);
        if(cfg.balanceLines&&a.graduate&&b.graduate){
            auto risk=[](const Today& p){
                return std::make_pair(std::max(p.graduateF[0],p.graduateF[1]),p.graduateF[0]+p.graduateF[1]);
            };
            if(risk(a)!=risk(b))return risk(a)<risk(b);
        }
        return a.squad.betterThan(b.squad);
    };
    Today best;BoxForecast next;
    for(size_t i=0;i<queue.size();++i){
        auto omitted=queue[i];auto eligible=w;
        for(auto id:omitted)eligible.canBox.erase(id);
        auto trial=planHouse(s,genes,eligible,cfg,goals);
        if(trial.team.size()!=4||!trial.complete||!trial.mission.issue.empty())continue;
        // An identical team reached by another branch still needs expanding
        // because that branch has different exclusions.
        std::set<Id> ids(trial.team.begin(),trial.team.end());
        if(!std::includes(ids.begin(),ids.end(),fixed.begin(),fixed.end()))continue;
        const bool exploring=trial.explorer&&std::find(initial.team.begin(),initial.team.end(),trial.explorer)!=initial.team.end();
        if(teams.insert(ids).second&&!exploring&&trial.safe&&!trial.relief&&!trial.nursery.empty()&&better(trial,best)){
            auto checkPost=afterBox(s,genes,w,cfg,goals,trial);
            if(independent(checkPost)){
                best=std::move(trial);next=std::move(checkPost);
                if(!cfg.fieldGraduate)continue;
                expand(omitted,best);continue;
            }
        }
        expand(omitted,trial);
    }
    if(!best.team.empty()){
        for(auto id:initial.team)if(std::find(best.team.begin(),best.team.end(),id)==best.team.end()){
            best.homeSupport.push_back(id);
            auto& v=best.cats.at(id);
            if(!v.reserve){v.reserve=true;v.role="留家维持分房";}
        }
        best.departureNote+="原队入箱后无法独立安置主组，已重选队员。";
        initial=std::move(best);post=std::move(next);
    }else{
        initial.holdBox=!w.defense();
        initial.departureNote+=initial.holdBox?"入箱后主组将失去独立房，暂停补队，仍可分房。":
            "守家优先补队。入箱后主组无法独住，战后请复核。";
    }
    initial.boxTrials=int(queue.size());initial.boxSearchLimited=limited;
    if(limited)initial.departureNote+=" 已检查 "+std::to_string(queue.size())+" 种排除方案，仍有候选未试。";
    if(preview)*preview=std::move(post);
    return initial;
}
