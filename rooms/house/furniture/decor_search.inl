// A plan is a sequence of ordinary, individually legal moves. Never treat
// a simultaneous exchange or the space under a loaded shelf as free space.
using Caps=std::map<std::string,Capacity>;
using Rank=std::array<double,8>;
inline double houseAppeal(const Caps& rooms){
    double total=0;
    for(auto& [key,c]:rooms)total+=c.sum.appeal;
    return total;
}
inline int beds(const Capacity& c){return std::max(0,4+int(std::floor(c.sum.comfort)));}
struct Rule {
    bool disease=false,injury=false,protectedCat=false,experiment=false;
    int weight=0;
    int stim=0;
    bool breeder()const{return stim>0;}
    bool allowed(const Capacity& was,const Capacity& now)const{
        auto& a=was.sum;auto& b=now.sum;
        return b.risk<=std::max(0.,a.risk)&&b.evolution<=a.evolution&&b.evolution>=std::min(0.,a.evolution)&&
            (!experiment||b.evolution==a.evolution)&&now.net()>=std::min(0.,was.net())&&
            b.health>=std::min(0.,a.health)&&(!disease||b.health<=std::max(10.,a.health))&&
            (!injury||b.health>=a.health)&&(!breeder()||b.suppress<=a.suppress)&&
            (breeder()||a.suppress<=0||b.suppress>0);
    }
    Rank cost(const Capacity& c)const{
        auto& e=c.sum;
        double risk=std::max(0.,e.risk)+(protectedCat&&!experiment?std::max(0.,e.evolution):0.);
        double debt=c.count?std::max(0.,-c.net())+std::max(0.,-e.health):0.;
        if(disease)debt+=std::max(0.,e.health-10.);
        double margin=std::max(0.,(breeder()?3.:2.)-c.net())+std::max(0.,3.-e.health);
        return {risk,debt,breeder()?std::max(0.,e.suppress):0.,breeder()?std::max(0.,stim-e.stim):0.,
                0.,c.count?margin:0.,!breeder()&&c.count>=2&&e.suppress<=0&&e.evolution==0?1.:0.};
    }
};
struct Stage {
    Caps live,projected;
    Layout board;
    std::vector<Hint> path;
    bool used(size_t i)const{
        return std::any_of(path.begin(),path.end(),[&](auto& h){return h.index==i;});
    }
};
// The scan index (not the catalog key) identifies one piece. Rebuild the
// entire grid between steps so lifted objects release their support cells.
inline bool replay(const std::vector<Piece>& pieces,const Caps& rooms,const std::vector<Hint>& path,Layout& grid){
    auto all=pieces;
    for(auto& h:path){
        if(h.index>=all.size())return false;
        auto& item=all[h.index];
        if(item.room!=h.item.room||item.key!=h.item.key||item.x!=h.item.x||item.y!=h.item.y||item.rare!=h.item.rare)return false;
        item.room=h.to;item.x=h.x;item.y=h.y;
    }
    all.erase(std::remove_if(all.begin(),all.end(),[](auto& p){return p.room.empty();}),all.end());
    World w;w.rooms=rooms;
    return grid.load(w,all);
}
struct Search {
    static constexpr size_t width=14,maxMoves=6;
    struct Candidate {size_t parent;Hint move;Rank rank;};
    std::vector<Piece> items;
    std::map<std::string,Rule> rules;
    std::vector<Stage> layer;
    std::vector<Candidate> frontier;
    size_t node=0,at=0,depth=0,limit=maxMoves;
    Rank initial{},best{};
    std::vector<Hint> plan;
    bool ready=false;
    bool drawerOnly=false;
#ifdef MK_PLAYER
    bool player=false;
    std::set<Id> fixed;
#endif
    // Compare usable places in parallel nurseries, not the sum of unused
    // comfort. Once each has room for half the roster plus a litter, stop
    // rewarding extra furniture just to inflate the minimum.
    int bedGoal=0;
    bool seekVisitors=false;
    void score(Rank& rank,const Rule& rule,const Capacity& room)const{
        auto cost=rule.cost(room);
#ifdef MK_PLAYER
        if(player){
            const auto& e=room.sum;
            rank[0]+=cost[0]+std::max(0.,e.evolution);
            rank[1]+=std::max({0.,1-room.net(),room.count-3-e.comfort})+std::max(0.,-e.health);
            rank[2]+=cost[2];
            rank[3]-=std::min(room.net(),rule.breeder()?3.:2.);
            rank[4]-=rule.weight*std::log1p(std::max(0.,e.stim))+std::min(0.,e.stim);
            rank[5]-=std::min(3.,e.health);
            if(seekVisitors)rank[6]-=e.appeal;
            return;
        }
#endif
        for(size_t j=0;j<rank.size();++j)rank[j]+=cost[j];
        if(bedGoal&&rule.breeder())
            rank[4]=std::max(rank[4],double(bedGoal-beds(room)));
        // Appeal affects stray quality. Moving a piece between rooms
        // does not improve the total. Keep all housing objectives first.
        if(seekVisitors)rank.back()-=room.sum.appeal;
    }
    bool running()const{return !layer.empty();}
    bool begin(const Scan& scan,const RoomSnapshot& s,const World& w,const Today& a,const Profiles& known,size_t horizon=maxMoves,bool arrange=false){
        *this=Search{};
#ifdef MK_PLAYER
        player=arrange;
#endif
        if(!scan.valid||scan.waste||!a.complete||!w.effects||w.rooms.empty()||w.rooms.size()>5||
           a.projected.size()!=w.rooms.size()||scan.layout.rooms.size()!=w.rooms.size()||!horizon)return false;
        for(auto& [key,room]:w.rooms){
            if(!scan.layout.rooms.count(key)||!a.projected.count(key))return false;
            rules[key].stim=stimulationGoal(a,key);
#ifdef MK_PLAYER
            if(player){
                auto role=a.pureRoles.count(key)?a.pureRoles.at(key):
                    key==a.nursery?"main":key==a.secondary?"side":"";
                auto& rule=rules[key];
                rule.weight=role=="main"?4:role=="side"||role=="relay"?3:role.empty()?1:2;
                if(!role.empty())rule.stim=std::max(1,rule.stim);
            }
#endif
        }
        for(auto& c:s.cats)if(a.cats.count(c.id)){
            auto& v=a.cats.at(c.id);if(v.dead)continue;
            for(auto& room:{c.location_key,v.target})if(rules.count(room)){
                auto& rule=rules.at(room);
                rule.disease|=v.preserveDisease;
                rule.injury|=known.count(c.id)&&known.at(c.id).injuries>0;
                rule.protectedCat|=v.reserve||v.preserveDisease;
                rule.experiment|=c.id==a.explorer;
            }
        }
        for(auto& p:scan.pieces)if(!w.rooms.count(p.room)||!catalog().count(p.key)||p.key=="poop"||
            (p.rare&&!catalog().at(p.key).rare))return false;
        // Frozen pieces still occupy cells and support new furniture during replay.
        drawerOnly=a.decorSource==DecorSource::Drawer;
        if(drawerOnly&&!scan.stock.valid)return false;
        items=scan.pieces;limit=std::min(horizon,maxMoves);
        if(a.decorSource!=DecorSource::Placed&&scan.stock.valid)for(auto& p:scan.stock.pieces){
            if(!p.room.empty()||!catalog().count(p.key)||(p.rare&&!catalog().at(p.key).rare))return false;
            items.push_back(p);
        }
        seekVisitors=a.missing>0;
        int parallel=0,residents=0;
        for(auto& [r,c]:a.projected)if(rules.at(r).breeder()){++parallel;residents+=c.count;}
        if(parallel>=2)bedGoal=std::max(6,(residents+parallel-1)/parallel+2);
        for(auto& [r,c]:a.projected)score(best,rules.at(r),c);
        initial=best;ready=true;layerRooms=w.rooms;
        if(items.size()>(drawerOnly?scan.pieces.size():0))layer.push_back({w.rooms,a.projected,scan.layout,{}});
        return true;
    }
    void consider(const Stage& base,Hint hint){
        auto& from=hint.item.room;
        auto e=hint.item.stats();
        Rank rank{};
        for(auto& [key,prev]:base.projected){
            auto& rule=rules.at(key);
            auto next=prev;
            int sign=key==from?-1:key==hint.to?1:0;
            if(sign){
                next.sum.add(e,sign);
                auto& live=base.live.at(key);auto actual=live;actual.sum.add(e,sign);
                if(!rule.allowed(prev,next)||!rule.allowed(live,actual))return;
                if(sign<0)hint.source=next;else hint.dest=next;
            }
            score(rank,rule,next);
        }
        bool improves=rank<best;
        if(!improves&&(depth+1==limit||(frontier.size()>=width&&rank>=frontier.back().rank)))return;
        if(!hint.to.empty()&&!base.board.fit(hint.item,hint.to,hint.x,hint.y))return;
        if(improves){
            best=rank;plan=base.path;plan.push_back(hint);
        }
        if(depth+1==limit)return;
        // Keep alternative paths instead of filling the beam with identical
        // copies of one item or permutations of the very same moves.
        for(auto& f:frontier)if(f.rank==rank){
            if(f.parent==node&&f.move.to==hint.to&&f.move.item.room==from&&
               f.move.item.key==hint.item.key&&f.move.item.rare==hint.item.rare)return;
            if(f.parent!=node){
                auto same=[&](const Hint& x,const Hint& y){return x.index==y.index&&x.to==y.to&&x.x==y.x&&x.y==y.y;};
                auto seen=[&](const Hint& h){
                    auto& prior=layer[f.parent].path;
                    return same(h,f.move)||std::any_of(prior.begin(),prior.end(),[&](auto& y){return same(h,y);});
                };
                if(seen(hint)&&std::all_of(base.path.begin(),base.path.end(),seen))return;
            }
        }
        auto pos=std::upper_bound(frontier.begin(),frontier.end(),rank,[](auto& x,auto& y){return x<y.rank;});
        frontier.insert(pos,{node,std::move(hint),rank});
        if(frontier.size()>width)frontier.pop_back();
    }
    void expand(size_t i){
        auto& base=layer[node];auto& item=items[i];
#ifdef MK_PLAYER
        if(player&&fixed.count(item.record))return;
#endif
        if(drawerOnly&&!item.room.empty())return;
        if(base.used(i)||catalog().at(item.key).food||item.key=="poop")return;
        auto e=item.stats();
        Hint h;h.index=i;h.item=item;
        if(item.room.empty()){
            if(e.risk!=0||e.evolution!=0||e.appeal<0)return;
            for(auto& [r,c]:base.projected){
                if(c.sum.evolution!=0||base.live.at(r).sum.evolution!=0)continue;
                if(e.suppress>0&&(rules.at(r).breeder()||c.sum.suppress>0||c.count<2))continue;
                h.to=r;consider(base,h);
            }
            return;
        }
        if(!base.board.freeToLift(item))return;
        auto& rule=rules.at(item.room);
        if(e.evolution!=0){
            if(e.evolution>0&&rule.protectedCat&&!rule.experiment)consider(base,h);
            return;
        }
        if(e.risk>0){consider(base,h);return;}
        if(e.risk<0||base.projected.at(item.room).sum.evolution!=0||base.live.at(item.room).sum.evolution!=0)return;
        if(e.suppress!=0){
            if(!rule.breeder()||e.suppress<0)return;
            consider(base,h);
        }
        for(auto& [r,c]:base.projected){
            if(r==item.room||c.sum.evolution!=0||base.live.at(r).sum.evolution!=0)continue;
            if(e.suppress>0&&(rules.at(r).breeder()||c.sum.suppress>0||c.count<2))continue;
            h.to=r;consider(base,h);
        }
    }
    void descend(){
        std::vector<Stage> next;
        for(auto& f:frontier){
            auto& base=layer[f.parent];auto& h=f.move;
            Stage child{base.live,base.projected,{},base.path};
            child.path.push_back(h);
            if(!h.item.room.empty()){
                child.live.at(h.item.room).sum.add(h.item.stats(),-1);
                child.projected.at(h.item.room)=h.source;
            }
            if(!h.to.empty()){
                child.live.at(h.to).sum.add(h.item.stats());
                child.projected.at(h.to)=h.dest;
            }
            if(replay(items,child.live,child.path,child.board))next.push_back(std::move(child));
        }
        layer=std::move(next);frontier.clear();node=at=0;++depth;
    }
    // Live UI calls this with a short budget, tests can drain it synchronously.
    void advance(int micros=0){
        using Clock=std::chrono::steady_clock;
        auto start=Clock::now();
        while(running()){
            expand(at++);
            if(at==items.size()){at=0;if(++node==layer.size())descend();}
            if(running()&&micros&&std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count()>=micros)return;
        }
        if(!plan.empty()){
            Layout check;
            if(!replay(items,layerRooms,plan,check)){ready=false;plan.clear();}
        }
    }
    Caps layerRooms;
};
inline Hint choose(const Scan& scan,const RoomSnapshot& s,const World& w,const Today& a,const Profiles& known){
    Search search;
    if(!search.begin(scan,s,w,a,known,1))return {};
    search.advance();
    return search.plan.empty()?Hint{}:search.plan.front();
}
