#pragma once
#include <iomanip>
namespace mewkit::px {
// householdKey deliberately permits furniture movement. Once the arrangement
// is finished, the box decision is tied to the actual rooms and permissions.
inline std::string dispatchKey(const RoomSnapshot& s,const Profiles& g,const World& w){
    std::ostringstream key;
    key<<std::setprecision(17)<<" B "<<std::quoted(w.box);
    if(auto box=findPlace(s,w.box))key<<' '<<box->component<<' '<<box->generation;
    auto effects=[&](const Effects& e){
        key<<' '<<e.comfort<<' '<<e.stim<<' '<<e.health<<' '<<e.appeal
           <<' '<<e.suppress<<' '<<e.risk<<' '<<e.evolution;
    };
    for(const auto& [name,room]:w.rooms){
        key<<" R "<<name<<' '<<room.count;
        effects(room.sum);
    }
    for(const auto& c:s.cats)if(home(c.location_key)){
        if(!w.aura.count(c.id))return {};
        if(unreadable(c,g)){
            key<<" X"<<c.id<<' '<<c.location_key;
            effects(w.aura.at(c.id));continue;
        }
        const auto& v=g.at(c.id);
        key<<" C "<<c.id<<' '<<c.location_key<<' '<<w.canBox.count(c.id)<<' '
           <<c.details.age<<' '<<v.injuries<<' '<<v.slots<<' '<<v.fertility<<' '<<v.libido;
        effects(w.aura.at(c.id));
    }
    return key.str();
}

// Only explicit parent loans and the no-pair starter exception need a
// separate retained-census check. Never use this to re-rank a pureX team.
struct LoanGuard {
    std::map<Id,px_crew::Row> rows;
    px_crew::Pool before;
    std::set<Id> young;
    std::vector<std::pair<Id,Id>> lowPairs,donorPairs;
    LoanGuard(const RoomSnapshot& s,const Profiles& g,const World& w,const Today& a,bool track){
        Kinship kin{w.family};
        auto full=w.priorFull;
        for(const auto& c:s.cats)if(home(c.location_key)&&genetic7(c)==7)full.insert(c.id);
        auto founder=[&](Id id){
            auto it=w.family.find(id);
            return id&&it!=w.family.end()&&!it->second[0]&&!it->second[1];
        };
        for(const auto& c:s.cats)if(home(c.location_key)&&(!a.pure||a.pureKeep.count(c.id))){
            auto& r=rows[c.id];const auto& v=g.at(c.id);
            r.full=genetic7(c)==7;r.mask=sevenMask(c);
            r.adult=c.details.age>=2;r.fertile=eligible(c,v);
            r.healthy=!birthDefects(v)&&!v.slots;r.carrier=track&&v.has(twin);
            auto self=kin.estimate(c.id,c.id);r.f=self>=.5?2*self-1:-1;
            const auto& p=w.family.at(c.id);
            r.branch=branch_policy::ordinaryFounder(c,v)||(founder(p[0])&&full.count(p[1]))||
                     (founder(p[1])&&full.count(p[0]));
            if(r.carrier&&!v.aging){
                auto grown=c;if(!r.adult)grown.details.age=2;
                if(eligible(grown,v))young.insert(c.id);
            }
            before.add(r);
        }
        // A numerical reserve may contain only siblings or a single sex.
        // An optional loan must leave a real compatible pair if one existed.
        for(const auto& [i,x]:rows)if(x.fertile)for(const auto& [j,y]:rows)if(i<j&&y.fertile){
            if(!matchesPair(*findCat(s,i),g.at(i),*findCat(s,j),g.at(j)))continue;
            if(x.carrier||y.carrier)donorPairs.emplace_back(i,j);
            if(!pure_stock::healthyFull(genetic7(*findCat(s,i)),x.f,x.healthy)||
               !pure_stock::healthyFull(genetic7(*findCat(s,j)),y.f,y.healthy))continue;
            const auto f=kin.estimate(i,j);
            if(f>=0&&f<=.10)lowPairs.emplace_back(i,j);
        }
    }
    bool safe(const std::set<Id>& away)const{
        px_crew::Pool left;
        bool successor=young.empty();
        for(auto& [id,r]:rows)if(!away.count(id)){
            left.add(r);successor|=young.count(id)!=0;
        }
        auto remains=[&](const auto& pairs){
            return pairs.empty()||std::any_of(pairs.begin(),pairs.end(),[&](const auto& p){
                return !away.count(p.first)&&!away.count(p.second);
            });
        };
        return successor&&left.protects(before)&&remains(lowPairs)&&remains(donorPairs);
    }
};

inline BoxForecast forecastBox(const RoomSnapshot& s,const Profiles& g,World w,
                               const PlayerGoal& goal,Today& a){
    goal.prepare(w);
    // The independent forecast must use the same breeding stage and goal.
    // Keep its scratch context in this call, never in the host World.
    int carriers=0;bool aging=false;
    if(!goal.inherited&&goal.cfg.focus==twin)for(const auto& c:s.cats)
        if(home(c.location_key)&&g.at(c.id).has(twin)&&
           std::find(a.team.begin(),a.team.end(),c.id)==a.team.end()){
            ++carriers;aging=g.at(c.id).aging!=0;
        }
    Context ctx{goal.progress.stage(),goal.inherited,carriers==1&&aging};
    w.decision=&ctx;
    a.retained=a.supply;
    for(auto id:a.team){
        const auto& c=*findCat(s,id);
        if(eligible(c,g.at(id)))for(int j=0;j<7;j++)if(c.details.genetic[j]==7)
            if(--a.retained[j]==0)a.playerRisk=true;
    }
    a.purePreview=true;
    // The scratch census excludes the cats staying in place. The UI counts them.
    int stationary=0;
    for(const auto& [key,room]:w.rooms)stationary+=room.stationary;
    if(!stationary)return afterBox(s,g,w,goal.cfg,goal.goals,a);
    auto trial=a;
    trial.housed-=stationary;
    auto result=afterBox(s,g,w,goal.cfg,goal.goals,trial);
    if(result.residents)result.residents+=stationary;
    return result;
}

inline void dispatch(const RoomSnapshot& live,const Profiles& g,const World& actual,
                     const PlayerGoal& goal,Today& a,BoxForecast& post){
    PlanningHouse view(live,g,actual);
    const auto& s=view.cats;
    const auto& w=view.world;
    const auto& cfg=goal.cfg;
    const int n=cfg.pureParty;
    post={};a.playerExact=false;a.playerRisk=false;a.borrowed.clear();
    auto refuse=[&](std::string reason){
        a.team.clear();a.squad={};a.borrowed.clear();a.playerExact=false;
        post={};post.issue=std::move(reason);
    };
    if(n<1||n>4||!a.complete||a.remains||a.incoming||!w.effects||!w.resources||
       !w.defenseKnown||w.box.empty()||!findPlace(s,w.box)||returnCount(live,actual)||!a.mission.issue.empty())
        return refuse("无法核实出征条件，请检查家园、任务和出征箱。");
    if(!w.boss.empty()&&w.countdown<=1)return refuse("临近守家，暂停自动选猫。");
    const bool starter=!a.pure&&!a.pair.a&&PlayerGoal::noPair(s,g);
    if(starter){
        // Keep the existing no-pair exception. Its own nomination is never
        // allowed to bypass the remaining-household protections.
        auto options=cfg;
        px2::protectSources(s,g,goal.history.targets.goals,options);
        a.team=chooseOuting(s,g,w,options,goal.goals).team;
    }else if(!a.pure||!a.purePreview||!a.safe||!a.pair.a)
        return refuse("当前繁育方案无法安全出征，请检查分房。");

    std::set<Id> parents,away;
    std::vector<Id> loans;
    auto addPair=[&](Id i,Id j){
        for(auto id:{i,j})if(id&&parents.insert(id).second)loans.push_back(id);
    };
    addPair(a.backup.a,a.backup.b);
    for(auto& [room,p]:a.additionalPairs)addPair(p.a,p.b);
    addPair(a.pair.a,a.pair.b);
    for(auto id:a.team)if(!canDepart(s,g,w,cfg,a,id)||parents.count(id)||
        (!starter&&!a.pureKeep.count(id))||!away.insert(id).second)
        return refuse("出征资格或亲本已变化，请重新选猫。");
    if(int(away.size())>n||!departures(live,actual,a,away).conflict.empty())
        return refuse("出征后房间不安全，请先检查家园。");
    const int regular=int(a.team.size());
    bool solePair=false;
    auto shortTeam=[&](){
        auto note="可安全出征 "+std::to_string(regular)+" / "+std::to_string(n)+" 只。";
        if(solePair)note+="需保留仅有的一对低亲缘合格全 7 亲本。";
        else if(!parents.empty()){
            note+="当晚亲本 "+std::to_string(parents.size())+" 只。";
            if(!cfg.allowBorrow)note+="已关闭借用亲本。";
        }
        refuse(note+(regular?"请调低人数或等待后备猫成年。":"请等待后备猫成年或检查入箱条件。"));
    };
    if(starter){
        if(regular<n)return shortTeam();
        if(regular>=a.housed||!LoanGuard(s,g,w,a,!goal.cfg.focus.empty()).safe(away))
            return refuse("开荒期需要保留家猫和关键血线，请调低人数。");
    }else if(regular<n){
        if(!cfg.allowBorrow)return shortTeam();
        LoanGuard guard(s,g,w,a,!goal.cfg.focus.empty());
        // Explain only a constraint verified in the retained census.
        if(parents.size()==2&&guard.lowPairs.size()==1){
            const auto& pair=guard.lowPairs.front();
            solePair=parents.count(pair.first)&&parents.count(pair.second);
        }
        for(auto id:loans){
            if(!canDepart(s,g,w,cfg,a,id)||!guard.rows.count(id)||a.essential.count(id)||
               branch_policy::fixedResident(*findCat(s,id),g.at(id),w,cfg)||
               std::find(a.homeSupport.begin(),a.homeSupport.end(),id)!=a.homeSupport.end())continue;
            const auto& row=guard.rows.at(id);
            if(row.carrier&&(!a.partBackups||px_crew::blocked(row,a.pureStable,goal.inherited,
                                                              a.purePairs,guard.before,goal.inherited)))continue;
            away.insert(id);
            if(!guard.safe(away)||!departures(live,actual,a,away).conflict.empty()){
                away.erase(id);continue;
            }
            a.borrowed.push_back(id);a.team.push_back(id);
            if(int(a.team.size())==n)break;
        }
        if(int(a.team.size())!=n)return shortTeam();
    }
    if(int(a.team.size())>=a.housed)return refuse("出征后需要留有家猫，请调低人数。");
    if(!goal.history.targets.goals.empty()){
        auto stay=a.pureKeep;
        for(auto id:a.team)stay.erase(id);
        if(!px2::preserves(s,g,goal.history.targets.goals,stay,goal.history.active))
            return refuse("需要保留选定变异的供体，请等待后备猫成年。");
    }
    post=forecastBox(s,g,w,goal,a);
    if(!a.borrowed.empty()&&(!post.safe||!post.issue.empty()||post.added!=n||!post.main.a))
        return shortTeam();
    a.playerRisk|=a.holdBox||!post.issue.empty()||!post.safe||post.added!=n;
    a.squad=selectTeam({},a.team,a.cats,{},{},a.emphasis());
    a.playerExact=true;
}
} // namespace mewkit::px
