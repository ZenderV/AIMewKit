#pragma once
#include "campaign.hpp"
#include <map>
#include <set>
#include <cmath>

namespace mewkit::campaign {
using Seeds=std::map<std::uint64_t,std::uint64_t>;
enum class Proof { Verified, Unavailable, Campaign, Date, Roster, Cat };
inline const char *explain(Proof proof){
    switch(proof){
    case Proof::Campaign:return "磁盘槽位或进度与当前家园不符";
    case Proof::Date:return "磁盘日期、昼夜或冒险状态与当前家园不符";
    case Proof::Roster:return "磁盘住户名单未能核对";
    case Proof::Cat:return "磁盘猫咪身份与投送名单不符";
    case Proof::Unavailable:return "磁盘存档正在写入或无法只读核对";
    default:return "";
    }
}
// A room transfer need not have reached disk yet. Require the actual
// candidate to be a resident, but never compare unsaved coordinates.
inline bool resident(const void* blob,int n,std::uint64_t id){
    if(!blob||n<8||n>16*1024*1024||!id)return false;
    auto data=static_cast<const unsigned char*>(blob);
    auto count=number<std::uint32_t>(data+4);
    if(number<std::uint32_t>(data)!=0||count>50000)return false;
    int pos=8;bool home=false;
    std::set<std::uint64_t> ids;
    for(std::uint32_t j=0;j<count;++j){
        if(n-pos<40)return false;
        auto cat=number<std::uint64_t>(data+pos);
        auto len=number<std::uint64_t>(data+pos+8);
        if(!cat||!ids.insert(cat).second||len>256||int(len)>n-pos-40)return false;
        if(cat==id)home=len>0;
        pos+=40+int(len);
    }
    return pos==n&&home;
}
// Morning arrivals use the native spawn row, never merely an empty room name.
inline bool spawnRows(const void* blob,int n,const Seeds& visitors){
    if(!blob||n<8||n>16777216||visitors.empty()||visitors.size()>4)return false;
    auto data=static_cast<const unsigned char*>(blob);
    auto count=number<std::uint32_t>(data+4);
    if(number<std::uint32_t>(data)||count>50000)return false;
    std::set<std::uint64_t> ids;
    int pos=8,seen=0;
    for(std::uint32_t i=0;i<count;++i){
        if(n-pos<40)return false;
        auto id=number<std::uint64_t>(data+pos),len=number<std::uint64_t>(data+pos+8);
        if(!id||!ids.insert(id).second||len>256||int(len)>n-pos-40)return false;
        if(!len){
            double x=number<double>(data+pos+16),y=number<double>(data+pos+24),z=number<double>(data+pos+32);
            if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z))return false;
            if(visitors.count(id)){
                if(x!=-3.+double(id-visitors.begin()->first)||y!=0||(z!=0&&z!=1))return false;
                ++seen;
            }else if(x<=0)return false;
        }
        pos+=40+int(len);
    }
    return pos==n&&seen==int(visitors.size());
}
// One read-only statement gives one SQLite snapshot. Never reuse the
// per-day cache for permission to perform an irreversible operation.
inline Proof confirm(const Reader& r,const std::filesystem::path& file,const std::string& profile,
                     int today,std::uint64_t candidate,const Seeds& seeds,bool arrivals=false){
    auto slot=profile.substr(0,15);
    if(profile.size()!=32||!knownSlot(slot)||file.filename().u8string()!=slot+".sav")return Proof::Campaign;
    if(!r.integer||!r.type||!r.available(file,slot))return Proof::Unavailable;
    if(!seeds.count(candidate)||seeds.size()>512)return Proof::Cat;
    if(arrivals){
        if(today<3||seeds.size()>4||candidate!=seeds.rbegin()->first||
           candidate-seeds.begin()->first!=seeds.size()-1)return Proof::Roster;
        std::set<std::uint64_t> distinct;
        for(auto [id,seed]:seeds)if(!distinct.insert(seed).second)return Proof::Cat;
    }
    std::string ids;
    for(auto [id,seed]:seeds){
        if(!id||id>INT64_MAX||!seed||seed==UINT64_MAX)return Proof::Cat;
        if(!ids.empty())ids+=",";
        ids+=std::to_string(id);
    }
    // IDs come from the native uint64_t list, never from user text.
    auto sql=std::string(
#ifdef MK_PLAYER
        playerIdentitySql()
#else
        "SELECT 0,0,CASE WHEN typeof(data)='blob' AND length(data) BETWEEN 700 AND 65536 THEN substr(data,1,12) END FROM files WHERE key='save_file_cat' "
#endif
        )+std::string(
        "UNION ALL SELECT 1,CASE key WHEN 'current_day' THEN 1 WHEN 'house_night' THEN 2 ELSE 4 END,data "
        "FROM properties WHERE key IN ('current_day','house_night','on_adventure') "
        "UNION ALL SELECT 2,0,CASE WHEN typeof(data)='blob' AND length(data)<=16777216 THEN data END FROM files WHERE key='house_state' "
        "UNION ALL SELECT 3,key,CASE WHEN typeof(data)='blob' AND length(data)<=70000 THEN data END FROM cats WHERE key IN (")+ids+")";
    if(arrivals)sql+=" UNION ALL SELECT 1,8,data FROM properties WHERE key='generated_mercy_strays_today' "
                     "UNION ALL SELECT 1,16,max(key) FROM cats";
    Reader::Db* db=nullptr;
    Reader::Statement* q=nullptr;
    auto verify=[&](){
        if(r.open(file.u8string().c_str(),&db,1,nullptr)||!db||r.readonly(db,"main")!=1||
           r.prepare(db,sql.c_str(),-1,&q,nullptr)||!q)return Proof::Unavailable;
        unsigned date=0;bool portrait=false,house=false;
        auto left=seeds;
        int state;
        while((state=r.step(q))==100){
            auto group=r.integer(q,0),id=r.integer(q,1);
            if(group==1){
                auto expected=id==16?std::int64_t(candidate):id==1?today:0;
                if((date&id)||r.type(q,2)!=1||r.integer(q,2)!=expected)return Proof::Date;
                date|=unsigned(id);continue;
            }
            auto blob=r.column(q,2);auto n=r.bytes(q,2);
            if(group==0){
#ifdef MK_PLAYER
                if(portrait||identityKey(slot,id,blob,n)!=profile)return Proof::Campaign;
#else
                if(portrait||key(slot,blob,n)!=profile)return Proof::Campaign;
#endif
                portrait=true;
            }else if(group==2){
                if(house||!(arrivals?spawnRows(blob,n,seeds):resident(blob,n,candidate)))return Proof::Roster;
                house=true;
            }else{
                auto it=left.find(id);
                if(group!=3||r.type(q,1)!=1||it==left.end()||!sameCat(blob,n,it->second))return Proof::Cat;
                left.erase(it);
            }
        }
        if(state!=101)return Proof::Unavailable;
        if(!portrait)return Proof::Campaign;
        if(date!=(arrivals?31:7)||today<0)return Proof::Date;
        if(!house)return Proof::Roster;
        return left.empty()?Proof::Verified:Proof::Cat;
    };
    auto result=verify();
    if(q&&r.finish(q))result=Proof::Unavailable;
    if(db&&r.close(db))result=Proof::Unavailable;
    return r.available(file,slot)?result:Proof::Unavailable;
}
}
