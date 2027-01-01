#include "player_version.hpp"
#pragma once
#include <windows.h>
#include <filesystem>
#include <map>
#include <string>
#include <cstdio>

// Updated on the HUD thread, only from a complete house view.
namespace player_daily {
inline std::filesystem::path folder;
inline std::string profile,settings;
inline int day=-1,slot=0;
inline unsigned attempts=0;
inline bool active=false;
inline std::map<unsigned long long,std::string> cats;
inline void write(std::string text) noexcept {
    try{
        if(!slot||folder.empty()||day<0)return;
        for(char& c:text)if(c=='\r'||c=='\n')c=' ';
        SYSTEMTIME t{};GetLocalTime(&t);
        char date[64];
        std::snprintf(date,sizeof date,"%04d-%02d-%02d %02d:%02d:%02d",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
        auto line=std::string(date)+" 第"+std::to_string(day)+"天 "+text+"\r\n";
        auto file=folder/(slot<0?std::string("MewKit-daily-temp.log"):"MewKit-daily-"+std::to_string(slot)+".log");
        HANDLE f=CreateFileW(file.c_str(),FILE_APPEND_DATA,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f==INVALID_HANDLE_VALUE)return;
        DWORD n=0;WriteFile(f,line.data(),DWORD(line.size()),&n,nullptr);CloseHandle(f);
    }catch(...){}
}
inline std::string loc(const std::string& s){
    return s.empty()?"屋外":s.rfind("box:",0)==0?"出征箱":s;
}
template<class Snapshot,class Profiles,class Options>
void observe(const Snapshot& s,const std::string& key,const Profiles& genes,const Options& cfg) noexcept {
    try{
        if(!s.in_house||!s.valid||s.suspended||s.game_day<0)return;
        bool named=key.size()>=15&&key.compare(0,14,"steamcampaign0")==0&&key[14]>='1'&&key[14]<='3';
        if(!named&&key!="temporary")return;
        using std::to_string;
        bool first=profile!=key||day!=s.game_day;
        if(first){
            if(day>=0)write("【Mod】本段触发 "+to_string(attempts)+" 次"+(active?"，最后一次未见结束回执":""));
            profile=key;slot=named?key[14]-'0':-1;day=s.game_day;cats.clear();settings.clear();attempts=0;active=false;
        }
        std::map<unsigned long long,std::string> now;
        std::string batch;
        int housed=0,box=0,outside=0,dead=0;
        for(const auto& c:s.cats){
            if(c.record_only||!c.active)continue;
            auto id=c.id;
            auto g=genes.find(id);
            bool died=g!=genes.end()&&g->second.dead;
            if(died)++dead;
            else if(c.location_key.empty())++outside;
            else if(c.location_key.rfind("box:",0)==0)++box;
            else ++housed;
            auto& v=now[id];v=loc(c.location_key);
            if(c.details.valid){
                auto& d=c.details;
                v+=std::string(" ")+(d.sex==0?"公":d.sex==1?"母":d.sex==2?"无性":"未知")+" 年龄="+to_string(d.age)+" 遗传=";
                for(auto x:d.genetic)v+=to_string(x)+",";
                v+=" 实际=";for(auto x:d.real)v+=to_string(x)+",";
                for(auto& x:d.good)v+=" 好="+x.name;
                for(auto& x:d.bad)v+=" 坏="+x.name;
                for(auto& x:d.diseases)v+=" 病="+x.name;
            }else v+=" 资料未齐";
            if(c.details.valid&&(g==genes.end()||!g->second.complete||!g->second.gearKnown||
                                !g->second.seed||g->second.seed==UINT64_MAX||!c.parents.valid))
                v+=" 扩展资料未齐";
            if(c.parents.valid)v+=" 双亲="+to_string(c.parents.ids[0])+","+to_string(c.parents.ids[1]);
            if(g!=genes.end()){
                if(died)v+=" 已死亡";
                if(g->second.retired)v+=" 已退休";
                if(g->second.injuries)v+=" 伤="+to_string(g->second.injuries);
            }
            if(cfg.locked.count(id))v+=" 已锁";
            if(!cats.count(id)||cats.at(id)!=v)batch+=" | #"+to_string(id)+" "+v;
        }
        for(auto& old:cats)if(!now.count(old.first))batch+=" | #"+to_string(old.first)+" 离开可见名单";
        if(first||!batch.empty()){
            write(std::string(first?"【猫况】":active?"【执行中变化】":"【家园变化】")+
                "在家="+to_string(housed)+" 箱内="+to_string(box)+" 屋外="+to_string(outside)+" 遗体="+to_string(dead)+batch);
            cats.swap(now);
        }
        std::string options="下限="+to_string(cfg.minRoster)+" 出征="+to_string(cfg.pureParty)+" 借亲本="+to_string(cfg.allowBorrow)+
            " 额外留猫="+to_string(cfg.pureExtra)+" 摆家具="+to_string(cfg.furnish)+" 确认投送="+to_string(cfg.confirmGive)+" 锁猫=";
        for(auto id:cfg.locked)options+=to_string(id)+",";
        if(first)write("【Mod】v" MK_PLAYER_VERSION " 本段尚未执行 "+options);
        else if(options!=settings)write("【玩家】设置变更 "+options);
        settings=options;
    }catch(...){}
}
inline void event(const std::string& msg) noexcept {
    try{
        if(!slot)return;
        auto is=[&](const char* p){return msg.rfind(p,0)==0;};
        if(is("MK_INPUT ")){write("【玩家】"+msg.substr(9));return;}
        if(is("MK_PLAYER start ")){++attempts;active=true;}
        if(is("MK_PLAYER end ")){active=false;write("【Mod】结束 "+msg.substr(14));return;}
        if(is("MK_PLAYER approve")){write("【玩家】"+msg.substr(10));return;}
        if(is("MK_GIVE ok ")||is("MK_GIVE wait ")||is("MK_GIVE steamcampaign")){
            auto p=msg.find("steamcampaign");
            auto q=msg.find(' ',p);
            if(q!=msg.npos)write("【Mod】投送 "+msg.substr(q+1));
            return;
        }
        if(is("MK_PLAYER ")||is("MK_REMAINS result ")||is("MK_FURN ")||is("MK_PF ")||is("MK_CHECK ")||is("MK_MOVE ")||is("MK_CULL ")||
           is("Cat move:")||is("Cat action:")){
            auto line=msg;
            auto p=line.find(" seed=");
            if(p!=line.npos)line.erase(p,line.find(' ',p+1)-p);
            p=line.find("box:");
            if(p!=line.npos)line.replace(p,line.find(' ',p)-p,"出征箱");
            write((is("Cat ")&&!active?"【操作回执】":"【Mod】")+line);
        }
    }catch(...){}
}
}
