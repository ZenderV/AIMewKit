#pragma once
#include "player_px_state.hpp"
#include "px2_policy.hpp"

// One actual household, one click. Execution, confirmation and receipts remain
// in the host. Never keep a pointer to the planner's call-local Context.
namespace mewkit::px {
// Filter only the private planner input. Keep the live roster, aura totals,
// slot identity and move receipts intact. Never invent a seed or parent.
struct PlanningHouse {
    RoomSnapshot subset;
    World budget;
    std::set<Id> skipped;
    const RoomSnapshot& cats;
    const World& world;

    PlanningHouse(const RoomSnapshot& s,const Profiles& g,const World& w)
        :cats(filter(s,g,w)),world(skipped.empty()?w:budget){}

    const RoomSnapshot& filter(const RoomSnapshot& s,const Profiles& g,const World& w){
        for(const auto& c:s.cats)if(unreadable(c,g))skipped.insert(c.id);
        if(skipped.empty())return s;
        subset=s;budget=w;
        auto omit=[&](const Cat& c){
            if(!skipped.count(c.id))return false;
            if(home(c.location_key)&&budget.rooms.count(c.location_key)){
                auto& cap=budget.rooms.at(c.location_key);
                --cap.count;++cap.stationary;
                budget.food=std::max(0,budget.food-1);
            }
            return true;
        };
        auto& list=subset.cats;
        list.erase(std::remove_if(list.begin(),list.end(),omit),list.end());
        return subset;
    }
    void restore(const RoomSnapshot& s,Today& plan)const{
        if(skipped.empty())return;
        for(const auto& c:s.cats)if(skipped.count(c.id)){
            auto& row=plan.cats[c.id];
            row.target=c.location_key;row.reserve=true;row.role="资料不全，原位保留";
            if(home(c.location_key)){
                ++plan.housed;
                plan.pureKeep.insert(c.id);
            }
        }
        for(auto& [key,cap]:plan.projected){
            cap.count+=cap.stationary;cap.stationary=0;
        }
    }
};

struct PlayerGoal {
    Options cfg;
    std::set<std::string> goals;
    Progress progress;
    bool inherited=false;
    const History& history;
    static bool noPair(const RoomSnapshot& s,const Profiles& genes){
        std::vector<const Cat*> adults;
        for(const auto& c:s.cats)if(home(c.location_key)&&eligible(c,genes.at(c.id))){
            for(auto mate:adults)
                if(matchesPair(c,genes.at(c.id),*mate,genes.at(mate->id)))return false;
            adults.push_back(&c);
        }
        return true;
    }
    bool combined()const{return history.active&&(history.explore||!history.targets.goals.empty());}
    PlayerGoal(const PlayerStudy& study,const Options& options):cfg(options),progress(study.record.progress()),history(study.record.history){
        const bool active=study.record.twins&&study.facts.carriers>0;
        cfg.focus=active?twin:"";
        if(active)goals.insert(twin);
        inherited=active&&study.record.inherited>=0;
        // Admission has already finished. Do not plan a second admission.
        cfg.autoAdmit=false;
    }
    void prepare(World& w)const{
        w.visitorId=0;w.outside.clear();w.entryRooms.clear();
        w.transmittedParts.erase(twin);
        if(inherited)w.transmittedParts.insert(twin);
    }
    Decision decide(const RoomSnapshot& s,const Profiles& genes,World w,bool box=true)const{
        prepare(w);
        // A player can go out to get food. Only the box preview budgets for
        // all current residents. Arrangement and risk checks use actual food.
        if(box){
            int residents=0;
            for(const auto& c:s.cats)if(home(c.location_key))++residents;
            w.food=std::max(w.food,residents);
        }
        auto options=cfg;
        const auto& sel=history.targets;
        if(combined()&&!(box&&noPair(s,genes))){
            options.tenTargets=sel.goals.size()==10;
            options.trip=box?Options::Trip::Suggest:
                history.returned==s.game_day?Options::Trip::Returned:Options::Trip::Stay;
            if(options.trip==Options::Trip::Returned)options.pureExtra=0;
            for(auto& [key,room]:w.rooms)room.tenRoom=room.sum.evolution>0?-1:0;
            auto lab=history.explore?px2::explorationRoom(w):std::string{};
            if(!lab.empty())w.rooms.at(lab).tenRoom=1;
            bool production=px2::boostProduction(s,genes,w,options.tenTargets,
                history.firstFullTrip>=0&&history.firstFullTrip<s.game_day);
            auto result=px2::propose(s,genes,w,options,sel.goals,sel.inherited,progress,production);
            if(!result.valid)return {};
            return std::move(result.decision);
        }
        if(history.active)for(auto& [key,room]:w.rooms)
            if(room.sum.evolution>0)room.tenRoom=-1;
        px2::protectSources(s,genes,sel.goals,options);
        return calculate(s,genes,std::move(w),options,goals,progress);
    }
};

enum class LiveStatus { Waiting, Ready, Changed, NoPlan, Unsafe };

inline bool validInputs(const PlayerStudy& study,const RoomSnapshot& s,const Profiles& genes,
                        const World& w,Id menu){
    if(!study.matches(s,w.slot,menu)||!same_day::valid(w.slot)||!w.effects||!w.resources||
       !w.defenseKnown||w.defense()||w.rooms.empty()||pipeOccupant(s))return false;
    RosterFacts actual;
    auto lookup=[&](Id id,std::array<Id,2>& row){
        if(!w.family.count(id))return false;
        row=w.family.at(id);return true;
    };
    if(!rosterFacts(s,genes,lookup,actual,&study.facts)||actual.key!=study.facts.key)return false;
    std::map<std::string,int> counts;
    for(const auto& cat:s.cats){
        auto it=genes.find(cat.id);
        if(!home(cat.location_key))continue;
        if((it!=genes.end()&&it->second.dead&&!unreadable(cat,genes))||!w.aura.count(cat.id)||!w.rooms.count(cat.location_key))return false;
        ++counts[cat.location_key];
    }
    for(const auto& [room,cap]:w.rooms)if(!findRoom(s,room)||counts[room]!=cap.count)return false;
    return true;
}

// The identity of a decision excludes movable furniture effects. Reproject
// those effects from the live rooms before starting any resident moves.
inline std::string householdKey(const PlayerStudy& study,const RoomSnapshot& s,const Profiles& genes,
                                const World& w,const Options& cfg){
    std::ostringstream k;
    const auto& r=study.record;
    k<<r.history.key()<<" | "<<w.slot<<' '<<s.cat_database<<' '<<s.scene<<' '<<s.generation<<' '<<study.menu<<' '
     <<s.game_day<<' '<<r.first<<' '<<r.pair<<' '<<r.twins<<' '<<r.seen<<' '<<r.inherited
     <<' '<<cfg.pureParty<<' '<<cfg.pureExtra<<' '<<cfg.minRoster<<' '<<cfg.allowBorrow
     <<' '<<cfg.confirmGive<<' '<<cfg.furnish<<' '<<w.food<<' '<<w.boss<<' '<<w.countdown;
    for(auto id:cfg.locked)k<<" L"<<id;
    for(const auto& [name,cap]:w.rooms){
        auto loc=findRoom(s,name);
        k<<" R"<<name<<' '<<loc->component<<' '<<loc->generation;
    }
    for(const auto& c:s.cats){
        k<<" C"<<c.id<<' '<<c.generation<<' '<<c.component;
        if(unreadable(c,genes))k<<" X";
        if(!genes.count(c.id))continue;
        const auto& g=genes.at(c.id);
        k<<' '<<g.seed<<' '<<c.details.revision<<' '<<g.dead<<' '<<g.retired<<' '<<g.banned
         <<' '<<g.gearKnown<<' '<<g.aging<<' '<<g.has(twin)<<' '<<c.parents.valid;
        for(int part:g.pfParts)k<<" M"<<part;
        k<<" "<<g.lover<<" "<<g.affection<<" "<<g.preferenceSex<<" "<<g.mateCharm<<" "<<g.fertility;
        for(auto p:c.parents.ids)k<<' '<<p;
        for(const auto& item:g.worn)k<<' '<<std::quoted(item);
    }
    return k.str();
}

struct LivePlan {
    Today fixed;
    std::map<Id,std::string> origins;
    std::string identity,boxKey;
    bool pinned=false;
    int previousFood=0;
    int liftedFood=-1; // Food before collecting the first cabinet during initialization.
    int storageFood=-1; // Allow the next refill after placing a food cabinet, once.

    void afterDelivery(){*this={};}
    bool located(const RoomSnapshot& s,bool placed)const{
        if(origins.size()!=s.cats.size())return false;
        for(const auto& c:s.cats){
            if(!origins.count(c.id)||!fixed.cats.count(c.id))return false;
            const auto& from=origins.at(c.id);
            if(c.location_key!=(placed&&home(from)?fixed.cats.at(c.id).target:from))return false;
        }
        return true;
    }
    bool project(const RoomSnapshot& s,const World& w,Today& a)const{
        a.projected=w.rooms;a.shifts=0;
        if(!a.safe)return true; // Pure overflow: only the existing relief path may run.
        for(const auto& cat:s.cats)if(home(cat.location_key)){
            const auto& to=a.cats.at(cat.id).target;
            if(!w.rooms.count(to))return false;
            if(to==cat.location_key)continue;
            a.projected.at(cat.location_key).adjust(w.aura.at(cat.id),-1);
            a.projected.at(to).adjust(w.aura.at(cat.id),1);
            ++a.shifts;
        }
        for(const auto& [room,cap]:a.projected)
            if(cap.count<0||cap.count>roomPlaces(cap,false))return false;
        for(const auto& [room,ids]:plannedPairs(a)){
            if(!a.projected.count(room)||a.projected.at(room).sum.suppress>.99)return false;
            for(auto id:ids)if(!a.cats.count(id)||a.cats.at(id).target!=room)return false;
        }
        return true;
    }
    LiveStatus update(const PlayerStudy& study,const RoomSnapshot& s,const Profiles& genes,
                      const World& w,const Options& cfg,Id menu,bool placed,bool decorating,Today& out,bool box=false){
        out={};out.complete=false;
        if(!validInputs(study,s,genes,w,menu))return LiveStatus::Waiting;
        auto key=householdKey(study,s,genes,w,cfg);
        if(pinned){
            if(!located(s,placed))return LiveStatus::Changed;
            if(key!=identity){
                if(box||placed||!decorating)return LiveStatus::Changed;
                const bool capped=liftedFood>=0&&w.limit>0&&w.food==std::min(liftedFood,w.limit);
                const bool refill=storageFood>=0&&w.food>storageFood;
                if(!capped&&!refill)return LiveStatus::Changed;
                auto before=w;
                before.food=previousFood;
                if(householdKey(study,s,genes,before,cfg)!=identity)return LiveStatus::Changed;
                identity=key;storageFood=-1;
            }
        }else{
            PlanningHouse view(s,genes,w);
            auto decision=PlayerGoal(study,cfg).decide(view.cats,genes,view.world,box);
            auto& plan=decision.plan;
            if(!plan.complete||plan.remains||plan.incoming)return LiveStatus::NoPlan;
            // A verified single-sex household still needs the normal expedition
            // button. This exception never authorizes a move or a donation at home.
            if(!plan.pure||!plan.pair.a||!plan.pair.b||plan.pureKeep.empty()){
                if(!box||plan.pair.a||!PlayerGoal::noPair(view.cats,genes))return LiveStatus::NoPlan;
                // No breeding roster exists. Dispatch checks the actual residents left behind.
                for(const auto& c:view.cats.cats)if(home(c.location_key))plan.pureKeep.insert(c.id);
            }
            if(!study.record.history.targets.goals.empty()&&
               !px2::preserves(view.cats,genes,study.record.history.targets.goals,plan.pureKeep,
                               study.record.history.active))return LiveStatus::NoPlan;
            view.restore(s,plan);
            origins.clear();
            for(const auto& cat:s.cats){
                if(!plan.cats.count(cat.id))return LiveStatus::Waiting;
                origins.emplace(cat.id,cat.location_key);
            }
            fixed=std::move(plan);identity=std::move(key);
        }
        previousFood=w.food;
        auto current=fixed;
        if(!box&&!project(s,w,current)&&!decorating)return LiveStatus::Unsafe;
        out=std::move(current);
        return LiveStatus::Ready;
    }
    void pin(){pinned=true;}
    bool mayRelease(Id id,const Today& plan,const Options& cfg)const{
        return pinned&&id&&origins.count(id)&&home(origins.at(id))&&plan.pure&&plan.complete&&plan.housed>cfg.minRoster&&
            !cfg.locked.count(id)&&!plan.pureKeep.count(id)&&!plan.essential.count(id)&&plan.cats.count(id)&&
            plan.pureKeep==fixed.pureKeep&&plannedPairs(plan)==plannedPairs(fixed);
    }
    std::string proof()const{
        std::string key=identity+boxKey;
        for(const auto& [room,ids]:plannedPairs(fixed))
            key+=" P"+room+" "+std::to_string(ids[0])+" "+std::to_string(ids[1]);
        for(auto id:fixed.pureKeep)key+=" K"+std::to_string(id);
        return key;
    }
};
} // namespace mewkit::px
#include "player_px_dispatch.hpp"
