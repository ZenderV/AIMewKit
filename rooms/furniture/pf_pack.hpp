#pragma once
#include "pf_grid.hpp"
#include <random>

namespace puref {
// Reproduce Random(591).randrange for the packing heuristic only. A failed
// pack must not consume either of the game's settlement random streams.
struct PackingSeed {
    using result_type=uint32_t;
    template<class It> void generate(It first, It last) {
        require(last-first==624,"unexpected engine state size");
        uint32_t a[624]; a[0]=19650218u;
        for(unsigned i=1;i<624;i++) a[i]=1812433253u*(a[i-1]^(a[i-1]>>30))+i;
        unsigned i=1;
        for(int pass=0;pass<2;pass++) for(int j=0;j<624-pass;j++) {
            uint32_t prev=a[i-1]^(a[i-1]>>30);
            a[i]=(a[i]^(prev*(pass?1566083941u:1664525u)))+(pass?-i:591u);
            if(++i==624) {a[0]=a[623];i=1;}
        }
        a[0]=0x80000000u;
        std::copy(a,a+624,first);
    }
};
struct PackingRandom {
    PackingSeed seed;
    std::mt19937 engine;
    PackingRandom():engine(seed){}
    int below(int n) {
        require(n>0,"empty placement choice");
        int bits=0;
        for(int x=n;x;x>>=1) ++bits;
        int v;
        do {v=int(engine()>>(32-bits));} while(v>=n);
        return v;
    }
};
inline int choose(const Board& board,const Mask& valid,const Pattern& pat,const Surface& state,
                  int mode,PackingRandom& rng,int exclude=-1) {
    if((mode<8 && mode%2) || mode>=48) return board.first(valid,true,exclude);
    if(!mode) return board.first(valid);
    int stride=board.stride;
    int count=int((state.free&(state.tops<<stride)).count());
    std::tuple<int,int,int,int> best;
    bool found=false;
    for(int n=stride+1;n<board.limit;n++) if(valid[n] && n!=exclude) {
        int x=n%stride,y=n/stride;
        Mask cells=pat.cells<<n;
        Mask after=state.free^cells;
        Mask open=after&((state.tops|(pat.tops<<n))<<stride);
        int loss=count-int(open.count());
        Mask outside=(cells<<1)|(cells>>1)|(cells<<stride)|(cells>>stride);
        int edge=mode%2?x:stride-x;
        int depth=(!pat.support.empty() || pat.tops.any())?y:-y;
        int cost=16*loss+2*int((outside&after).count())+depth;
        if(mode>=4) cost+=rng.below(3+mode%8);
        auto key=make_tuple(cost,depth,edge,n);
        if(!found || key<best) {best=key;found=true;}
    }
    require(found,"empty mask");
    return std::get<3>(best);
}
inline bool search(Grid& grid,int r,const vector<int>& ids,const Surface& empty,vector<int>& positions) {
    int count=int(ids.size());
    auto& board=grid.boards[r];
    vector<const Pattern*> pats;
    int required=0,available=int((empty.free&(empty.tops<<board.stride)).count());
    int used=0;
    for(int id:ids) {
        auto& p=grid.pattern(r,id);
        pats.push_back(&p);
        for(int foot:p.support)
            required+=std::find(p.solid.begin(),p.solid.end(),foot+board.stride)!=p.solid.end();
        used+=int(p.solid.size());available+=int(p.tops.count());
    }
    if(required>available || used>int(empty.free.count())) return false;
    positions.resize(count);
    if(!count) return true;
    PackingRandom rng;
    for(int mode=0;mode<512;++mode) {
        Surface current=empty;
        vector<int> pending=sequence(count);
        auto sortBy=[&](auto key) {
            std::stable_sort(pending.begin(),pending.end(),[&](int i,int j){return key(i)<key(j);});
        };
        auto size=[&](int i){return make_tuple(pats[i]->tops.none(),-pats[i]->size);};
        auto priority=[&](int i){return pats[i]->priority();};
        if(mode>=48) {
            if(mode%3==0) sortBy(size);
            if(mode%3==1) sortBy(priority);
            int rounds=mode<144?1+mode%11:mode%4;
            while(rounds-->0) {
                int dest=rng.below(count),src=rng.below(count);
                int item=pending[src];
                pending.erase(pending.begin()+src);
                pending.insert(pending.begin()+dest,item);
            }
        } else if(mode==5) sortBy(size);
        else if(mode==7) sortBy([&](int i){return pats[i]->tops.none();});
        else if(mode==0 || mode==3) sortBy(priority);
        else if(mode>=4) {
            vector<pair<bool,int>> rank;
            for(auto pat:pats) {
                auto [a,b,w,h,n]=pat->priority();
                rank.emplace_back(a,3*b+2*w+h+n+rng.below(3+mode%9));
            }
            sortBy([&](int i){return rank[i];});
        }
        while(!pending.empty()) {
            vector<int> later;
            for(int i:pending) {
                const auto& pat=*pats[i];
                auto valid=current.candidates(pat);
                if(!valid.any()) {later.push_back(i);continue;}
                int n=choose(board,valid,pat,current,mode,rng);
                if(mode>=144 && valid.count()>1 && rng.below(15)==0)
                    n=choose(board,valid,pat,current,mode,rng,n);
                current.add(pat,n);positions[i]=n;
            }
            if(later.size()==pending.size()) break;
            pending.swap(later);
        }
        if(pending.empty()) return true;
    }
    return false;
}
inline bool packRoom(Grid& grid,int r,const vector<Piece>& fixed,const vector<int>& ids,Moves& out) {
    Scene base;
    require(base.load(grid,r,fixed),"fixed supports");
    vector<int> positions;
    if(!search(grid,r,ids,base.surface,positions)) return false;
    vector<Piece> all=fixed;
    for(int i=0;i<int(ids.size());i++) all.push_back({ids[i],positions[i]});
    Scene scene;
    require(scene.load(grid,r,all),"invalid packing");
    set<int> pending;
    for(int i=int(fixed.size());i<int(all.size());i++) pending.insert(i);
    while(!pending.empty()) {
        vector<int> ready;
        for(int i:pending) {
            bool ok=true;
            for(int j:scene.parents[i]) if(pending.count(j)) ok=false;
            if(ok) ready.push_back(i);
        }
        require(!ready.empty(),"cyclic packing");
        for(int i:ready) {
            out.push_back({r,all[i].id,all[i].at});
            pending.erase(i);
        }
    }
    return true;
}
}
