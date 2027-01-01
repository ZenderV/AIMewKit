// Included inside mewkit by rapid.inl in the isolated beta rewrite only.
#include "pure_stock.hpp"
namespace branch_policy {
inline bool enabled(const Options& cfg){
    return cfg.rush&&cfg.phased&&cfg.uses.empty();
}
inline bool ordinaryFounder(const Cat& c,const Genes& v){
    return c.parents.valid&&!c.parents.ids[0]&&!c.parents.ids[1]&&
        (v.founderMetadata||(home(c.location_key)&&v.residentFounder))&&
        (c.details.marker.empty()||c.details.marker=="None")&&!specialVisitor(c,v);
}
// Hard protections consume seats before optional reserves. An idle team
// preview and unrequested skill gains do not reserve a pure seat.
inline bool fixedResident(const Cat& c,const Genes& v,const World& w,const Options& cfg){
    if(!c.parents.valid||!v.gearKnown||!v.worn.empty())return true;
#ifndef MK_PX_LIVE
    if(v.banned||v.has("D/EternalYouth")||
       (!c.parents.ids[0]&&!c.parents.ids[1]&&!ordinaryFounder(c,v)))return true;
#endif
    auto at=w.rooms.find(c.location_key);auto aura=w.aura.find(c.id);
    if(at==w.rooms.end()||aura==w.aura.end()||cfg.locked.count(c.id))return true;
    auto after=at->second;after.adjust(aura->second,-1);
#ifdef MK_PX_LIVE
    // Project the actual departure, without assuming later room moves.
    return !safeAfter(at->second,after,false);
#else
    if(cfg.labParts&&after.sum.evolution>0&&after.sum.evolution<=10&&
       after.sum.evolution==at->second.sum.evolution)after.sum.evolution=0;
    return after.count&&(!compatible(after,true)||after.net()<at->second.net());
#endif
}
struct Seats {
    int total=0,branches=0,extra=0;
    void add(const Capacity& r){
        // The live planner also excludes dangerous and evolution rooms.
        int places=roomPlaces(r,false);
        total+=places;
        if(places>=2&&r.sum.suppress<=.99)++branches;
        extra+=int(std::sqrt(std::max(0,places-4)));
    }
    int base()const{return 2*branches+4;}
    int limit(int qualified,int returning,int food,bool comfortMax=false)const{
        // In full occupancy mode births are handled at the next census.
        // Returning residents still need physical space tonight.
        if(comfortMax)return std::max(0,std::min(food,total-returning));
        int reserve=qualified<2?std::min(branches,extra):0;
        return std::max(0,std::min({food,total-branches-returning,base()+reserve}));
    }
};
inline int quality(const Genes& g){
    // Genes::keys merges a repeated ID on the two leg groups, as PartPlan::score does.
    int n=0;
    for(auto& k:g.keys)if(auto part=partOf(k))n+=std::clamp(part->value(),-2,4);
    return std::min(12,n);
}
inline double pairScore(const Pair& p,const Capacity& r,double f,const Genes& x,const Genes& y,
                        bool full){
    double v=3.5*p.cover+2*p.fixed+std::log(.0001+p.attempts(r.net())*p.litter);
    if(p.cover==7)v+=3;
    // Sim::choose charges body defects per part and disorders once per parent.
    // A disorder in passive_pools.birth_defects is still a single D/ slot.
    v-=1.7*(birthDefects(x,true)+birthDefects(y,true))+2*((x.slots>0)+(y.slots>0));
    if(f>=0&&f<1)v+=-28*f+(f<.05?2:0);
    if(full)v+=.40*(quality(x)+quality(y));
    return v;
}
// Pure is the live counterpart of Sim::choose. Parts/skills never contribute.
struct PureCat {
    int sevens=0,mask=0,age=0,defects=0;
    double f=-1;
    bool clean=false,stray=false,outcross=false,healthy=false,replaced=false;
    double reserve(bool cross,int cleanSeats,const std::array<int,7>& supply,bool carrier=false)const{
        double v=3*sevens-.07*age-(age>=30?6:0)-2*defects-8*std::max(0.,f);
        if(cross)v+=pure_stock::Nursery::reserve(sevens,outcross,healthy,carrier);
        if(cleanSeats<2&&clean)v+=65-.25*age;
        for(int k=0;k<7;++k)if(mask&(1<<k))v+=!supply[k]?20:supply[k]==1?1:0;
        return v;
    }
};
inline double purePair(const Pair& p,const Capacity& r,double f,const Genes& x,const Genes& y,
                       const PureCat& a,const PureCat& b,bool cross,int kept,int cap,int cleanSeats,
                       const pure_stock::Nursery& nursery={}){
    double v=pairScore(p,r,f,x,y,false);
    if(f<0||f>=1)v-=28;
    if(cross){
        bool fresh=(a.stray&&b.sevens==7)||(b.stray&&a.sevens==7);
        v+=nursery.pair(p.cover,p.fixed,f,fresh,a.outcross&&b.outcross);
    }else if(f>=0&&f<=.05&&p.cover==7)v+=8+1.5*p.fixed;
    if(cleanSeats<2&&(a.clean||b.clean))v+=kept+4>=cap?15:3;
    return v;
}
// Sim::PartPlan::bonus, mode k, one exact mutation. Counters are
// per retained animal, never per occupied limb or per room.
struct PartSeats {
    int seated=0,full=0;
    double bonus(int carriers,bool perfect)const{
        if(!carriers)return 0;
        return (seated==0?57:seated==1?21:seated<4?4:0)
            +(carriers==2&&seated<2?7:0)+(perfect&&full<3?(full?9:18):0);
    }
};
// First copy only. Follow the simulator's scarce-source log opportunity
// ranking while retaining the pedigree and disorder costs of pure. When
// comparing single carriers of the same part, the shared transmission
// factor cancels. Rank same-slot competition below an empty partner slot.
inline double rescuePair(const Pair& p,const Capacity& r,double f,const Genes& x,const Genes& y,
                         const std::string& target){
    double opportunity=p.attempts(r.net())*p.litter;
    double v=7*std::log(std::max(1e-12,opportunity))+.25*p.cover-28*f;
    v-=1.7*(birthDefects(x,true)+birthDefects(y,true))+2*((x.slots>0)+(y.slots>0));
    v-=compareParts(x,y,{target}).goalConflicts;
    return v;
}
struct Candidate {
    const Cat* cat;
    int sevens,mask;
    bool clean;
    double score;
};
inline Candidate assess(const Cat& c,const Genes& g,Kinship& kin,bool full){
    int sevens=genetic7(c),defects=birthDefects(g);
    double self=kin.estimate(c.id,c.id);
    double f=self>=.5?2*self-1:-1;
    bool clean=sevens==7&&f>=0&&f<=.05&&!defects&&!g.slots;
    double score=3*sevens-.07*c.details.age-(c.details.age>=30?6:0)-2*defects;
    // Unknown pedigrees earn neither a clean seat nor a measured penalty.
    if(f>=0)score-=8*f;
    if(full)score+=.62*quality(g)-14*std::max(0.,f)-2*defects;
    return {&c,sevens,sevenMask(c),clean,score};
}
// Protect the first full cat and two qualified residents independently of
// roster pressure. Only discretionary replacements consume the remaining seats.
struct OptionalSeat {bool operator()(const Cat*)const{return false;}};
template<class Redundant=OptionalSeat>
inline void reserves(const std::vector<const Cat*>& living,const Profiles& g,const World& w,
                     int returning,bool full,std::set<Id>& keep,Redundant redundant={},Id lastDonor=0,
                     bool comfortMax=false){
    Seats seats;
    for(auto& [key,r]:w.rooms)if(home(key))seats.add(r);
    Kinship kin{w.family};
    std::vector<Candidate> rows;
    int qualified=0;
    for(auto c:living){
        rows.push_back(assess(*c,g.at(c->id),kin,full));
        qualified+=rows.back().clean;
    }
    int budget=seats.limit(qualified,returning,w.food,comfortMax);
    std::array<int,7> supply{};
    int n=0,clean=0,perfect=0;
    auto count=[&](const Candidate& row){
        ++n;clean+=row.clean;perfect+=row.sevens==7;
        for(int j=0;j<7;++j)supply[j]+=bool(row.mask&(1<<j));
    };
    for(auto& row:rows)if(keep.count(row.cat->id))count(row);
    // A second source for the last missing locus may share a genotype
    // with a resident that cannot mate with the lead. Preserve one seat.
    if(n<budget&&lastDonor&&!keep.count(lastDonor))for(auto& row:rows)
        if(row.cat->id==lastDonor){keep.insert(lastDonor);count(row);break;}
    while(n<budget||clean<std::min(2,qualified)||(full&&!perfect)){
        const Candidate* pick=nullptr;
        double best=0;
        bool required=clean<std::min(2,qualified)||(full&&!perfect);
        for(auto& row:rows){
            auto& c=*row.cat;auto& v=g.at(c.id);
            if(keep.count(c.id))continue;
            if(required){
                if(clean<std::min(2,qualified)?!row.clean:row.sevens!=7)continue;
            }else if(!comfortMax&&(v.aging==2||(c.details.age>1&&!eligible(c,v))||
                     ((!full||quality(v)<=0)&&(!row.sevens||redundant(&c)))))continue;
            double score=row.score;
            for(int j=0;j<7;++j)if(row.mask&(1<<j))score+=!supply[j]?20:supply[j]==1?1:0;
            if(!pick||score>best){pick=&row;best=score;}
        }
        if(!pick||(!comfortMax&&!required&&n>=seats.base()&&best<3))break;
        keep.insert(pick->cat->id);count(*pick);
    }
}
}
