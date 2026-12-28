#pragma once
#include "roster.hpp"
#include <memory>
#include <unordered_map>
namespace mewkit {
// Trial worlds share the pedigree until a preview actually adds a founder.
#ifdef HOME_GROWTH
class Family {
    using Row=std::array<Id,2>;
    using Table=std::unordered_map<Id,Row>;
    std::shared_ptr<Table> db=std::make_shared<Table>();
public:
    void clear(){ db=std::make_shared<Table>(); }
    auto find(Id i)const{return db->find(i);}
    auto end()const{return db->end();}
    size_t count(Id i)const{return db->count(i);}
    const Row& at(Id i)const{return db->at(i);}
    Row& operator[](Id i){
        if(db.use_count()!=1)db=std::make_shared<Table>(*db);
        return (*db)[i];
    }
};

#else
// The host also enumerates pedigree rows in key order for its history panel.
using Family=std::map<Id,std::array<Id,2>>;
#endif

struct Kinship {
    const Family& parents;
    struct KeyHash {
        size_t operator()(const std::pair<Id,Id>& p)const noexcept{
            return (p.first*0x9e3779b97f4a7c15ULL) ^ (p.second*0x94d049bb133111ebULL);
        }
    };
    // Use indexed chaining rather than a tree allocation per pair. Preserve
    // the original recursion, unknown-value propagation, depth and size limits.
    struct Entry {Id a,b;double value;int next;};
    std::vector<Entry> entries;
    std::vector<int> slots;
    void grow(){
        slots.assign(slots.empty()?512:2*slots.size(),-1);
        for(size_t i=0;i<entries.size();++i){
            auto& e=entries[i];
            auto k=KeyHash{}({e.a,e.b})&(slots.size()-1);
            e.next=slots[k];slots[k]=int(i);
        }
    }
    double estimate(Id a,Id b,int depth=0){
        if(!a||!b||depth>256||entries.size()>250000)return -1;
        if(a<b)std::swap(a,b);
        if(slots.empty())grow();
        auto hash=KeyHash{}({a,b});
        for(int i=slots[hash&(slots.size()-1)];i>=0;i=entries[i].next){
            const auto& e=entries[i];
            if(e.a==a && e.b==b)return e.value;
        }
        auto p=parents.find(a),q=parents.find(b);
        if(p==parents.end()||q==parents.end())return -1;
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
        if(entries.size()>=slots.size())grow();
        auto k=hash&(slots.size()-1);
        entries.push_back({a,b,result,slots[k]});slots[k]=int(entries.size()-1);
        return result;
    }
};
}
