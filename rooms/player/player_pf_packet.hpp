#pragma once
#include "assistant.hpp"
#include "px_part_kind.hpp"
#include "player_pf_stock.hpp"
#include "player_px_live.hpp"
#include "decor.hpp"

namespace mewkit::pf {
struct Definition {int left,bottom;const char* text;};
inline const Definition& definition(const std::string& key){
    static const std::map<std::string,Definition> catalog={
#include "pf_catalog.generated.inl"
    };
    return catalog.at(key);
}

inline std::string stageFor(const RoomSnapshot& s,const World& w,const px::PlayerStudy& study){
    if(study.record.history.active)return study.record.history.targets.goals.empty()?"stable":"single";
    bool full=study.record.first>=0||!w.priorFull.empty()||w.crossed;
    for(const auto& c:s.cats)if(home(c.location_key)&&genetic7(c)==7)full=true;
    if(study.record.twins&&study.facts.carriers&&(full||study.record.pair>=0))return "single";
    return study.record.pair>=0?"stable":w.rooms.size()<3?"grow":"seven";
}

inline bool adult(const Cat& c,const Genes& g){
    return c.details.age>1&&!g.has("D/EternalYouth");
}
inline double directed(const Cat& a,const Genes& x,const Cat& b,const Genes& y){
    if(x.banned||y.banned)return 0;
    auto v=mateWeight(a,x,b,y);
    check(v>=0&&std::isfinite(v),"unknown mate weight");
    return v;
}
inline void parent(std::ostream& out,const Cat& c,const Genes& x,const Cat& mate,const Genes& y,
                   double penalty){
    out<<" "<<directed(c,x,mate,y)*penalty<<" "<<x.pfParts[2]<<" "<<kind(2,x.pfParts[2]);
    for(auto v:c.details.genetic)out<<" "<<v;
    std::vector<std::pair<int,int>> slots;
    for(int i=0;i<15;i++)if(auto k=kind(i,x.pfParts[i]))
        slots.emplace_back(k,kind(i,y.pfParts[i]));
    out<<" "<<slots.size();
    for(auto [a,b]:slots)out<<" "<<a<<" "<<b;
}

inline std::string packet(const RoomSnapshot& s,const Profiles& g,const World& w,const Today& a,
                          const Job& job,const std::string& stage,const std::set<Id>& batch,const std::set<Id>* sources=nullptr){
    check(a.pure&&a.safe&&a.complete&&w.effects&&!w.rooms.empty(),"unverified house");
    std::map<std::string,int> stock,added,ids;
    std::map<std::string,std::vector<const Item*>> placed;
    for(const auto& i:job.items){
        check(!i.room.empty()?w.rooms.count("room:"+i.room)!=0:true,"wrong room");
        if(i.room.empty()&&(i.flags&2))continue; // never substitute rare copies
        ids.emplace(i.key,0);
        if(!i.room.empty())placed[i.room].push_back(&i);
        else{++stock[i.key];if(batch.count(i.id))++added[i.key];}
    }
    std::map<std::string,std::vector<const Cat*>> groups;
    int twins=0,total=0;
    for(const auto& c:s.cats)if(home(c.location_key)){
        const auto& target=a.cats.at(c.id).target;
        check(w.rooms.count(target),"unknown room");
        groups[target].push_back(&c);
        ++total;
        if(px::unreadable(c,g)){
            check(target==c.location_key&&a.pureKeep.count(c.id),"unverified move");
            continue;
        }
        auto& v=g.at(c.id);
        check(!v.dead,"unknown resident");
        twins+=sources?sources->count(c.id):v.has(px::twin);
    }
    check(total==a.housed,"resident mismatch");
    std::ostringstream out;out.imbue(std::locale::classic());out<<std::setprecision(17);
    out<<"PF2 "<<stage<<" "<<twins<<" "<<ids.size()<<" "<<w.rooms.size()<<"\n";
    int n=0;
    for(auto& [key,id]:ids){
        id=n++;
        out<<definition(key).text<<" "<<stock[key]<<" "<<added[key]<<"\n";
    }
    auto pairs=px::plannedPairs(a);
    std::map<std::string,int> rank;
    if(a.pair.a)rank.emplace(a.nursery,0);
    if(a.backup.a)rank.emplace(a.secondary,1);
    for(const auto& [name,p]:a.additionalPairs)rank.emplace(name,int(rank.size()));
    Kinship kin{w.family};
    std::set<std::string> rooms;
    for(const auto& loc:s.locations)if(home(loc.key)){
        auto& key=loc.key;
        check(rooms.insert(key).second&&w.rooms.count(key),"invalid room");
        auto& room=a.projected.at(key);auto& group=groups[key];auto name=key.substr(5);
        check(room.count==int(group.size()),"bad projection");
        const auto& grid=decor::emptyBoard(key,int(w.rooms.size()));
        const auto& pieces=placed[name];
        bool rare=false;
        double negative=0,noKittens=0,prevent=0,allowGay=0;
        for(auto i:pieces){
            rare|=bool(i->flags&2);
            noKittens+=i->key=="special_birthcontrol";
            prevent+=i->key=="special_sexed";allowGay+=i->key=="special_seahorse";
            negative+=std::max(0.,-decor::catalog().at(i->key).value.health)*(i->flags&2?2:1);
        }
        out<<name<<" "<<grid.width-2<<" "<<grid.height-2<<" "<<grid.tiles<<" "<<rare<<" "<<pieces.size();
        for(auto i:pieces){
            const auto& shape=definition(i->key);
            out<<" "<<ids.at(i->key)<<" "<<i->x+shape.left<<" "<<i->y+shape.bottom;
        }
        std::vector<const Cat*> adults;
        bool older=false,injured=false,sick=false;
        for(auto c:group){
            const auto& aura=w.aura.at(c->id);
            negative+=aura.negativeHealth;
            noKittens+=aura.preventKittens;prevent+=aura.preventIncest;allowGay+=aura.allowGayKittens;
            if(px::unreadable(*c,g))continue;
            auto& v=g.at(c->id);
            older|=v.aging>0;injured|=v.injuries>0;sick|=v.slots>0;
            if(adult(*c,v))adults.push_back(c);
        }
        auto& z=room.sum;
        for(double v:{z.comfort,z.stim,z.health,z.appeal,negative}){
            check(std::isfinite(v),"invalid effect");out<<" "<<v;
        }
        out<<" "<<room.count<<" "<<group.size()<<" "<<(key==a.nursery)<<" "<<older<<" "<<injured<<" "<<sick
           <<" "<<(adults.empty()?0:adults.size()*(adults.size()-1));
        for(auto c:adults)for(auto other:adults)if(c!=other){
            auto& v=g.at(c->id);
            bool rival=v.rival==std::int64_t(other->id);
            double rho=v.rival==-1?0.:rival?1.:-1.;
            double risk=(v.aggression+rho*v.hostility+.25*v.hungry)*
                        (1.-(8./3.)*directed(*c,v,*other,g.at(other->id)));
            check(std::isfinite(risk)&&v.rival>=-1&&v.hostility>=0&&v.hostility<=1,"unknown conflict");
            out<<" "<<risk<<" "<<rival;
        }
        if(!pairs.count(key)){out<<" -1\n";continue;}
        auto [i,j]=pairs.at(key);
        auto x=findCat(s,i),y=findCat(s,j);
        check(x&&y&&i!=j&&a.cats.at(i).target==key&&a.cats.at(j).target==key,"unlocked pair");
        const auto& u=g.at(i);const auto& v=g.at(j);
        if(noKittens||z.suppress||!adult(*x,u)||!adult(*y,v)||std::min(u.fertility,v.fertility)<=0||
           (!allowGay&&x->details.sex==y->details.sex&&x->details.sex!=2)){out<<" -1\n";continue;}
        double f=kin.estimate(i,j);
        check(f>=0&&std::isfinite(f),"missing ancestry");
        double penalty=std::clamp(1.-prevent*std::clamp((f-.03)*10.526315789473685,0.,1.),0.,1.);
        out<<" "<<rank.at(key)<<" "<<f;
        parent(out,*x,u,*y,v,penalty);parent(out,*y,v,*x,u,penalty);
        out<<"\n";
    }
    check(rooms.size()==w.rooms.size(),"missing room");
    return out.str();
}
} // namespace mewkit::pf
