// Included by assistant.hpp. Forecast the countdown of one from the current
// roster. No claim about tomorrow's survivors, ages or live box eligibility.
inline DefenseOutlook defenseOutlook(const RoomSnapshot& s,const Profiles& genes,const World& w,
                                    const Options& cfg,const std::set<std::string>& goals,const Today& a){
    DefenseOutlook out;
    if(!w.defenseKnown||w.boss.empty()||w.countdown!=1)return out;
    out.due=true;
    auto stop=[&](const char* why){out.reason=why;return out;};
    if(!s.valid||!s.in_house||s.suspended||!a.complete||!w.effects||w.box.empty())
        return stop("住户、房效或出征箱资料未确认");
    auto staged=s;
    auto next=w;
    next.countdown=0;
    next.canBox.clear();
    out.staged=a.team.size()==4&&!a.holdBox&&a.mission.issue.empty()&&returnCount(s,w)<4;
    std::set<Id> away;
    if(out.staged)away.insert(a.team.begin(),a.team.end());
    for(auto& c:s.cats)if(c.location_key==w.box)away.insert(c.id);
    if(away.size()>4||(out.staged&&away.size()!=4))return stop("待出征成员有变化");
    auto left=departures(s,w,a,away);
    if(!left.conflict.empty())return stop("出征后房效未通过核对");
    next.rooms=std::move(left.rooms);
    // The outgoing four must not become fixed seats in the second battle.
    auto& cats=staged.cats;
    cats.erase(std::remove_if(cats.begin(),cats.end(),[&](const Cat& c){return away.count(c.id);}),cats.end());
    for(auto id:away){next.aura.erase(id);next.canGive.erase(id);}
    auto keepOut=[&](Id id){
        auto& v=a.cats.at(id);
        return (v.reserve&&std::find(a.guard.begin(),a.guard.end(),id)==a.guard.end())||
            id==a.explorer||cfg.locked.count(id)||std::find(a.graduateKeep.begin(),a.graduateKeep.end(),id)!=a.graduateKeep.end();
    };
    for(auto& c:cats)if(home(c.location_key)){
        if(!a.cats.count(c.id)||!genes.count(c.id))return stop("留家名单不全");
        auto& g=genes.at(c.id);
        if(!c.active||c.record_only||!g.complete||g.dead||g.defended||c.details.age<=1||
           g.has("D/EternalYouth")||!g.gains.empty()||keepOut(c.id))continue;
        if(!next.rooms.count(c.location_key)||!next.aura.count(c.id))return stop("缺少留家房效");
        if(next.rooms.at(c.location_key).sum.evolution!=0)continue;
        next.canBox.insert(c.id);
    }
    auto options=cfg;
    options.explore=options.fieldGraduate=false;
    // The explorer can still contribute its current aura, but must not
    // become the only remaining mate after the second team departs.
    if(a.explorer)options.locked.insert(a.explorer);
    auto b=planHouse(staged,genes,next,options,goals);
    if(!b.complete||!b.squad.valid||b.team.size()>4||b.team.size()!=size_t(b.squad.size)||
       !b.keepsBreeders(b.squad)||!departures(staged,next,b,{b.team.begin(),b.team.end()}).conflict.empty())
        return stop("剩余队伍或房效无法核对");
    out.team=b.team;out.squad=b.squad;
    for(auto id:b.team){
        if(!next.canBox.count(id))return stop("试排成员不在留家名单");
        out.retired+=genes.at(id).retired;
        if(!genes.at(id).retired)out.provisional.push_back(id);
    }
    // Includes the remaining last mates and scarce traits after this second
    // team leaves. These holds apply only to the present day's donation pass.
    for(auto& [id,v]:b.cats)if(v.reserve&&!v.dead)out.keep.insert(id);
    if(out.provisional.empty())out.veterans=out.team;
    else{
        // An ordinary day has no native oracle for tomorrow's box. Also
        // solve with retirees only, including reserves outside the top four.
        auto strict=next;
        for(auto id:next.canBox)if(!genes.at(id).retired)strict.canBox.erase(id);
        auto alt=planHouse(staged,genes,strict,options,goals);
        if(!alt.complete||!alt.squad.valid||!alt.keepsBreeders(alt.squad)||
           !departures(staged,strict,alt,{alt.team.begin(),alt.team.end()}).conflict.empty())
            return stop("退休队伍的房效或留种待核对");
        out.veterans=alt.team;
        for(auto id:alt.team)if(!strict.canBox.count(id))return stop("退休队伍成员有变化");
        for(auto& [id,v]:alt.cats)if(v.reserve&&!v.dead)out.keep.insert(id);
    }
    out.checked=true;
    out.reason=b.departureNote;
    return out;
}
inline Today propose(const RoomSnapshot& s,const Profiles& genes,const World& w,
                     const Options& cfg,const std::set<std::string>& goals,BoxForecast* preview=nullptr){
    if(!w.defenseKnown||w.boss.empty()||w.countdown!=1)return chooseOuting(s,genes,w,cfg,goals,preview);
    BoxForecast post;
    auto a=chooseOuting(s,genes,w,cfg,goals,&post);
    a.tomorrow=defenseOutlook(s,genes,w,cfg,goals,a);
    const auto initial=a.tomorrow.team.size();
    int tried=0;
    if(a.tomorrow.checked&&initial<4&&a.tomorrow.staged&&post.issue.empty()&&post.added){
        // At most one exclusion per non-fixed seat. Do not trade a mission,
        // graduation choice or an independent nursery for an uncertain slot.
        const auto original=a.team;
        const int initialGap=post.beds.shortfall();
        const bool protectMain=post.safe&&!post.relief&&!post.primary.empty();
        const bool protectSecond=!post.secondary.empty();
        std::set<std::set<Id>> seen;
        for(auto id:original){
            if(!w.canBox.count(id)||id==a.graduate)continue;
            auto eligible=w;eligible.canBox.erase(id);
            auto trial=planHouse(s,genes,eligible,cfg,goals);
            ++tried;
            if(!trial.complete||trial.team.size()!=4||!trial.mission.issue.empty()||
               trial.graduate!=a.graduate||trial.explorer!=a.explorer||
               !seen.emplace(trial.team.begin(),trial.team.end()).second)continue;
            auto check=afterBox(s,genes,w,cfg,goals,trial);
            if(!check.issue.empty()||!check.added||(protectMain&&(!check.safe||check.relief||check.primary.empty()))||
               (protectSecond&&check.secondary.empty())||check.beds.shortfall()>initialGap)continue;
            trial.tomorrow=defenseOutlook(s,genes,w,cfg,goals,trial);
            auto seats=trial.tomorrow.team.size();
            if(!trial.tomorrow.checked||seats<=initial||seats<a.tomorrow.team.size()||
               (seats==a.tomorrow.team.size()&&!trial.squad.betterThan(a.squad)))continue;
            trial.tomorrow.swapped=true;
            a=std::move(trial);post=std::move(check);
        }
    }
    auto& d=a.tomorrow;
    d.trials=tried;d.original=int(initial);
    if(d.swapped)a.departureNote+="已调整出征人选，增加明日守家可用席位。";
    if(d.checked)for(auto id:d.keep){
        auto& v=a.cats.at(id);
        if(!v.reserve){
            v.reserve=true;
            v.role=std::find(d.team.begin(),d.team.end(),id)!=d.team.end()?"明日守家试排":
                std::find(d.veterans.begin(),d.veterans.end(),id)!=d.veterans.end()?"退休替补":"明日守家留种";
        }
    }
    if(preview)*preview=std::move(post);
    return a;
}
