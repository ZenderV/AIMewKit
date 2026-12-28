#pragma once
#include "roster.hpp"
#include <cmath>
#include <tuple>
namespace mewkit {
struct Genes {
    Id seed=0;
    std::set<std::string> keys;
    // Keep legacy watch IDs, retaining native leg vs arm separately.
    std::map<std::string,unsigned> limbs;
    void markPart(const std::string& key,unsigned part){
        keys.insert(key);
        if(part==3||part==4)limbs[key]|=1u<<(part-3);
    }
    unsigned limb(const std::string& k)const{
        auto it=limbs.find(k);
        return it==limbs.end()?0:it->second;
    }
    std::map<std::string,int> skills;
    std::map<std::string,int> gains; // prior passive rank, -1 new ID, -2 active replaced by its upgrade
    std::vector<std::string> worn;
    std::map<std::string,int> itemChapter;
    bool gearKnown=true;
    std::array<int,6> appearance{};
    bool founderMetadata=true;
#ifdef MK_BETA_PURE
    // Admission sets bit 0, and retirement adds bit 1. Neither is a
    // special origin. Keep the stricter outside-visitor flag check.
    bool residentFounder=false;
    void classifyFounder(std::uint64_t flags,bool ordinary){
        founderMetadata=ordinary&&flags==0;
        residentFounder=ordinary&&(flags==1||flags==3);
    }
#endif
#ifdef MK_PF_LIVE
    std::int64_t rival=-1;
    double aggression=0,hostility=0;
    bool hungry=false;
    std::array<int,15> pfParts{};
#endif
    bool complete=false,retired=false,defended=false,dead=false;
    int injuries=0,act=0,chapter=0,difficulty=0,aging=0;
    int slots=0, preferenceSex=-1;
    // Mate selection requests Calculate(..., 1, 0), unlike the house UI.
    int mateCharm=-100001;
    bool banned=false;
    double fertility=0,libido=0;
    std::int64_t lover=-1;
    double affection=0;
    bool has(const std::string& key)const{return keys.count(key)!=0;}
};
const Genes* genes(Id id,Id revision);
using Profiles=std::map<Id,Genes>;
using Match=std::pair<Id,std::string>;
struct Watch {
    std::set<std::string> goals;
    std::set<Match> known,unread;
    Match latest;
    int discoveries=0;
    Id database=0;
    int day=-1;
    std::map<std::string,int> counts;
    int missing=0;
    // A partial read must never turn back into a "new" discovery.
    bool update(const RoomSnapshot& s,const Profiles& profiles){
        if(!s.in_house||!s.valid||s.suspended||!s.cat_database)return false;
        if(database!=s.cat_database||s.game_day<day){known.clear();unread.clear();}
        database=s.cat_database;day=s.game_day;
        bool notify=false;
        counts.clear();missing=0;discoveries=0;
        std::set<Id> live;
        for(auto& c:s.cats){
            auto it=profiles.find(c.id);
            if(it!=profiles.end()&&it->second.dead)continue;
            live.insert(c.id);
            if(it==profiles.end()||!it->second.complete){++missing;continue;}
            for(auto& key:it->second.keys){
                ++counts[key];
                if(goals.count(key)&&known.emplace(c.id,key).second){
                    unread.emplace(c.id,key);latest={c.id,key};++discoveries;notify=true;
                }
            }
        }
        for(auto it=known.begin();it!=known.end();){
            auto p=profiles.find(it->first);
            if(!goals.count(it->second)||!live.count(it->first)||
               (p!=profiles.end()&&p->second.complete&&!p->second.has(it->second))){
                unread.erase(*it);it=known.erase(it);
            }else ++it;
        }
        return notify;
    }
    bool hit(Id id,const std::string& focus={})const{
        auto it=known.lower_bound({id,""});
        return focus.empty()?it!=known.end()&&it->first==id:known.count({id,focus})>0;
    }
};
struct Pair {
    Id a=0,b=0;
    int cover=0,fixed=0,carriers=0;
    bool kin=false;
    double draw=0,litter=0;
    double ab=-1,ba=-1;
    bool measured()const{return ab>=0&&ba>=0;}
    double attempts(double comfort)const{
        if(!measured()||!std::isfinite(comfort))return -1;
        double factor=std::sqrt(std::max(0.,1.+comfort/10.));
        return std::min(1.,ab*factor)*std::min(1.,ba*factor);
    }
    auto rank()const{
        return std::make_tuple(-draw,-carriers,-cover,-fixed,-litter,a,b);
    }
};
// D2850 and D2AB0. This is conditional on the engine having selected
// these two cats. Do not interpret the result as a per-night probability.
inline double mateWeight(const Cat& c,const Genes& g,const Cat& other,const Genes& mate){
    if(mate.mateCharm< -100000||mate.mateCharm>100000||g.preferenceSex<0||
       g.preferenceSex>2||mate.preferenceSex<0||mate.preferenceSex>2||
       !std::isfinite(g.libido)||g.libido<0)return -1;
    double preference=1;
    if(g.preferenceSex!=2&&mate.preferenceSex!=2){
        double t=c.details.sexuality;
        if(!std::isfinite(t)||t<0||t>1)return -1;
        double angle=t*1.5707963267948966;
        preference=g.preferenceSex==mate.preferenceSex?std::sin(angle):(t==1?0.:std::cos(angle));
    }
    double bond=1;
    if(g.lover!=-1){
        if(g.lover<0||!std::isfinite(g.affection)||g.affection<0||g.affection>1)return -1;
        bond+=Id(g.lover)==other.id?g.affection:-g.affection;
    }
    double value=.15*mate.mateCharm*g.libido*preference*bond;
    return std::isfinite(value)?std::max(0.,value):-1;
}
inline bool closeKin(const Cat&a,const Cat&b){
    for(auto x:a.parents.ids)if(x&&(x==b.id||x==b.parents.ids[0]||x==b.parents.ids[1]))return true;
    for(auto x:b.parents.ids)if(x==a.id)return true;
    return false;
}
inline bool eligible(const Cat&c,const Genes&g){
    return c.active&&!c.record_only&&c.component&&c.details.valid&&!g.dead&&c.details.age>1&&
      c.details.sex>=0&&c.details.sex<=2&&!g.banned&&!g.has("D/EternalYouth")&&
      (g.mateCharm==-100001||g.mateCharm>0)&&
      std::isfinite(g.fertility)&&g.fertility>0&&std::isfinite(g.libido)&&g.libido>0;
}
inline bool accepts(const Cat&c,const Genes&g,const Cat&other,const Genes&o){
    if(g.lover>=0&&g.lover!=std::int64_t(other.id)&&g.affection>=1)return false;
    if(g.preferenceSex==2||o.preferenceSex==2)return true;
    if(g.preferenceSex<0||o.preferenceSex<0||c.details.sexuality<0)return true;
    return g.preferenceSex==o.preferenceSex?c.details.sexuality>0:c.details.sexuality<1;
}
inline bool matchesPair(const Cat& a,const Genes& x,const Cat& b,const Genes& y){
    return a.id!=b.id&&(a.details.sex!=b.details.sex||a.details.sex==2)&&
           accepts(a,x,b,y)&&accepts(b,y,a,x);
}
inline void assessTarget(Pair& p,const Genes& x,const Genes& y,const std::string& focus){
    p.carriers=x.has(focus)+y.has(focus);
    p.draw=0;
    if(focus.rfind("D/",0)==0){
        auto rate=[&](const Genes& g){return g.has(focus)&&g.slots?0.15/g.slots:0.;};
        p.draw=1-(1-rate(x))*(1-rate(y));
    }
}
inline std::vector<Pair> pairs(const RoomSnapshot&s,const Profiles& profiles,
                              const std::string& focus,Id pinned,bool excludeKin){
    std::vector<Pair> result;
    std::vector<const Cat*> adults;
    for(auto& c:s.cats){
        auto it=profiles.find(c.id);
        if(it!=profiles.end()&&findRoom(s,c.location_key)&&eligible(c,it->second))adults.push_back(&c);
    }
    for(auto a:adults)for(auto b:adults){
        if(a->id>=b->id||(pinned&&pinned!=a->id&&pinned!=b->id))continue;
        auto& x=profiles.at(a->id);auto& y=profiles.at(b->id);
        if(!matchesPair(*a,x,*b,y))continue;
        Pair p;p.a=a->id;p.b=b->id;p.kin=closeKin(*a,*b);
        if(p.kin&&excludeKin)continue;
        p.ab=mateWeight(*a,x,*b,y);p.ba=mateWeight(*b,y,*a,x);
        if(p.ab==0||p.ba==0)continue;
        if(!focus.empty()){
            assessTarget(p,x,y,focus);
            if(!p.carriers)continue;
        }
        for(int i=0;i<7;++i){
            const bool u=a->details.genetic[i]==7,v=b->details.genetic[i]==7;
            p.cover+=u||v;p.fixed+=u&&v;
        }
        p.litter=std::min(2.,x.fertility*y.fertility);
        result.push_back(p);
    }
    std::sort(result.begin(),result.end(),[](auto&a,auto&b){return a.rank()<b.rank();});
    return result;
}
// Produce a reviewable two-cat room. Never execute moves or discard an existing plan here.
inline bool isolate(Roster& r,const RoomSnapshot&s,const Pair&p,const std::string&dest){
    if(!r.same(s)||r.running||!r.plans.empty()||!r.selected.empty()||p.a==p.b||
       !findCat(s,p.a)||!findCat(s,p.b)||!findRoom(s,dest))return false;
    std::map<std::string,int> count;
    for(auto& l:s.locations)if(l.key!=dest&&findRoom(s,l.key))count[l.key]=0;
    std::vector<Id> residents;
    for(auto& c:s.cats)if(c.id!=p.a&&c.id!=p.b){
        if(c.location_key==dest)residents.push_back(c.id);
        else if(count.count(c.location_key))++count[c.location_key];
    }
    Roster next=r;
    for(auto id:residents){
        auto it=std::min_element(count.begin(),count.end(),[](auto&a,auto&b){return a.second<b.second;});
        if(it==count.end()||!next.choose(s,id,true)||!next.stage(s,it->first))return false;
        ++it->second;
    }
    if(!next.choose(s,p.a,true)||!next.choose(s,p.b,true)||!next.stage(s,dest))return false;
    for(auto& c:s.cats)next.autoSources[c.id]=c.location_key;
    r=std::move(next);return true;
}
}
