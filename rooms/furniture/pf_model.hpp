#pragma once
#include <algorithm>
#include <array>
#include <bitset>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <map>
#include <memory>
#include <numeric>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

namespace puref {
using std::vector;
using std::array;
using std::string;
using std::map;
using std::set;
using std::max;
using std::min;
using std::make_tuple;
using std::pair;
// Occupied cells distinguish otherwise identical bundles in a packed house.
using Effect = array<double,7>;
using Tier = array<double,3>;
enum { C, S, H, A, E, Area, Load };
using Key = pair<int,Effect>;
constexpr double eps = 1e-8;
inline void require(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}
struct Tile { int x,y,kind; };
struct Item {
    string name;
    Effect value{};
    bool special=false;
    vector<Tile> body,feet;
    bool mobile() const {
        return !special && *std::max_element(value.begin(),value.begin()+Area)>0;
    }
    bool shelf() const {
        return std::any_of(body.begin(),body.end(),[](auto t){return t.kind==2;});
    }
    auto compact() const {
        int solid=0, load=int(feet.size());
        for (auto t:body) { solid+=t.kind!=4; load-=t.kind==2; }
        return make_tuple(solid+2*load,solid,name);
    }
};
struct Resident {
    double weight=0;
    int head=0,kind=0;
    array<int,7> stats{};
    bool defect=false;
};
struct Piece { int id, at; bool pinned=false; };
struct Room { bool transfer=false,sole=false,combined=false;
    string name, grid;
    int w=0,h=0,invalid=0;
    vector<Piece> pieces;
    Effect value{};
    double negativeHealth=0;
    int count=0, live=0;
    bool main=false, older=false, injured=false, sick=false;
    vector<pair<double,bool>> conflicts;
    int rank=-1;
    double kinship=0;
    Resident a,b;
    int stride() const {return w+2;}
};
struct Home {
    string stage;
    int carriers=0, lab=-1;
    vector<Item> catalog;
    vector<int> stock,delivery;
    vector<Room> rooms;
    int count() const { return int(rooms.size()); }
    bool movable(const Piece& p) const { return !p.pinned && catalog[p.id].mobile(); }
    int key(int r,int k) const { return k>=A ? 3*count()+k-A : 3*r+k; }
    int size() const { return 3*count()+1+(lab>=0); }
};
struct Move {
    int room,id,at,index=-1;
    bool store() const { return index>=0; }
};
using Moves=vector<Move>;
inline vector<int> sequence(int size) {
    vector<int> ids(size);
    std::iota(ids.begin(),ids.end(),0);
    return ids;
}
inline double sum(const vector<double>& values) {
    // Same compensated accumulation as the frozen CPython 3.13 score.
    double hi=0,lo=0;
    for(double v:values) {
        double t=hi+v;
        lo+=std::abs(hi)>=std::abs(v) ? (hi-t)+v : (v-t)+hi;
        hi=t;
    }
    return hi+lo;
}
struct Problem {
    vector<double> now,need,basic;
    vector<int> order;
    double total=0;
    explicit Problem(int size):now(size),need(size),basic(size){}
    double floor(int i) const {return min(now[i],basic[i]);}
    double score(const vector<double>& current) const {
        vector<double> terms;
        // A point filling the first tier also contributes to the final target.
        for(int i:order) {
            double v=max(0.,current[i]);
            terms.push_back(min(v,basic[i])+min(v,need[i]));
        }
        return total>0?sum(terms)/total:0.;
    }
    vector<double> update(const Home& home,const Moves& moves) const {
        auto v=now;
        for(auto m:moves) for(int k=0;k<=(m.room==home.lab?E:A);k++)
            v[home.key(m.room,k)]+=(m.store()?-1:1)*home.catalog[m.id].value[k];
        return v;
    }
    bool safe(const vector<double>& v) const {
        for(int i=0;i<int(now.size());++i) if(v[i]<floor(i)) return false;
        return true;
    }
};
}
