#pragma once
#include "roster.hpp"
namespace mewkit {
// The game's pedigree hash maps children to older IDs. Unknown lookup results
// are distinct from explicit founder records with two null parent IDs.
using Family=std::map<Id,std::array<Id,2>>;
struct Kinship {
    const Family& parents;
    std::map<std::pair<Id,Id>,double> cache;
    double estimate(Id a,Id b,int depth=0){
        if(!a||!b||depth>256||cache.size()>250000)return -1;
        if(a<b)std::swap(a,b);
        auto key=std::make_pair(a,b);
        auto i=cache.find(key);if(i!=cache.end())return i->second;
        auto p=parents.find(a),q=parents.find(b);
        if(p==parents.end()||q==parents.end())return -1;
        // A younger founder can short-circuit recursion. Validate the older
        // animal's record too before treating the pair as unrelated.
        auto valid=[](Id id,const std::array<Id,2>& entry){
            auto x=entry[0],y=entry[1];
            return bool(x)==bool(y)&&x<id&&y<id&&(!x||x!=y);
        };
        if(!valid(a,p->second)||!valid(b,q->second))return -1;
        auto x=p->second[0],y=p->second[1];
        double result=-1;
        if(!x)result=a==b?.5:0.;
        else if(a==b){
            double f=estimate(x,y,depth+1);
            if(f>=0)result=(1+f)/2;
        }else{
            double left=estimate(x,b,depth+1);
            double right=estimate(y,b,depth+1);
            if(left>=0&&right>=0)result=(left+right)/2;
        }
        cache.emplace(key,result);
        return result;
    }
};
}
