#pragma once
#include "pf_grid.hpp"
#include "pf_solver.hpp"
namespace puref {
inline bool replace(Grid& grid,int r,Surface cur,const vector<int>& order,int pos,Moves& moves) {
    if(pos==int(order.size())) return true;
    auto& board=grid.boards[r];
    int id=order[pos];
    auto& p=grid.pattern(r,id);
    Mask valid=cur.candidates(p);
    for(int n=0;n<board.limit;n++) if(valid[n]) {
        Surface next=cur;next.add(p,n);
        moves.push_back({r,id,n});
        if(replace(grid,r,next,order,pos+1,moves)) return true;
        moves.pop_back();
    }
    return false;
}
inline Moves insert(Grid& grid,const Home& state,int r,int id,int limit) {
    auto& pieces=state.rooms[r].pieces;
    Scene scene;
    require(scene.load(grid,r,pieces),"cannot insert");
    auto& board=grid.boards[r];
    auto& p=grid.pattern(r,id);
    auto direct=scene.surface.candidates(p);
    if(direct.any()) return {{r,id,board.first(direct)}};
    if(!limit || p.solid.size()>scene.surface.free.count()) return {};
    Surface relaxed{board.empty.free,scene.surface.tops};
    Mask sites=relaxed.candidates(p);
    for(int obstruction=1;obstruction<=limit;++obstruction) {
        for(int n=0;n<board.limit;n++) if(sites[n]) {
            set<int> ids;
            for(int k:p.solid) {
                int i=scene.owner[n+k];
                if(i<0) continue;
                ids.insert(i); ids.insert(scene.above[i].begin(),scene.above[i].end());
            }
            if(int(ids.size())!=obstruction) continue;
            Surface cur=scene.surface;
            bool valid=true;
            for(int i:ids) {
                auto [item,at,pinned]=pieces[i];
                if(!state.movable(pieces[i])) { valid=false;break; }
                cur.drop(grid.pattern(r,item),at);
            }
            if(!valid || !cur.candidates(p)[n]) continue;
            cur.add(p,n);
            Moves result;
            stores(result,r,pieces,scene.removalOrder(ids));
            result.push_back({r,id,n});
            vector<int> indices(ids.begin(),ids.end());
            do {
                vector<int> order;
                for(int i:indices) order.push_back(pieces[i].id);
                if(replace(grid,r,cur,order,0,result)) return result;
            } while(std::next_permutation(indices.begin(),indices.end()));
        }
    }
    return {};
}
inline Moves addition(Grid& grid,const Home& h,const Problem& p,int budget) {
    if(budget<1) return {};
    double start=p.score(p.now);
    vector<std::tuple<double,string,int,int>> options;
    for(int id=0;id<int(h.catalog.size());id++) if(h.stock[id] && h.catalog[id].mobile()) {
        for(int r=0;r<h.count();r++) {
            if(h.catalog[id].value[E] && r!=h.lab) continue;
            auto v=p.update(h,{{r,id,0}});
            double gain=p.score(v)-start;
            if(gain>eps && p.safe(v)) options.emplace_back(-gain,h.rooms[r].name,id,r);
        }
    }
    std::sort(options.begin(),options.end());
    Moves best;
    double bestCost=0;
    for(auto& [cost,room,id,r]:options) {
        if(!best.empty() && cost>bestCost+eps) break;
        auto candidate=insert(grid,h,r,id,min(2,(budget-1)/2));
        if(!candidate.empty() && (best.empty() || candidate.size()<best.size())) {
            bestCost=cost;best=std::move(candidate);
            if(best.size()==1) break;
        }
    }
    return best;
}
inline Moves arrange(Grid& grid,const Supply& supply,const Delta& delta,Cuts& cuts) {
    const auto& h=grid.home;
    auto pool=supply.drawer;
    vector<std::tuple<string,int,int,int>> remove;
    vector<Key> add;
    for(auto& [key,n]:delta) {
        auto& [r,t]=key;
        if(n<0) for(int j=0;j<-n;++j) {
            int i=supply.placed.at(key).at(j), id=h.rooms[r].pieces[i].id;
            remove.emplace_back(h.rooms[r].name,i,id,r);
            pool[t].push_back(id);
        }
        if(n>0) add.insert(add.end(),n,key);
    }
    vector<Surface> surfaces;
    for(int r=0;r<h.count();r++) {
        Scene scene;
        require(scene.load(grid,r,h.rooms[r].pieces),"invalid input");
        surfaces.push_back(scene.surface);
    }
    std::sort(remove.rbegin(),remove.rend());
    Moves out;
    for(auto& [name,i,id,r]:remove) {
        out.push_back({r,id,-1,i});
        surfaces[r].drop(grid.pattern(r,id),h.rooms[r].pieces[i].at);
    }
    for(auto& [t,v]:pool) std::sort(v.begin(),v.end(),[&](int i,int j) {
        return make_tuple(h.catalog[i].body.size(),i)<make_tuple(h.catalog[j].body.size(),j);
    });
    auto priority=[&](const Key& key) {
        auto& item=h.catalog[pool.at(key.second).at(0)];
        return make_tuple(h.lab>=0 && item.value[H]<0,!item.shelf(),-int(item.body.size()));
    };
    std::stable_sort(add.begin(),add.end(),[&](auto& a,auto& b){return priority(a)<priority(b);});
    Cuts placed;
    while(!add.empty()) {
        vector<Key> later;
        for(auto& key:add) {
            int r=key.first;
            auto& ids=pool[key.second];
            bool done=false;
            for(auto it=ids.begin();it!=ids.end();it++) {
                auto& pat=grid.pattern(r,*it);
                auto valid=surfaces[r].candidates(pat);
                if(!valid.any()) continue;
                int n=grid.boards[r].first(valid,true);
                out.push_back({r,*it,n});
                surfaces[r].add(pat,n);
                ids.erase(it);
                ++placed[key]; done=true; break;
            }
            if(!done) later.push_back(key);
        }
        if(later.size()==add.size()) {
            for(auto& key:later) cuts[key]=placed[key];
            return {};
        }
        add.swap(later);
    }
    return out;
}
inline Moves localPlan(Grid& grid,const Problem& p,bool delivery) {
    auto& h=grid.home;
    Supply supply(h,delivery);
    if(!delivery) for(int r=0;r<h.count();++r) {
        Scene scene;
        auto& pieces=h.rooms[r].pieces;
        require(scene.load(grid,r,pieces),"invalid local input");
        for(int i=0;i<int(pieces.size());i++) {
            if(h.movable(pieces[i]) && scene.above[i].empty()) supply.include(r,h.catalog[pieces[i].id].value,i);
        }
    }
    Cuts cuts;
    Moves out;
    for(int attempt=0;attempt<10;attempt++) {
        auto delta=optimize(h,p,supply,true,cuts,delivery?-1:6).second;
        out=arrange(grid,supply,delta,cuts);
        if(!out.empty() || std::none_of(delta.begin(),delta.end(),[](auto& e){return e.second!=0;})) break;
    }
    if(!delivery && out.size()<6) {
        Home copy=h;
        replay(grid,copy,out);
        Problem next=p;
        next.now=p.update(h,out);
        auto extra=addition(grid,copy,next,6-int(out.size()));
        out.insert(out.end(),extra.begin(),extra.end());
    }
    return out;
}
}
