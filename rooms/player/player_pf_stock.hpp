#pragma once
#include "player_furniture.hpp"
#include "same_day.hpp"
#include <iomanip>
#include <stdexcept>

namespace mewkit::pf {
using furniture::Item;
using furniture::Job;
using Rows=std::map<Id,Item>;
inline void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
// Only the solver groups copies by quality. Game keys and instance IDs stay intact.
inline std::string solverKey(const Item& i){return i.flags&2 ? i.key+"#rare" : i.key;}
inline bool equal(const Item& a,const Item& b){
    return a.id==b.id&&a.key==b.key&&a.flags==b.flags&&a.room==b.room&&
           (a.room.empty()||(a.x==b.x&&a.y==b.y));
}
inline Rows index(const Job& job){
    Rows rows;
    for(const auto& i:job.items)
        check(i.id&&i.id!=UINT64_MAX&&rows.emplace(i.id,i).second,"duplicate furniture id");
    return rows;
}
inline bool same(const Rows& a,const Rows& b,bool records=true){
    if(a.size()!=b.size())return false;
    for(const auto& [id,i]:a){
        auto j=b.find(id);
        if(j==b.end()||!equal(i,j->second)||(records&&i.record!=j->second.record))return false;
    }
    return true;
}

// No pointers or save contents on disk. Only the last fully verified review
// counts. Returning a placed item to the drawer never makes it a new delivery.
struct Ledger {
    std::string slot,stage;
    int day=-1,rooms=0;
    Rows rows;
    bool byQuality=true;
    std::string encode()const{
        std::ostringstream out;
        out<<(byQuality?"PFSTOCK2 ":"PFSTOCK1 ")<<slot<<" "<<day<<" "<<stage<<" "<<rooms<<" "<<rows.size()<<"\n";
        for(const auto& [id,i]:rows)
            out<<id<<" "<<i.key<<" "<<int(i.flags)<<" "<<(i.room.empty()?"-":i.room)
               <<" "<<(i.room.empty()?0:i.x)<<" "<<(i.room.empty()?0:i.y)<<"\n";
        return out.str()+"END\n";
    }
    static Ledger decode(const std::string& raw,const std::string& owner){
        Ledger v;std::string tag;int count;
        std::istringstream in(raw);
        check(bool(in>>tag>>v.slot>>v.day>>v.stage>>v.rooms>>count)&&(tag=="PFSTOCK1"||tag=="PFSTOCK2")&&
              same_day::valid(owner)&&v.slot==owner&&v.day>=0&&v.day<=100000000&&
              (v.stage=="grow"||v.stage=="seven"||v.stage=="stable"||v.stage=="single")&&
              v.rooms>0&&v.rooms<=5&&count>=0&&count<=4096,"invalid inventory header");
        for(int n=0;n<count;++n){
            Item i;int flags;
            check(bool(in>>i.id>>i.key>>flags>>i.room>>i.x>>i.y)&&i.id&&i.id!=UINT64_MAX&&
                  flags>=0&&flags<=255&&i.key.size()<=150&&
                  (i.room=="-"||home("room:"+i.room)),"invalid inventory item");
            i.flags=static_cast<unsigned char>(flags);
            if(i.room=="-")i.room.clear();
            check(v.rows.emplace(i.id,i).second,"duplicate stock");
        }
        v.byQuality=tag=="PFSTOCK2";
        check(v.encode()==raw,"incomplete inventory");
        return v;
    }
    std::set<Id> added(const Ledger& old)const{
        std::set<Id> result;
        for(const auto& [id,i]:rows)if(i.room.empty()&&!old.rows.count(id))result.insert(id);
        return result;
    }
    bool due(const Ledger& old)const{
        return old.slot!=slot||old.day>day||old.rooms!=rooms||old.stage!=stage||!same(rows,old.rows,false);
    }
};
inline std::filesystem::path ledgerFile(const std::filesystem::path& folder,const std::string& slot){
    check(same_day::valid(slot)&&!folder.empty(),"unknown furniture owner");
    return folder/("furniture-"+slot+".txt");
}
inline Ledger previous(const std::filesystem::path& file,const Ledger& now){
    if(!std::filesystem::exists(file))return {};
    auto old=Ledger::decode(same_day::read(file),now.slot);
    if(old.day>now.day)return {};
    // The old planner recorded rare pieces but never considered them for placement.
    if(!old.byQuality)for(const auto& [id,i]:now.rows)if(i.flags&2)old.rows.erase(id);
    return old;
}
} // namespace mewkit::pf
