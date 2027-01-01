// Only reversible preferences and protections can come from a live roster.
// These records never supply a campaign id, a receipt or permission to donate.
struct PlayerHouse {
    using Tag=std::pair<MKId,MKId>;
    struct Mark {bool locked=false;int arrived=-1;bool current=false,retiredUnlocked=false;};
    std::map<Tag,Mark> cats;
    std::filesystem::path path;
    bool loaded=false,failed=false,matched=false,pending=false;
    int minimum=12,party=3,extra=3;
    bool borrow=true,furnish=true,autoLockRetired=true;
    static Tag tag(MKId id){
        auto it=profiles.find(id);
        auto seed=it==profiles.end()?0:it->second.seed;
        return {id,seed==UINT64_MAX?0:seed};
    }
    void load(){
        loaded=true;
        auto key=slotName.empty()?mkSaveBase:slotName.substr(0,15);
        if(!mewkit::campaign::knownSlot(key))key="live";
        path=MKSettings().parent_path()/("player-house-"+key+".txt");
        std::error_code ec;
        if(!std::filesystem::exists(path,ec)){failed=bool(ec);return;}
        std::ifstream in(path);
        std::string magic;
        size_t count=0;
        failed=true;
        if(!(in>>magic>>pending>>minimum>>party>>extra>>borrow>>furnish)||
           (magic!="HOUSE1"&&magic!="HOUSE2"&&magic!="HOUSE3")||
           (magic=="HOUSE3"&&!(in>>autoLockRetired))||!(in>>count)||
           minimum<0||minimum>64||party<1||party>4||extra<0||extra>4||count>65536)return;
        for(size_t k=0;k<count;++k){
            Tag t;Mark m;
            if(!(in>>t.first>>t.second>>m.locked>>m.arrived>>m.current)||(magic!="HOUSE1"&&(!(in>>m.retiredUnlocked)||(m.retiredUnlocked&&m.locked)))||!t.first||!t.second||
               t.second==UINT64_MAX||m.arrived< -1||!cats.emplace(t,m).second)return;
        }
        if(!(in>>magic)||magic!="END")return;
        failed=false;
    }
    // A manual unlock applies only to this individual, never to a reused number.
    void setLock(MKId id,bool lock){
        auto t=tag(id);
        if(lock){
            preferences.locked.insert(id);
            preferences.retiredUnlocked.erase(t);
        }else{
            preferences.locked.erase(id);
            if(t.second&&profiles.at(id).retired)preferences.retiredUnlocked.insert(t);
        }
    }
    bool protectRetired(const roomcats::RoomSnapshot& s){
        if(!preferences.autoLockRetired)return false;
        bool changed=false;
        for(auto& c:s.cats){
            if(!c.active||c.record_only||!c.component||!c.id||preferences.locked.count(c.id)||
               (!mewkit::home(c.location_key)&&c.location_key.rfind("box:",0)!=0))continue;
            auto t=tag(c.id);
            if(!t.second||preferences.retiredUnlocked.count(t))continue;
            auto& g=profiles.at(c.id);
            if(!g.complete||g.dead||!g.retired)continue;
            setLock(c.id,true);changed=true;
            Log("MK_PLAYER 退休自动锁定 #"+std::to_string(c.id));
        }
        return changed;
    }
    bool restore(const roomcats::RoomSnapshot& s){
        if(!loaded)load();
        if(failed||(!mkLiveOnly()&&!pending))return false;
        bool changed=false;
        for(auto& c:s.cats){
            auto it=cats.find(tag(c.id));
            if(it==cats.end())continue;
            if(!matched&&mkLiveOnly()&&it->second.current){
                preferences.minRoster=minimum;preferences.pureParty=party;preferences.pureExtra=extra;
                preferences.allowBorrow=borrow;preferences.furnish=furnish;
                preferences.autoLockRetired=autoLockRetired;
                matched=true;
            }
            if(it->second.retiredUnlocked&&profiles.at(c.id).retired){
                changed|=preferences.locked.erase(c.id)!=0;
                changed|=preferences.retiredUnlocked.insert(it->first).second;
            }else if(it->second.locked){
                changed|=preferences.locked.insert(c.id).second;
                changed|=preferences.retiredUnlocked.erase(it->first)!=0;
            }
            if(it->second.arrived==s.game_day&&!preferences.admitted(s.game_day,c.id)){
                if(preferences.admitDay!=s.game_day){
                    preferences.admitDay=s.game_day;preferences.admitId=c.id;preferences.otherArrivals.clear();
                }else if(!preferences.admitId)preferences.admitId=c.id;
                else preferences.otherArrivals.insert(c.id);
            }
        }
        return changed&&!mkLiveOnly();
    }
    void save(const roomcats::RoomSnapshot& s){
        if(!loaded)load();
        if(failed)return;
        bool found=false;
        for(auto& c:s.cats){
            auto t=tag(c.id);
            if(!t.first||!t.second)continue;
            if(!found){
                for(auto& entry:cats)entry.second.current=false;
                found=true;
            }
            cats[t]={bool(preferences.locked.count(c.id)),preferences.admitted(s.game_day,c.id)?s.game_day:-1,true,
                     !preferences.locked.count(c.id)&&bool(preferences.retiredUnlocked.count(t))};
        }
        if(!found)return;
        pending=mkLiveOnly();matched=true;
        minimum=preferences.minRoster;party=preferences.pureParty;extra=preferences.pureExtra;
        borrow=preferences.allowBorrow;furnish=preferences.furnish;
        autoLockRetired=preferences.autoLockRetired;
        auto temp=path;temp+=".tmp";
        std::ofstream out(temp,std::ios::trunc);
        out<<"HOUSE3 "<<pending<<" "<<minimum<<" "<<party<<" "<<extra<<" "<<borrow<<" "<<furnish<<" "<<autoLockRetired<<" "<<cats.size()<<"\n";
        for(auto& [t,m]:cats)out<<t.first<<" "<<t.second<<" "<<m.locked<<" "<<m.arrived<<" "<<m.current<<" "<<m.retiredUnlocked<<"\n";
        out<<"END\n";out.close();
        failed=!out||!mewkit::storage::replaceClosed(temp,path);
    }
} playerHouse;
