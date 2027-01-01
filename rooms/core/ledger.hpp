#pragma once
#include "delivery.hpp"
#include "campaign.hpp"
#include <sstream>
namespace mewkit::ledger {
namespace fs=std::filesystem;
enum class Status { Empty, Legacy, Unreadable, Pending, Verified };
struct Entry {
    Status state=Status::Empty;
    Offer offer;
    Task before;
    Id seed=0;
    bool locked()const{return state!=Status::Empty;}
    bool progressed(const Task& task)const{
        return task.valid&&((task.key==before.key&&task.goal==before.goal&&task.points==before.points+1)
               ||rewardTransition(offer.npc,before,task));
    }
    // A player may have delivered additional cats between two observations.
    // Accept forward progress through known stages, never a silent rollback.
    bool satisfied(const Task& task)const{
        if(!task.valid||task.points<0||task.points>task.goal)return false;
        if(progressed(task))return true;
        if(task.key==before.key&&task.goal==before.goal&&task.points>before.points)return true;
        static const std::map<std::string,std::pair<int,int>> stages{
#include "favor.inl"
        };
        static const std::set<std::pair<std::string,std::string>> edges{
#include "rewards.inl"
        };
        auto expected=stages.find(task.key);
        if(expected==stages.end()||expected->second!=std::make_pair(offer.npc,task.goal))return false;
        std::set<std::string> seen{before.key};
        std::vector<std::string> pending{before.key};
        while(!pending.empty()){
            auto current=pending.back();pending.pop_back();
            for(auto& edge:edges)if(edge.first==current){
                if(edge.second==task.key&&(current!=task.key||before.points==before.goal-1))return true;
                if(seen.insert(edge.second).second)pending.push_back(edge.second);
            }
        }
        return false;
    }
    std::string describe(const RoomSnapshot& s,const World& w,bool yesterday=false)const{
        if(state==Status::Empty)return {};
        if(yesterday&&(state==Status::Legacy||state==Status::Unreadable))return "昨日投送记录不完整，无法核对。";
        if(state==Status::Legacy)return "今日有旧版投送记录，无法确认进度。今日停止投送。";
        if(state==Status::Unreadable)return "今日投送记录不完整或无法读取。今日停止投送。";
        std::string msg=std::string(yesterday?"昨日投送   #":"今日投送   #")+std::to_string(offer.cat)+" → "+(offer.npc==8?"遗弃":npcName(offer.npc));
        msg+=state==Status::Pending?"   仅有开始记录":"   曾核对通过";
        bool present=std::any_of(s.cats.begin(),s.cats.end(),[&](auto& c){return c.id==offer.cat;});
        if(offer.npc==8)return msg+(present?"，仍在名单中，待复核":"。");
        auto& task=w.tasks.at(offer.npc);
        if(!s.in_house||!s.valid||s.suspended||!w.effects||!task.valid)msg+="，等待读取家园";
        else if(present)msg+="，当前名单仍有这只猫，可能尚未落盘或已回档";
        else if(satisfied(task))
            msg+="，当前未见该猫且任务进度吻合";
        else msg+="，当前进度有差异，请核对";
        if(task.valid&&task.goal>0)msg+="（"+std::to_string(before.points)+"/"+std::to_string(before.goal)+
            " → "+std::to_string(task.points)+"/"+std::to_string(task.goal)+"）";
        if(yesterday)return msg+"。";
        return msg+"。此猫不会重复投送。";
    }
};
inline bool validProfile(const std::string& slot){
    return slot.size()==32&&campaign::knownSlot(slot.substr(0,15))&&slot[15]=='-'&&
        slot.find_first_not_of("0123456789abcdef",16)==std::string::npos;
}
inline fs::path file(const fs::path& dir,const std::string& slot,int day){
    return dir/("give-"+slot+"-"+std::to_string(day)+".log");
}
inline std::string row(const Offer& offer,const Task& t,bool finish,Id seed=0){
    return std::string(finish?"verified ":"pending ")+std::to_string(offer.cat)+" "+
        std::to_string(offer.npc)+" "+t.key+" "+std::to_string(t.points)+(seed?" "+std::to_string(seed):"")+"\n";
}
inline Entry parse(const std::string& data){
    static const std::map<std::string,std::pair<int,int>> stages{
        {"discard",{8,1}},
#include "favor.inl"
    };
    std::istringstream src(data);
    Entry e;auto& t=e.before;auto& o=e.offer;
    std::string label;
    if(!(src>>label>>o.cat>>o.npc>>t.key>>t.points)||!o.cat||!stages.count(t.key)||
        o.npc!=stages.at(t.key).first||t.points<0||t.points>=stages.at(t.key).second)
        return {Status::Unreadable};
    t.goal=stages.at(t.key).second;t.valid=t.unlocked=t.accepts=true;
    std::string rest;std::getline(src,rest);
    if(!rest.empty()){
        std::istringstream identity(rest);
        if(!(identity>>e.seed)||!e.seed||e.seed==UINT64_MAX)return {Status::Unreadable};
    }
    if(o.npc==8&&!e.seed)return {Status::Unreadable};
    auto start=row(o,t,false,e.seed);
    if(data==start)e.state=Status::Pending;
    else if(data==start+row(o,t,true,e.seed))e.state=Status::Verified;
    else return {Status::Unreadable};
    return e;
}
struct Day {
    std::vector<Entry> entries;
    Entry last()const{return entries.empty()?Entry{}:entries.back();}
    bool has(Id id)const{
        for(auto& e:entries)if(e.offer.cat==id)return true;
        return false;
    }
    const Entry* blocking(const RoomSnapshot& s,const World& w)const{
        if(entries.empty())return nullptr;
        if(!s.valid||s.suspended||!s.in_house||!w.effects)return &entries.back();
        std::set<int> seen;
        for(auto it=entries.rbegin();it!=entries.rend();++it){
            if(it->state!=Status::Verified)return &*it;
            for(auto& c:s.cats)if(c.id==it->offer.cat)return &*it;
            if(it->offer.npc!=8&&seen.insert(it->offer.npc).second&&!it->satisfied(w.tasks.at(it->offer.npc)))return &*it;
        }
        return nullptr;
    }
    bool blocked(const RoomSnapshot& s,const World& w)const{return blocking(s,w)!=nullptr;}
};
inline Day error(Status state=Status::Unreadable){return Day{{Entry{state}}};}
inline Day parseDay(const std::string& bytes){
    if(bytes.empty())return error();
    Day result;
    std::set<Id> seen;
    for(size_t i=0;i<bytes.size();){
        auto end=bytes.find('\n',i);
        if(end==std::string::npos)return error();
        if(end+1<bytes.size()){
            end=bytes.find('\n',end+1);
            if(end==std::string::npos)return error();
        }
        auto e=parse(bytes.substr(i,end+1-i));
        if(e.state==Status::Unreadable||!seen.insert(e.offer.cat).second)return error();
        result.entries.push_back(e);
        i=end+1;
    }
    return result;
}
inline std::string content(HANDLE h){
    LARGE_INTEGER size{};
    if(!GetFileSizeEx(h,&size)||size.QuadPart<=0||size.QuadPart>16*1024*1024)return {};
    std::string bytes(static_cast<size_t>(size.QuadPart),'\0');DWORD n=0;
    if(!ReadFile(h,bytes.data(),static_cast<DWORD>(bytes.size()),&n,nullptr)||n!=bytes.size())return {};
    return bytes;
}
inline Day readDay(const fs::path& dir,const std::string& slot,int day){
    if(!validProfile(slot)||day<0)return error();
    HANDLE h=CreateFileW(file(dir,slot,day).c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,
                         OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE){
        if(GetLastError()!=ERROR_FILE_NOT_FOUND)return error();
        std::error_code ec;
        if(fs::exists(file(dir,slot.substr(0,15),day),ec))return error(Status::Legacy);
        return ec?error():Day{};
    }
    auto bytes=content(h);CloseHandle(h);return parseDay(bytes);
}
inline Entry read(const fs::path& dir,const std::string& slot,int day){
    return readDay(dir,slot,day).last();
}
// Reconcile all previous actions in this grant before spending another cat.
// Only the newest receipt for a particular recipient describes its live task.
inline std::string continuity(const fs::path& dir,const RoomSnapshot& s,const World& w,
                              const std::vector<Receipt>& completed){
    if(completed.empty())return {};
    if(!s.valid||!s.in_house||s.suspended||!w.effects||!validProfile(w.slot))
        return "家园或授权记录异常";
    std::set<int> checked;
    std::set<Id> gone;
    int until=s.game_day;
    std::map<int,Day> days;
    std::map<int,size_t> remaining;
    for(auto it=completed.rbegin();it!=completed.rend();++it){
        auto& r=*it;
        if(!r.sent||r.slot!=w.slot||r.day<0||r.day>until||s.game_day-r.day>2||
           !gone.insert(r.offer.cat).second)return "前次投送日期、存档或编号异常";
        until=r.day;
        if(!days.count(r.day)){
            days[r.day]=readDay(dir,r.slot,r.day);
            remaining[r.day]=days[r.day].entries.size();
        }
        if(!remaining[r.day])return "前次投送回执缺失";
        auto& e=days.at(r.day).entries[--remaining[r.day]];
        if(e.state!=Status::Verified||!(e.offer==r.offer)||e.before.key!=r.task.key||
           e.seed!=r.seed||e.before.points!=r.task.points||e.before.goal!=r.task.goal)return "前次投送回执缺失或不符";
        if(std::any_of(s.cats.begin(),s.cats.end(),[&](auto& c){return c.id==r.offer.cat;}))
            return "已送出的猫重新出现 #"+std::to_string(r.offer.cat);
        if(r.offer.npc!=8&&checked.insert(r.offer.npc).second&&!e.satisfied(w.tasks.at(r.offer.npc)))
            return std::string(npcName(r.offer.npc))+" 的进度与前次投送不符";
    }
    return {};
}
inline fs::path destination(const fs::path& dir,const Receipt& r){
    if(dir.empty()||r.day<0)return {};
    auto dest=file(dir,r.slot,r.day);
    bool individual=false;
#ifdef MK_PLAYER
    // No campaign key. Keep a separate, exclusive receipt for this exact cat.
    if(r.slot.empty()&&r.offer.cat&&r.seed&&r.seed!=UINT64_MAX){
        individual=true;
        dest=dir/("give-house-"+std::to_string(r.offer.cat)+"-"+std::to_string(r.seed)+"-"+std::to_string(r.day)+".log");
    }
#endif
    return individual||validProfile(r.slot)?dest:fs::path{};
}
// Only for a synchronous queue rejection. Never undo a submitted or uncertain action.
inline bool withdrawRejected(const fs::path& dir,const Receipt& r){
    auto dest=destination(dir,r);
    if(dest.empty()||r.sent)return false;
    HANDLE h=CreateFileW(dest.c_str(),GENERIC_READ|GENERIC_WRITE|DELETE,0,nullptr,
                         OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    auto bytes=content(h);
    auto pending=row(r.offer,r.task,false,r.seed);
    bool ok=false;
    if(parseDay(bytes).last().state==Status::Pending&&bytes.size()>=pending.size()&&
       bytes.compare(bytes.size()-pending.size(),pending.size(),pending)==0){
        LARGE_INTEGER keep{};
        keep.QuadPart=static_cast<LONGLONG>(bytes.size()-pending.size());
        if(keep.QuadPart){
            ok=SetFilePointerEx(h,keep,nullptr,FILE_BEGIN)&&SetEndOfFile(h)&&FlushFileBuffers(h);
        }else{
            FILE_DISPOSITION_INFO remove{TRUE};
            ok=SetFileInformationByHandle(h,FileDispositionInfo,&remove,sizeof(remove));
        }
    }
    return CloseHandle(h)&&ok;
}
inline bool write(const fs::path& dir,const Receipt& r,bool finish){
    auto dest=destination(dir,r);
    if(dest.empty())return false;
    bool individual=r.slot.empty();
    auto start=row(r.offer,r.task,false,r.seed);
    if(parse(start).state!=Status::Pending)return false;
    auto previous=individual?(finish?Status::Pending:Status::Empty):read(dir,r.slot,r.day).state;
    if(finish?previous!=Status::Pending:(previous!=Status::Empty&&previous!=Status::Verified))return false;
    // Do not append a completion to a truncated, unrelated or already
    // verified receipt. Inspect and append through the same exclusive handle.
    HANDLE h=CreateFileW(dest.c_str(),GENERIC_READ|FILE_APPEND_DATA,0,nullptr,
                         previous==Status::Empty?CREATE_NEW:OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    auto day=previous==Status::Empty?Day{}:parseDay(content(h));
    auto last=day.last();
    bool allowed=finish?(last.state==Status::Pending&&row(last.offer,last.before,false,last.seed)==start):
        ((last.state==Status::Empty||last.state==Status::Verified)&&!day.has(r.offer.cat));
    auto line=finish?row(r.offer,r.task,true,r.seed):start;
    DWORD n=0;
    bool ok=allowed&&WriteFile(h,line.data(),static_cast<DWORD>(line.size()),&n,nullptr)
         &&n==line.size()&&FlushFileBuffers(h);
    CloseHandle(h);return ok;
}
}
