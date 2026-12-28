#pragma once
#include "assistant.hpp"
#include "replace_file.hpp"
#include <iomanip>
#include <sstream>
#include <fstream>
#include <filesystem>

namespace mewkit {
inline std::string gainText(const std::string& key,int from,int level){
    if(from==-2)return "主动升级   "+activeUpgrades().at(key)+" → "+key;
    if(from==-1)return key.rfind("A/",0)==0?"新增主动":"新增被动 "+std::to_string(level);
    return std::to_string(from)+" → "+std::to_string(level);
}
// Remember only actual box occupants, keyed by campaign and cat/parents.
// Removing a cat manually is not a return: require a change in retirement
// or defense history before comparing its skill slots.
struct ReturnBook {
    struct Entry {
        int day=-1,reported=-1;
        std::array<Id,2> parents{};
        bool retired=false,defended=false;
        std::map<std::string,int> skills;
        Id seed=0;
    };
    std::string slot;
    std::map<Id,Entry> before;
    bool failed=false;
    std::string data()const{
        std::ostringstream out;
        out<<"MK2 "<<slot<<' '<<before.size()<<'\n';
        for(const auto& [id,e]:before){
            out<<id<<' '<<e.day<<' '<<e.reported<<' '<<e.parents[0]<<' '<<e.parents[1]
                <<' '<<e.seed<<' '<<e.retired<<' '<<e.defended<<' '<<e.skills.size();
            for(auto& [key,lv]:e.skills)out<<' '<<std::quoted(key)<<' '<<lv;
            out<<'\n';
        }
        out<<"END\n";
        return out.str();
    }
    bool read(std::istream& in){
        std::string tag,name;
        size_t count;
        if(!(in>>tag>>name>>count)||(tag!="MK1"&&tag!="MK2")||name!=slot||count>512)return false;
        std::map<Id,Entry> temp;
        for(size_t j=0;j<count;++j){
            Entry e;Id id;size_t n;
            if(!(in>>id>>e.day>>e.reported>>e.parents[0]>>e.parents[1])||
               (tag=="MK2"&&!(in>>e.seed))||!(in>>e.retired>>e.defended>>n)
               ||!id||temp.count(id)||e.day<0||e.day>100000000||n>6||
               (e.reported!=-1&&(e.reported<e.day||e.reported-e.day>2)))return false;
            for(size_t k=0;k<n;++k){
                int lv;std::string key;
                if(!(in>>std::quoted(key)>>lv)||key.size()<3||key.size()>152||lv<0||lv>1000||
                    (key.rfind("A/",0)!=0&&key.rfind("P/",0)!=0)||key.find_first_of("\r\n")!=std::string::npos||
                    !e.skills.emplace(key,lv).second)return false;
            }
            temp.emplace(id,std::move(e));
        }
        if(!(in>>tag)||tag!="END"||(in>>tag)||!in.eof())return false;
        before.swap(temp);return true;
    }
    void bind(const std::string& name,const std::filesystem::path& file,const std::filesystem::path& legacy={}){
        if(name==slot)return;
        *this={};slot=name;
        if(slot.empty()||file.empty())return;
        std::error_code ec;
        auto src=file;
        if(!std::filesystem::exists(src,ec)){
            if(ec||legacy.empty()||!std::filesystem::exists(legacy,ec)){failed=bool(ec);return;}
            src=legacy;
        }
        if(std::filesystem::file_size(src,ec)>512*1024||ec){failed=true;return;}
        std::ifstream in(src,std::ios::binary);
        failed=!read(in);
    }
    bool save(const std::filesystem::path& file)const{
        if(failed||slot.empty()||file.empty()||before.size()>512)return false;
        auto tmp=file;tmp+=L".tmp";
        std::ofstream out(tmp,std::ios::binary|std::ios::trunc);
        out<<data();out.close();
        return out&&storage::replaceClosed(tmp,file);
    }
    // A second automatic team on one date needs an actual change of duty.
    // Neither an empty box nor a change in the countdown proves a return.
    bool returnedForDefense(const RoomSnapshot& s,const World& w,const Profiles& profiles,const Options& cfg)const{
        if(failed||slot.empty()||slot!=w.slot||!w.defense()||!cfg.autoTeam||cfg.teamDay!=s.game_day||
           cfg.outgoing.size()!=4||!s.valid||s.suspended||!s.in_house||w.box.empty())return false;
        int survivors=0;
        for(auto& c:s.cats)if(cfg.outgoing.count(c.id)){
            auto p=profiles.find(c.id);
            if(p==profiles.end()||!p->second.complete||p->second.seed!=cfg.outgoing.at(c.id))return false;
            auto& g=p->second;
            if(g.dead)continue;
            auto i=before.find(c.id);
            if(i==before.end()||i->second.day!=s.game_day||i->second.reported!=s.game_day||
               i->second.seed!=g.seed||!g.seed||g.seed==UINT64_MAX||!c.parents.valid||
               i->second.parents!=c.parents.ids||i->second.retired||i->second.defended||
               !g.retired||g.defended||(!home(c.location_key)&&c.location_key!=w.box))return false;
            ++survivors;
        }
        return survivors>0;
    }
    bool observe(const RoomSnapshot& s,Profiles& profiles,bool defenseReady=false){
        for(auto& [id,g]:profiles)g.gains.clear();
        if(failed||slot.empty()||!s.valid||!s.in_house||s.suspended||s.game_day<0)return false;
        bool changed=false;
        int day=s.game_day;
        for(auto i=before.begin();i!=before.end();){
            auto& e=i->second;
            if(e.day>day||e.reported>day||day-e.day>2||(e.reported>=0&&day>e.reported)){
                i=before.erase(i);changed=true;
            }else ++i;
        }
        for(auto& c:s.cats){
            if(!c.id||!c.details.valid||!c.parents.valid||!profiles.count(c.id))continue;
            auto& g=profiles.at(c.id);
            if(!g.complete||g.dead)continue;
            auto it=before.find(c.id);
            if(it!=before.end()&&(it->second.parents!=c.parents.ids||
               (it->second.seed&&it->second.seed!=g.seed))){
                before.erase(it);changed=true;it=before.end();
            }
            if(c.location_key.rfind("box:",0)==0){
                if(it!=before.end()&&it->second.reported==day){
                    // A confirmed second deployment needs its own baseline.
                    // A queued move or a transient box location is insufficient.
                    auto& e=it->second;
                    if(defenseReady&&!e.retired&&!e.defended&&g.retired&&!g.defended&&
                       e.seed&&e.seed==g.seed&&e.skills==g.skills){
                        e.retired=true;e.day=day;e.reported=-1;changed=true;
                    }
                    continue;
                }
                // During a return the retirement flag can change while the
                // location still resolves to the box. Keep the outgoing slots.
                if(it!=before.end()&&((!it->second.retired&&g.retired)||
                                     (!it->second.defended&&g.defended)))continue;
                if(it!=before.end()&&it->second.day==day&&it->second.seed==g.seed&&it->second.skills==g.skills&&
                   it->second.retired==g.retired&&it->second.defended==g.defended)continue;
                before[c.id]={day,-1,c.parents.ids,g.retired,g.defended,g.skills,g.seed};changed=true;
            }else if(home(c.location_key)&&it!=before.end()){
                auto& e=it->second;
                if((e.retired||!g.retired)&&(e.defended||!g.defended))continue;
                if(e.reported<0){e.reported=day;changed=true;}
                for(auto& [key,level]:g.skills){
                    auto old=e.skills.find(key);
                    if(old==e.skills.end()){
                        auto base=activeUpgrades().find(key);
                        bool upgraded=base!=activeUpgrades().end()&&e.skills.count(base->second)&&!g.skills.count(base->second);
                        g.gains[key]=upgraded?-2:-1;
                    }else if(old->second<level)g.gains[key]=old->second;
                }
            }
        }
        return changed;
    }
};
}
