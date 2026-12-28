#pragma once
#include "breeding.hpp"
namespace mewkit {
struct ItemInfo {const char *title,*kind,*label;bool quest,parasite;};
inline const ItemInfo* lookupItem(const std::string& id){
    static const std::map<std::string,ItemInfo> catalog={
#include "equipment.inl"
    };
    auto it=catalog.find(id);
    return it==catalog.end()?nullptr:&it->second;
}
struct Armory {
    int blanks=-1;
    bool inventory=false,quests=false,classes=false;
    std::multiset<std::string> backpack,storage;
    std::map<std::string,int> chapters;
    std::set<std::string> unlocked,active;
};
inline bool freeSlot(const Genes& g,const std::string& slot){
    if(!g.gearKnown)return false;
    for(auto& key:g.worn){
        auto existing=lookupItem(key);
        if(!existing||slot==existing->kind)return false;
    }
    static const std::pair<const char*,const char*> locks[]={
#include "locks.inl"
    };
    for(auto& [key,kind]:locks)if(slot==kind&&g.has(key))return false;
    return true;
}
inline bool keepEquipment(const Genes& g,int npc){
    if(!g.gearKnown)return true;
    for(auto& id:g.worn){
        auto item=lookupItem(id);
        if(npc!=0||!item||!item->parasite||item->quest)return true;
    }
    return false;
}
struct Mission {
    std::string source,issue;
    std::string area;
    int reward=0,chapter=0;
    Id holder=0,wearer=0;
    bool selected=false;
};
inline Mission locateItem(const Armory& a,const Profiles& profiles,const std::string& key){
    Mission m;
    if(key.empty())return m;
    m.selected=true;
    auto item=lookupItem(key);
    if(!item||!item->quest)m.issue="未知任务物品";
    else if(!a.quests||!a.inventory)m.issue="无法核对任务或库存";
    else if(!a.active.count(key))m.issue="任务已不在列表，请重新选择";
    if(!m.issue.empty())return m;
    auto count=a.backpack.count(key)+a.storage.count(key);
    int chapter=a.chapters.count(key)?a.chapters.at(key):-1;
    if(count)m.source=a.backpack.count(key)?"背包":"仓库";
    for(auto& [id,g]:profiles){
        if(g.dead)continue;
        for(auto& name:g.worn)if(name==key){
            ++count;m.holder=id;m.source="已佩戴";
            chapter=g.itemChapter.count(key)?g.itemChapter.at(key):-1;
        }
    }
    if(count!=1)m.issue=count?"同名物品不唯一":"未找到物品";
    else{
        static const std::map<int,std::pair<const char*,int>> destinations={
#include "destinations.inl"
        };
        auto it=destinations.find(chapter);
        if(it==destinations.end())m.issue="任务目的地未知";
        else{m.area=it->second.first;m.reward=it->second.second;m.chapter=chapter;}
    }
    return m;
}
}
