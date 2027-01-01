#pragma once
#include "pf_pack.hpp"
#include "pf_local.hpp"
namespace puref {
struct Repack {
    Grid& grid;
    const Home& h;
    Supply supply;
    vector<Scene> original;
    vector<vector<Piece>> fixed;
    vector<set<int>> mobile;
    explicit Repack(Grid& g):grid(g),h(grid.home),supply(h),original(h.count()),fixed(h.count()),mobile(h.count()) {
        for(int r=0;r<h.count();r++) {
            auto& pieces=h.rooms[r].pieces;
            require(original[r].load(grid,r,pieces),"original placement");
            for(int i=0;i<int(pieces.size());i++) {
                auto& item=h.catalog[pieces[i].id];
                bool locked=!h.movable(pieces[i]);
                for(int j:original[r].above[i]) locked|=!h.movable(pieces[j]);
                if(locked) fixed[r].push_back(pieces[i]);
                else {
                    mobile[r].insert(i);
                    supply.include(r,item.value,i);
                }
            }
        }
    }
    vector<vector<int>> assign(const Delta& delta) const {
        vector<vector<int>> groups(h.count());
        map<Key,int> released;
        for(auto& [key,n]:delta) if(n<0) released[key]=-n;
        auto stock=supply.drawer;
        vector<set<int>> removed(h.count());
        auto compact=[&](int i){return h.catalog[i].compact();};
        for(auto& key:supply.order) if(released.count(key)) {
            auto [r,t]=key;
            auto ids=supply.placed.at(key);
            auto& pieces=h.rooms[r].pieces;
            std::stable_sort(ids.begin(),ids.end(),[&](int a,int b){
                return compact(pieces[a].id)>compact(pieces[b].id);
            });
            for(int j=0;j<released.at(key);j++) {
                int i=ids.at(j);
                removed[r].insert(i);
                stock[t].push_back(pieces[i].id);
            }
        }
        for(int r=0;r<h.count();++r)
            for(int i:mobile[r]) if(!removed[r].count(i)) groups[r].push_back(h.rooms[r].pieces[i].id);
        for(auto& [t,v]:stock) std::stable_sort(v.begin(),v.end(),[&](int a,int b){return compact(a)>compact(b);});
        for(auto& [key,n]:delta) if(n>0) {
            auto& pool=stock[key.second];
            require(n<=int(pool.size()),"missing furniture");
            for(int j=0;j<n;j++) {
                groups[key.first].push_back(pool.back());
                pool.pop_back();
            }
        }
        return groups;
    }
    Moves difference(const Moves& layout) const {
        using Location=std::tuple<int,int,int>;
        set<Location> target,kept;
        Moves out;
        for(auto m:layout) target.emplace(m.room,m.id,m.at);
        for(int r=0;r<h.count();r++) {
            auto& pieces=h.rooms[r].pieces;
            auto& scene=original[r];
            set<int> remove;
            for(int i:mobile[r]) {
                if(!target.count({r,pieces[i].id,pieces[i].at})) {
                    remove.insert(i);
                    remove.insert(scene.above[i].begin(),scene.above[i].end());
                }
            }
            for(int i:remove) require(mobile[r].count(i),"fixed child");
            for(int i:mobile[r]) if(!remove.count(i)) kept.emplace(r,pieces[i].id,pieces[i].at);
            stores(out,r,pieces,scene.removalOrder(remove));
        }
        for(auto m:layout) if(!kept.count({m.room,m.id,m.at})) out.push_back(m);
        return out;
    }
    Moves whole(const Problem& p,string& status,int& attempts) {
        Cuts cuts;
        map<int,int> pressure;
        status="blocked";
        for(int a=1;a<=4;a++) {
            attempts=a;
            Delta delta=optimize(h,p,supply,true,cuts,-1,pressure).second;
            set<int> changed;
            for(auto& [key,n]:delta) if(n) changed.insert(key.first);
            if(changed.empty()) {if(a==1) status="flat"; return {};}
            auto groups=assign(delta);
            Moves layout;
            bool fit=true;
            for(int r=0;r<h.count();r++) {
                if(!changed.count(r)) {
                    for(auto& key:supply.order) if(key.first==r) for(int i:supply.placed.at(key)) {
                        auto [id,at,pinned]=h.rooms[r].pieces[i];
                        layout.push_back({r,id,at});
                    }
                } else if(!packRoom(grid,r,fixed[r],groups[r],layout)) {
                    if(h.lab>=0) {
                        // Price space only where the candidate failed to fit.
                        ++pressure[r];fit=false;continue;
                    }
                    map<Effect,int> weight;
                    for(int id:groups[r]) {
                        auto& item=h.catalog[id];
                        weight[item.value]+=max(1,std::get<0>(item.compact()));
                    }
                    int highest=-1,limit=-1;
                    Key blocked{};
                    for(auto& [key,n]:delta) if(key.first==r && n>0 && weight[key.second]>highest) {
                        highest=weight[key.second];blocked=key;limit=n-1;
                    }
                    if(limit<0) return {};
                    cuts[blocked]=limit;fit=false;break;
                }
            }
            if(fit) {status="fit";return difference(layout);}
        }
        return {};
    }
};
struct Result {
    string mode,status;
    double after=0,localScore=0,wholeScore=0;
    int attempts=0,localOps=0,wholeOps=0;
    bool used=false;
    Moves moves;
};
inline Result plan(const Home& home,const Problem& p,bool global,double upper) {
    Result result;
    result.mode=global?"global":"new";
    double base=p.score(p.now);
    result.after=base;
    if(!global && std::none_of(home.delivery.begin(),home.delivery.end(),[](int n){return n>0;})) return result;
    Grid grid(home);
    for(int r=0;r<home.count();r++) {
        auto& room=home.rooms[r];
        Scene scene;
        bool bad=room.invalid==1;
        if(room.invalid==2) for(auto v:room.pieces) bad|=!home.catalog[v.id].mobile();
        if(bad || !scene.load(grid,r,room.pieces)) { result.mode="skip"; return result; }
    }
    auto value=[&](const Moves& moves) {
        auto now=p.update(home,moves);
        require(p.safe(now),"protected floor");
        // A one-piece local fallback can still leave a room short of seats.
        for(int r=0;r<home.count();++r) {
            const auto& room=home.rooms[r];
            int c=home.key(r,C);
            if(room.live>4 && room.value[C]+now[c]-p.now[c]<room.live-4) return base;
        }
        return p.score(now);
    };
    Moves local=localPlan(grid,p,!global);
    if(global) {
        auto whole=Repack(grid).whole(p,result.status,result.attempts);
        result.localScore=value(local);result.wholeScore=value(whole);
        result.localOps=int(local.size());result.wholeOps=int(whole.size());
        result.used=result.wholeScore>base+eps && (result.wholeScore>result.localScore+eps ||
            (std::abs(result.wholeScore-result.localScore)<=eps && whole.size()<local.size()));
        if(result.used) local.swap(whole);
    }
    double score=value(local);
    require(score<=upper+1e-6,"score exceeds relaxation");
    if(score>base+eps) {
        Home copy=home;
        replay(grid,copy,local);
        result.after=score;
        result.moves=std::move(local);
    }
    return result;
}
}
