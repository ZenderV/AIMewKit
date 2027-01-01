#pragma once
#include "pf_model.hpp"

namespace puref {
using Mask=std::bitset<512>;
struct Pattern {
    Mask allowed,cells,tops;
    vector<int> solid,support;
    int width=0,height=0,size=0;
    auto priority() const {
        return make_tuple(!tops.any(),support.empty(),-width,-height,-size);
    }
};
struct Surface {
    Mask free,tops;
    Mask candidates(const Pattern& p) const {
        Mask valid=p.allowed;
        for(int offset:p.solid) valid &= free>>offset;
        for(int offset:p.support) valid &= offset>=0 ? tops>>offset : tops<<(-offset);
        return valid;
    }
    void add(const Pattern& p,int n) {
        free &= ~(p.cells<<n); tops |= p.tops<<n;
    }
    void drop(const Pattern& p,int n) {
        free |= p.cells<<n; tops &= ~(p.tops<<n);
    }
};
struct Board {
    int stride,height,limit;
    Surface empty;
    string grid;
    map<int,Pattern> cache;
    explicit Board(const Room& room):stride(room.stride()),height(room.h),limit(int(room.grid.size())),grid(room.grid) {
        for(int n=0;n<limit;n++) {
            empty.free[n]=grid[n]=='0';
            empty.tops[n]=grid[n]=='2';
        }
    }
    const Pattern& pattern(int id,const Item& item) {
        auto [it,fresh]=cache.try_emplace(id);
        Pattern& p=it->second;
        if(!fresh) return p;
        p.size=int(item.body.size());
        for(auto t:item.body) {
            require(t.x>=0 && t.y>=0 && t.x<24 && t.y<24,"invalid body");
            p.width=max(p.width,t.x+1);p.height=max(p.height,t.y+1);
            if(t.kind==4) continue;
            int n=t.x+t.y*stride;
            if(n>=512) return p;
            p.solid.push_back(n); p.cells[n]=true;
            if(t.kind==2) p.tops[n]=true;
        }
        for(auto t:item.feet) {
            require(std::abs(double(t.x))<=24 && std::abs(double(t.y))<=24,"invalid support");
            p.support.push_back(t.x+t.y*stride);
        }
        if(p.solid.empty()) return p;
        for(int y=1;y<=height;y++) for(int x=1;x<stride-1;x++) {
            bool valid=true;
            for(auto t:item.body) {
                int u=x+t.x,v=y+t.y;
                if(u>=stride || v>height+1) {valid=false;break;}
                char cell=grid[u+v*stride];
                if(cell!='0' && !(cell=='2' && t.kind==4)) {valid=false;break;}
            }
            if(valid) for(auto t:item.feet)
                if(x+t.x<0 || x+t.x>=stride || y+t.y<0 || y+t.y>height+1) {valid=false;break;}
            p.allowed[x+y*stride]=valid;
        }
        return p;
    }
    int first(const Mask& valid,bool columns=false,int exclude=-1) const {
        if(columns) {
            for(int x=1;x<stride-1;x++) for(int n=x+stride;n<limit;n+=stride)
                if(n!=exclude && valid[n]) return n;
        } else {
            for(int n=stride+1;n<limit;n++) if(n!=exclude && valid[n]) return n;
        }
        return -1;
    }
};
struct Grid {
    const Home& home;
    vector<Board> boards;
    explicit Grid(const Home& h):home(h) {
        for(auto& room:h.rooms) boards.emplace_back(room);
    }
    const Pattern& pattern(int r,int id) { return boards[r].pattern(id,home.catalog[id]); }
};
struct Scene {
    Surface surface;
    vector<set<int>> parents,above;
    array<int,512> owner;
    // Account for all supports before testing the graph. Objects can be stored
    // in an order different from the order in which they were placed.
    bool load(Grid& grid,int r,const vector<Piece>& pieces) {
        auto& board=grid.boards[r];
        int size=int(pieces.size());
        surface=board.empty;owner.fill(-1);
        parents.resize(size);above.resize(size);
        for(int i=0;i<size;++i) {
            auto [id,n,pinned]=pieces[i]; auto& p=grid.pattern(r,id);
            if(n<0 || n>=board.limit || !p.allowed[n] || ((p.cells<<n)&~surface.free).any()) return false;
            surface.add(p,n);
            for(int k:p.solid) owner[n+k]=i;
        }
        for(int i=0;i<size;++i) {
            auto [id,n,pinned]=pieces[i];
            for(int k:grid.pattern(r,id).support) {
                if(!surface.tops[n+k] || owner[n+k]==i) return false;
                if(owner[n+k]>=0) parents[i].insert(owner[n+k]);
            }
        }
        for(int i=0;i<size;++i) {
            vector<int> stack(parents[i].begin(),parents[i].end());
            while(!stack.empty()) {
                int j=stack.back();stack.pop_back();
                if(i==j) return false;
                if(above[j].insert(i).second) stack.insert(stack.end(),parents[j].begin(),parents[j].end());
            }
        }
        return true;
    }
    vector<int> removalOrder(const set<int>& ids) const {
        vector<int> order(ids.begin(),ids.end());
        std::sort(order.begin(),order.end(),[&](int a,int b){
            return make_tuple(above[a].size(),-a)<make_tuple(above[b].size(),-b);
        });
        return order;
    }
};
inline void stores(Moves& out,int r,const vector<Piece>& pieces,const vector<int>& order) {
    auto indices=sequence(int(pieces.size()));
    for(int i:order) {
        auto it=std::find(indices.begin(),indices.end(),i);
        require(it!=indices.end(),"duplicate removal");
        out.push_back({r,pieces[i].id,-1,int(it-indices.begin())});
        indices.erase(it);
    }
}
inline void replay(Grid& grid,Home& state,const Moves& moves) {
    for(auto m:moves) {
        auto& pieces=state.rooms[m.room].pieces;
        Scene current;
        require(current.load(grid,m.room,pieces),"invalid input surface");
        require(state.catalog[m.id].mobile() && (!state.catalog[m.id].value[E] || m.room==state.lab),"moving fixed furniture");
        if(m.store()) {
            require(m.index<int(pieces.size()) && pieces[m.index].id==m.id && !pieces[m.index].pinned &&
                current.above[m.index].empty(),"removing a support");
            pieces.erase(pieces.begin()+m.index);
            ++state.stock[m.id];
        } else {
            require(state.stock[m.id]>0 && m.at>=0 && m.at<512 &&
                current.surface.candidates(grid.pattern(m.room,m.id))[m.at],"illegal placement");
            pieces.push_back({m.id,m.at});
            --state.stock[m.id];
        }
    }
}
}
