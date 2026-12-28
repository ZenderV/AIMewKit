#pragma once
#include "lab.hpp"
#include "campaign.hpp"
#include <fstream>
#include <cstdint>
#include <map>

namespace mewkit::overnight {
enum class Step:int {Off,House,Request,Events,Complete,Stopped};
// UI thread only. A new receipt or a different office must show its own
// disabled exit during speech before we may leave after the last line.
struct RewardExit {
    std::uint64_t cat=0;
    std::uintptr_t scene=0;
    ULONGLONG readySince=0;
    bool spoke=false,sent=false;
    bool observe(std::uint64_t id,std::uintptr_t office,bool speaking,bool ready,ULONGLONG now,ULONGLONG settle=1200){
        if(id!=cat){*this={};cat=id;}
        if(!id||sent)return false;
        if(scene!=office||!office){scene=office;spoke=false;readySince=0;}
        if(!office)return false;
        if(speaking)spoke=true;
        if(!spoke||speaking||!ready){readySince=0;return false;}
        if(!readySince)readySince=now;
        if(now<readySince+settle)return false;
        sent=true;return true;
    }
};
enum class Block { None, Choice, Script, Missing, Busy, Scan };
inline const char* blockName(Block b){
    switch(b){
    case Block::Choice:return "manual-choice";
    case Block::Script:return "manual-script";
    case Block::Missing:return "no-ok";
    case Block::Busy:return "button-busy";
    case Block::Scan:return "unverified-buttons";
    default:return "ok";
    }
}
inline Block settlementBlock(unsigned count,bool found,bool other,bool verified){
    if(count>1||other)return Block::Choice;
    if(!found)return Block::Missing;
    return verified?Block::None:Block::Scan;
}
struct Run {
    std::atomic<Block> block{Block::None};
    // The panel publishes only a fully settled House. The game's UI tick
    // consumes it once, then handles just the associated Interstitial scene.
    std::atomic<Step> step{Step::Off};
    std::atomic<int> day{-1},last{-1},events{0};
    // last == 0 means the first native newborn with seven base 7s.
    std::atomic<std::uint64_t> winner{0};
    std::atomic<int> rewardNpc{-1};
    std::atomic<bool> turbo{false},held{false};
    std::atomic<int> speech{0};
    // Only the panel thread reviews the fresh morning before it can
    // schedule a delivery, move or admission on the accelerated cadence.
    int reviewedDay=-1;
    std::atomic<std::uint64_t> quickReward{0};
    // Published with Step::Request, consumed by the UI thread before EndDay.
    struct Reserve {std::uint64_t id=0,seed=0;};
    Reserve returnTeam[4]{};
    unsigned returnCount=0;
    bool mutationProbe=false,finiteStock=false;
    std::map<std::uint64_t,std::string> previous;
    bool untilSeven()const{return last==0;}
    bool seekBirth()const{return finiteStock||untilSeven();}
    bool qualifies(std::uint64_t id,int age,bool full,std::uint64_t a,std::uint64_t b)const{
        return seekBirth()&&step==Step::House&&age==1&&full&&id>a&&id>b&&a&&b&&a!=b&&
            !previous.count(id)&&previous.count(a)&&previous.count(b)&&
            !previous.at(a).empty()&&previous.at(a)==previous.at(b);
    }
    std::atomic<std::uintptr_t> house{0};
    std::atomic<ULONGLONG> since{0};
    bool init(std::istream& in,const std::string& profile,int today,ULONGLONG now){
        std::string tag,id,end,extra;
        int start,n=0;
        if(step!=Step::Off||!(in>>tag>>id>>start))return false;
        if(tag=="MKD2"){
            std::string goal;
            if(!(in>>goal)||goal!="FULL7")return false;
        }else if(tag=="MKD3"){
            if(start!=11||!(in>>n)||n!=1)return false;
        }else if(tag=="MKD4"){
            if(start!=12||!(in>>n)||n!=2)return false;
        }else if(tag=="MKD5"){
            if(start<11||!(in>>n)||n!=5-(start-11)%5)return false;
        }else if(tag!="MKD1"||!(in>>n)||n<1||n>365)return false;
        if(!(in>>end)||end!="END"||
           id!=profile||id.empty()||start!=today||start<3||start>100000||
           (in>>extra)||!in.eof())return false;
        mutationProbe=tag=="MKD3"||tag=="MKD4";
        finiteStock=tag=="MKD5";
        day=today;last=n?today+n:0;since=now;step=Step::House;return true;
    }
    bool active()const{return step==Step::House||step==Step::Request||step==Step::Events;}
    bool fast()const{return turbo&&active()&&!held&&lab::staged&&!lab::fault;}
    bool awaitingReview(int today)const{
        return turbo&&(held||!lab::matched||lab::fault||step!=Step::House||
                      today!=day||(seekBirth()&&reviewedDay!=today));
    }
    bool finished()const{
        const auto value=step.load();
        return value==Step::Complete||value==Step::Stopped;
    }
    bool ask(int today,std::uintptr_t scene,ULONGLONG now){
        if(step!=Step::House||today!=day||(!untilSeven()&&today>=last)||!scene||awaitingReview(today))return false;
        house=scene;since=now;step=Step::Request;return true;
    }
    bool submit(std::uintptr_t scene,ULONGLONG now){
        if(!scene||house!=scene||step!=Step::Request)return false;
        Step expected=Step::Request;
        since=now;events=0;
        return step.compare_exchange_strong(expected,Step::Events);
    }
    bool accept(int next,ULONGLONG now){
        if(step!=Step::Events||next!=day+1||(!untilSeven()&&next>last))return false;
        day=next;since=now;house=0;
        step=next==last&&!finiteStock?Step::Complete:Step::House;
        return true;
    }
    static constexpr ULONGLONG receiptWait=600000;
    // Renew only while the UI thread observes the expected reward office.
    // A late observation must never revive an expired or superseded receipt.
    bool observeRewardOffice(int npc,ULONGLONG now){
        auto start=since.load();
        if(step!=Step::House||npc<0||npc>=6||rewardNpc!=npc||
           now<start||now-start>receiptWait)return false;
        return since.compare_exchange_strong(start,now);
    }
    bool expired(ULONGLONG now,bool pendingReward=false)const{
        auto start=since.load();
        // A native tutorial may overlay the reward screen. Never dismiss
        // it blindly or issue a second donation while waiting.
        auto wait=pendingReward&&step==Step::House?receiptWait:120000u;
        return active()&&!held&&now>=start&&now-start>wait;
    }
    const char* haltCause(ULONGLONG now,bool open,bool fault,bool escape,bool pending)const{
        if(!active())return nullptr;
        if(fault)return "lab-fault";
        if(escape)return "escape";
        if(open)return "panel";
        if(!expired(now,pending))return nullptr;
        if(step==Step::House)return pending?"receipt-timeout":"house-timeout";
        return step==Step::Events?"events-timeout":"request-timeout";
    }
};
inline Run run;
inline bool snapshot(const std::filesystem::path& area,const mewkit::campaign::Reader& reader,
                     const std::string& profile,int day){
    namespace fs=std::filesystem;
    auto dir=area/("morning-"+std::to_string(day));
    std::error_code ec;
    // Reader validates the canonical filename. Validate before publishing a
    // numbered copy, so the report process never sees a partial morning.
    if(!fs::create_directory(dir,ec))return false;
    auto copy=dir/"steamcampaign02.sav";
    mewkit::campaign::Morning visit;
    if(!fs::copy_file(area/"saves"/"steamcampaign02.sav",copy,ec)||
       reader.read(copy,"steamcampaign02",&visit)!=profile||visit.day!=day)return false;
    auto output=area/("day-"+std::to_string(day)+".sav");
    if(!MoveFileW(copy.c_str(),output.c_str()))return false;
    fs::remove(dir,ec); // only the empty directory created above
    return true;
}
}
