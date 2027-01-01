inline bool home(const std::string& key){
    return room(key)&&key.find("Basement")==std::string::npos;
}
inline Id pipeOccupant(const RoomSnapshot& s){
    if(s.valid&&s.in_house&&s.pipe)for(auto& c:s.cats)
        if(c.active&&c.location==s.pipe)return c.id;
    return 0;
}
struct Effects {
    double comfort=0,stim=0,health=0,evolution=0,appeal=0,suppress=0,risk=0;
#ifdef MK_PF_LIVE
    // Retain per-source observations before positive/negative effects cancel.
    // Only the live adapter reads these fields from individual residents.
    double negativeHealth=0,preventIncest=0,preventKittens=0,allowGayKittens=0;
    void observe(const std::string& key,double value){
        if(key=="Health"&&value<0)negativeHealth-=value;
        if(key=="PreventIncest")preventIncest+=value;
        if(key=="PreventKittens")preventKittens+=value;
        if(key=="AllowGayKittens")allowGayKittens+=value;
    }
#endif
    void add(const Effects& b,int sign=1){
#ifdef MK_PF_LIVE
        negativeHealth+=sign*b.negativeHealth;preventIncest+=sign*b.preventIncest;
        preventKittens+=sign*b.preventKittens;allowGayKittens+=sign*b.allowGayKittens;
#endif
        comfort+=sign*b.comfort;stim+=sign*b.stim;health+=sign*b.health;
        evolution+=sign*b.evolution;appeal+=sign*b.appeal;suppress+=sign*b.suppress;risk+=sign*b.risk;
    }
};
struct Capacity {
    Effects sum;
    int count=0;
    int tenRoom=0; // 1 exploration, -1 existing effect without exploration incentives
    double net()const{return sum.comfort-std::max(0,count-4);}
    void adjust(const Effects& delta,int sign){count+=sign;sum.add(delta,sign);}
    double stress()const{
        if(!count)return 0;
        double d=std::max(0.,-net());
        return d*d+2*d+std::max(0.,-sum.health)*count+std::max(0.,sum.risk)*count;
    }
};
struct Task {
    std::string key;
    int points=0,goal=0;
    bool valid=false,unlocked=false,accepts=false,reward=false;
    int quests=0;
    bool ready()const{return valid&&unlocked&&accepts&&!reward&&points>=0&&points<goal&&quests>=0&&quests<5;}
};
// Native Beanies acceptance checks the size of the string vector at +0x6c0.
inline int questCount(const std::array<Id,3>& p){
    if(p[1]<p[0]||p[2]<p[1]||(!p[0]&&p[2])||(p[1]-p[0])%32||(p[2]-p[0])%32||
       p[2]-p[0]>32*1024||p[1]-p[0]>5*32)return -1;
    return int((p[1]-p[0])/32);
}
inline const char* npcName(int i){
    static const char* names[]={"比尼斯博士","布奇","汀可","弗兰克","杰克宝宝","特蕾茜"};
    return i>=0&&i<6?names[i]:"—";
}
struct RecentFamily {
    std::array<Id,2> parents{};
    std::map<std::string,int> held;
    std::map<std::string,std::map<Id,Id>> offspring; // child ID -> verified seed
    // Keep the two source sets separate. Today's parents may have changed
    // since the night this particular child was first seen.
    using Sources=std::array<std::set<std::string>,2>;
    std::map<Id,Sources> before;
};
struct Outside {
    std::set<std::string> rooms;
    std::string issue;
    Id seed=0;
};
struct Arrival {
    Id id=0;
    std::string room,reason;
    std::vector<std::string> hits;
    int gaps=0,sevens=0,focus=0;
    bool regular=false;
    auto rank()const{return std::make_tuple(!room.empty(),regular,focus,hits.size(),gaps,sevens);}
};
struct World {
#ifdef MK_BETA_PURE
    bool crossed=false;
    std::set<Id> priorFull;
    std::set<std::string> transmittedParts;
#endif
    RecentFamily recent;
    std::map<std::array<Id,2>,int> dryPairs;
    std::map<std::array<Id,2>,int> recentLitters;
    Armory gear;
    bool effects=false,resources=false,defenseKnown=false;
    int food=0,gold=0,countdown=-1,limit=0;
    std::string boss,slot,box;
    std::map<std::string,Capacity> rooms;
    std::map<Id,Effects> aura;
    Family family;
    Id visitorId=0;
    std::map<Id,Outside> outside;
    std::string visitorIssue;
    std::set<std::string> entryRooms;
    std::set<Id> canBox;
    std::map<Id,std::vector<int>> canGive;
    std::array<Task,6> tasks;
    std::string denial;
#ifdef MK_PX_SHARED
    // Non-owning. Only a private snapshot inside px::calculate carries a context.
    px::Context* decision=nullptr;
#endif
    bool defense()const{return defenseKnown&&!boss.empty()&&!countdown;}
};
// Uses constrain the planner. Only the game's furniture can suppress breeding.
enum class RoomUse { Auto, Main, Second, Housing };
enum class DecorSource { All, Placed, Drawer };
using RoomUses=std::map<std::string,RoomUse>;
inline RoomUse roomUse(const RoomUses& uses,const std::string& key){
    auto it=uses.find(key);
    return it==uses.end()?RoomUse::Auto:it->second;
}
inline bool breedingUse(RoomUse role){return role==RoomUse::Main||role==RoomUse::Second;}
inline bool assigned(const RoomUses& uses,RoomUse role){
    return std::any_of(uses.begin(),uses.end(),[&](auto& p){return p.second==role;});
}
inline bool allowNursery(const RoomUses& uses,const std::string& key,bool secondary=false){
    auto need=secondary?RoomUse::Second:RoomUse::Main;
    auto role=roomUse(uses,key);
    return role==need||(role==RoomUse::Auto&&!assigned(uses,need));
}
inline bool setUse(RoomUses& uses,const std::string& key,RoomUse role){
    if(!home(key)||roomUse(uses,key)==role)return false;
    if(breedingUse(role)){
        for(auto it=uses.begin();it!=uses.end();)
            if(it->second==role)it=uses.erase(it);else ++it;
    }
    if(role==RoomUse::Auto)uses.erase(key);else uses[key]=role;
    return true;
}
struct Options {
    RoomUses uses;
    DecorSource decorSource=DecorSource::All;
    std::string quest;
    int chapter=0;
    int recipients=63;
    bool unlocksOnly=false;
    std::set<Id> locked;
    // Player locks protect against departure. Only the legacy planner
    // gives a locked cat a permanent room assignment.
    const std::set<Id>& roomPins()const{
#ifdef MK_PLAYER
        static const std::set<Id> none;
        return none;
#else
        return locked;
#endif
    }
    std::string focus,mateSkill,alternateActive;
    bool fieldGraduate=false,balanceLines=false,skillFallback=false;
    void resetSkillPolicy(){fieldGraduate=balanceLines=skillFallback=false;alternateActive.clear();}
    bool phased=true,parallel=true,explore=false,repeatParts=false,wideExplore=false;
    bool autoRooms=false,autoTeam=false,autoClean=false,autoRemains=false;
#ifdef MK_BETA_PURE
    bool labParts=false,comfortMax=false;
    int pureExtra=3,pureParty=3;
#ifdef MK_PLAYER
    int minRoster=12;
#ifdef MK_PX_SHARED
    // Transient decision inputs, never a command to dispatch.
    enum class Trip { Suggest, Stay, Returned };
    Trip trip=Trip::Suggest;
    bool tenTargets=false;
#endif
    std::set<std::pair<Id,Id>> retiredUnlocked;
    bool allowBorrow=true,autoLockRetired=true;
    bool confirmGive=true,furnish=true;
#endif
#endif
    bool grow=false; // runtime-only in staged FULL7 and follow-up trials
    bool rush=false,autoCull=false;
    bool recoverMoves=false;
    int roomDay=-1,teamDay=-1,plannedRooms=0;
    std::map<Id,Id> outgoing;
    bool autoAdmit=false,newBlood=false,autoBatch=false,complement=false;
    int admitDay=-1;
    Id admitId=0;
#ifdef MK_PLAYER
    std::set<Id> otherArrivals;
    void rememberArrival(int day,Id id){
        if(!id||day<0)return;
        if(admitDay!=day){otherArrivals.clear();admitDay=day;admitId=0;}
        if(!admitId)admitId=id;
        else if(id!=admitId)otherArrivals.insert(id);
    }
#endif
    bool admitted(int day,Id id)const{
        if(day!=admitDay||!id)return false;
#ifdef MK_PLAYER
        if(otherArrivals.count(id))return true;
#endif
        return admitId==id;
    }
};
// Match the game's unlock sequence. A pending reward or an incomplete
// scene is not evidence that another room can actually accept residents.
inline int houseLevel(const World& w){
    static const char* order[]={"room:Floor1_Large","room:Attic","room:Floor1_Small",
                                "room:Floor2_Large","room:Floor2_Small"};
    if(!w.effects||w.rooms.size()>5)return 0;
    for(size_t j=0;j<w.rooms.size();++j)if(!w.rooms.count(order[j]))return 0;
    return int(w.rooms.size());
}
inline bool expandedToday(const Options& cfg,const World& w,int day){
    return cfg.autoRooms&&day>=0&&cfg.roomDay==day&&cfg.plannedRooms>0&&houseLevel(w)>cfg.plannedRooms;
}
