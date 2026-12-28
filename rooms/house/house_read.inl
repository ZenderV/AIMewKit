#include "assistant.hpp"
#include "cat_actions.hpp"
#include "campaign.hpp"
#ifdef MK_PLAYER
#include "donation_disk.hpp"
#endif
#include "lab.hpp"
namespace {
#ifdef MK_PLAYER
std::string mkSaveIssue,mkSaveBase;
bool mkKeepLiveHouse(const roomcats::RoomSnapshot& s);
#endif
void mkThreshold(int npc,mewkit::Task& t){
    static const std::map<std::string,std::pair<int,int>> thresholds{
#include "favor.inl"
    };
    auto it=thresholds.find(t.key);
    if(it!=thresholds.end()&&it->second.first==npc)t.goal=it->second.second;
}
#ifndef MK_PANEL_TEST
mewkit::Id mkDirector(const roomcats::RoomSnapshot&s);
bool mkLabProbe(){
    namespace lab=mewkit::lab;
    if(lab::staged&&!lab::fault){
        auto image=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        std::string root,file,opened;
        if(!roomcats::ReadNarrowString(image+0x13c58f0,root)||root!=lab::rootName){
            lab::fault=true;Log("MK_LAB stage=root-changed");
        }else if(!g_has_house||!g_snapshot.valid||!g_snapshot.in_house){
            lab::matched=false;
            return false;
        }else{
            auto d=mkDirector(g_snapshot);
            if(!d||!roomcats::ReadNarrowString(d+0x548,file)||!roomcats::ReadNarrowString(d+0x4b0,opened)){
                lab::matched=false;return true;
            }
            if(!lab::exact(root,file,opened)){
                lab::fault=true;Log("MK_LAB stage=database-mismatch");
            }else{
                if(!lab::matched){
                    static mewkit::campaign::Reader reader;
                    auto name=reader.read(std::filesystem::u8path(opened),"steamcampaign02");
                    if(name.empty())return true;
                    if(name!=lab::profile){
                        lab::fault=true;Log("MK_LAB stage=profile-mismatch");
                    }else{
                        lab::matched=true;Log("MK_LAB stage=database-B-verified");
                    }
                }
                return lab::fault;
            }
        }
    }
    if(!mewkit::lab::probe())return false;
    static ULONGLONG next=0;
    static std::string previous;
    auto now=GetTickCount64();
    if(now>=next){
        next=now+1500;
        auto image=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        std::string root;
        if(!roomcats::ReadNarrowString(image+0x13c58f0,root))root.clear();
        std::string category=mewkit::lab::classify(root);
        if(previous!=category){
            Log("MK_LAB probe assistant=paused root="+category);
            previous=category;
        }
    }
    return true;
}
template<class T> bool mkRead(mewkit::Id addr,T& val){
    return addr&&roomcats::ReadBytes(addr,&val,sizeof(val));
}
mewkit::Id mkDirector(const roomcats::RoomSnapshot&s){
    mewkit::Id d=0,db=0;
    auto image=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    if(!s.cat_database||!mkRead(image+0x13dac30,d)||!d||!mkRead(d+0x598,db)||db!=s.cat_database)return 0;
    return d;
}
bool mkSaveName(mewkit::Id director,std::string& name){
#ifdef MK_PLAYER
    std::string declared,opened;
    roomcats::ReadSaveString(director+0x548,declared);
    roomcats::ReadSaveString(director+0x4b0,opened);
    name=mewkit::campaign::saveName(declared.empty()?opened:declared);
    return !name.empty()&&(opened.empty()||mewkit::campaign::saveName(opened)==name);
#else
    return roomcats::ReadNarrowString(director+0x548,name);
#endif
}
std::filesystem::path mkSavePath(mewkit::Id director,const std::string& name){
    auto image=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    std::string root;
#ifdef MK_PLAYER
    roomcats::ReadSaveString(image+0x13c58f0,root);
    std::string opened;
    if(!roomcats::ReadSaveString(director+0x4b0,opened))
        roomcats::ReadSaveString(director+0x548,opened);
    return mewkit::campaign::savePath(name,opened,root);
#else
    if(!roomcats::ReadNarrowString(image+0x13c58f0,root)||root.empty())return {};
    return std::filesystem::u8path(root)/"saves"/name;
#endif
}
std::string mkSlot(const roomcats::RoomSnapshot&s,mewkit::campaign::Morning* arrival=nullptr){
    static mewkit::campaign::Cache cache;
    if(arrival)*arrival={};
    if(mewkit::lab::probe()||(mewkit::lab::staged&&!mewkit::lab::matched))return {};
    auto d=mkDirector(s);std::string file;
#ifdef MK_PLAYER
    if(mkKeepLiveHouse(s))return {};
    mkSaveBase.clear();
    mkSaveIssue=d?"slot-filename":"house-owner";
#endif
    if(!d||!mkSaveName(d,file)||file.size()!=19||file.substr(15)!=".sav"){
        cache={};return {};
    }
    auto base=file.substr(0,15);
#ifdef MK_PLAYER
    if(!mewkit::campaign::knownSlot(base)){cache={};return {};}
    mkSaveBase=base;
    static std::string issue;
    mkSaveIssue=issue;
#endif
    auto now=GetTickCount64();
    auto fetch=[&]()->std::string{
        try{
            static mewkit::campaign::Reader reader;
#ifdef MK_PLAYER
            issue=mkSaveIssue="path-invalid";
            auto path=mkSavePath(d,file);
            auto name=reader.read(path,base,&cache.arrival,true);
            issue=mkSaveIssue=reader.issue;
            if(reader.founder&&!name.empty()){
                // Missing portrait. Check the loaded house against an actual
                // resident in a second read before binding locks or actions.
                using namespace mewkit::campaign;
                bool matched=false;
                int attempts=0;
                for(auto& c:s.cats){
                    if(!c.active||c.record_only||!mewkit::home(c.location_key)||!c.details.valid)continue;
                    auto g=mewkit::genes(c.id,c.details.revision);
                    if(!g||!g->complete||!g->seed||g->seed==UINT64_MAX)continue;
                    auto proof=confirm(reader,path,name,s.game_day,c.id,Seeds{{c.id,g->seed}});
                    if(proof==Proof::Verified){matched=true;break;}
                    if(++attempts==4||proof!=Proof::Roster)break;
                }
                if(!matched){issue=mkSaveIssue="founder-resident";return {};}
                issue=mkSaveIssue="founder";
            }
            if(path!=mkSavePath(d,file)){issue=mkSaveIssue="path-changed";return {};}
#else
            auto image=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
            std::string root;
            if(!roomcats::ReadNarrowString(image+0x13c58f0,root)||root.empty())return {};
            auto path=std::filesystem::u8path(root)/"saves"/file;
            auto name=reader.read(path,base,&cache.arrival);
#endif
            std::string check;
            if(d==mkDirector(s)&&mkSaveName(d,check)&&check==file)return name;
#ifdef MK_PLAYER
            issue=mkSaveIssue="slot-changed";
#endif
        }catch(...){}
        return {};
    };
    auto profile=cache.resolve(base,s.cat_database,s.game_day,mewkit::clean::menuGeneration.load(),now,fetch);
    if(arrival&&!profile.empty()){
        // An overnight house can become visible before its transaction commits.
        if(cache.arrival.day!=s.game_day&&now>=cache.retry){
            cache.retry=now+2000;
            if(fetch()!=profile)cache.arrival={};
        }
        *arrival=cache.arrival;
    }
    return profile;
}
bool mkKeys(mewkit::Id address,size_t limit,std::set<std::string>& keys){
    std::array<mewkit::Id,3> p{};
    if(!mkRead(address,p)||p[1]<p[0]||p[2]<p[1]||(!p[0]&&p[2])||(p[1]-p[0])%32||
       (p[2]-p[0])%32||p[2]-p[0]>32*1024||p[1]-p[0]>32*limit)return false;
    for(auto q=p[0];q!=p[1];q+=32){
        std::string id;
        if(!roomcats::ReadNarrowString(q,id)||id.empty()||id.size()>150||!keys.insert(id).second)return false;
    }
    return true;
}
bool mkInventory(mewkit::Id list,std::multiset<std::string>& out,std::map<std::string,int>& chapters){
    using mewkit::Id;
    Id head=0,n=0,node=0;
    if(!mkRead(list+8,head)||!head||!mkRead(list+16,n)||n>512||!mkRead(head,node))return false;
    std::set<Id> seen;
    while(node!=head){
        std::string key;
        if(!node||seen.size()>=n||!seen.insert(node).second||!roomcats::ReadNarrowString(node+0x20,key)||
           key.empty()||key.size()>150)return false;
        auto item=mewkit::lookupItem(key);
        if(item&&item->quest){
            signed char chapter=-1;
            if(!mkRead(node+0x18+0x58,chapter))return false;
            chapters[key]=chapter;
        }
        if(!mkRead(node,node))return false;
        out.insert(key);
    }
    return seen.size()==n;
}
bool mkEffects(mewkit::Id address,mewkit::Effects& out){
    std::array<mewkit::Id,3> v{};
    if(!mkRead(address,v)||v[1]<v[0]||v[2]<v[1]||(v[1]-v[0])%40||v[2]-v[0]>40*4096)return false;
    for(auto p=v[0];p<v[1];p+=40){
        std::string key;double val;
        if(!roomcats::ReadNarrowString(p,key)||!mkRead(p+32,val)||!std::isfinite(val)||std::abs(val)>100000)return false;
#ifdef MK_PF_LIVE
        out.observe(key,val);
#endif
        if(key=="Comfort")out.comfort+=val;
        if(key=="Stimulation")out.stim+=val;
        if(key=="Health")out.health+=val;
        if(key=="Evolution")out.evolution+=val;
        if(key=="Appeal")out.appeal+=val;
        if(key=="BreedSuppression")out.suppress+=val;
        if(key=="FightRisk")out.risk+=val;
    }
    return true;
}
mewkit::World mkWorld(roomcats::RoomSnapshot& s,bool npc){
    using namespace mewkit;
    World w;
    auto d=mkDirector(s);if(!d||!s.valid||!s.in_house||s.suspended)return w;
    campaign::Morning arrival;
    w.slot=mkSlot(s,&arrival);
    Id inventory=0,progress=0;
    w.resources=mkRead(d+0x5a0,inventory)&&inventory&&mkRead(inventory+0xb0,w.food)&&mkRead(inventory+0xb4,w.gold);
    w.limit=clean::foodLimit.limit(s.cat_database,s.scene);
    if(w.limit>0)w.food=std::min(w.food,w.limit);
    else w.resources=false;
    w.defenseKnown=mkRead(d+0x5a8,progress)&&progress&&roomcats::ReadNarrowString(progress+0x458,w.boss)&&mkRead(progress+0x478,w.countdown);
    auto& gear=w.gear;
    Id bags=0;
    gear.inventory=mkRead(d+0x588,bags)&&bags&&mkInventory(bags+0x38,gear.backpack,gear.chapters)&&mkInventory(bags+0x78,gear.storage,gear.chapters);
    gear.classes=mkKeys(d+0x38+0xc0,64,gear.unlocked)&&gear.unlocked.count("Colorless");
    gear.quests=progress&&mkKeys(progress+0x6c0,5,gear.active);
    if(!inventory||!mkRead(inventory+0xb8,gear.blanks)||gear.blanks<0||gear.blanks>10000)gear.blanks=-1;
    if(progress)for(int i=0;i<6;++i){
        auto address=progress+0x48+0x78*i;
        auto& t=w.tasks[i];unsigned char unlocked=0,accepts=0,reward=0;
        t.valid=mkRead(address+0x50,unlocked)&&mkRead(address+0x51,accepts)&&mkRead(address+0x48,reward)&&
            mkRead(address+0x40,t.points)&&roomcats::ReadNarrowString(address+0x18,t.key)&&
            unlocked<=1&&accepts<=1&&reward<=1&&t.points>=0;
        if(!t.valid)continue;
        t.unlocked=unlocked;t.reward=reward;t.accepts=accepts;mkThreshold(i,t);
        if(i==0){
            std::array<Id,3> ptr{};
            t.quests=mkRead(progress+0x6c0,ptr)?questCount(ptr):-1;
        }
    }
    int boxes=0;
    for(auto& l:s.locations)if(l.kind==LocationKind::Box){w.box=l.key;++boxes;}
    if(boxes!=1)w.box.clear();
    std::vector<Id> stack;
    for(auto& c:s.cats)if(c.parents.valid){
        w.family[c.id]=c.parents.ids;
        for(auto parent:c.parents.ids)if(parent)stack.push_back(parent);
    }
    std::set<Id> visited;
    while(!stack.empty()&&visited.size()<4096){
        Id id=stack.back();stack.pop_back();
        if(w.family.count(id)||!visited.insert(id).second)continue;
        std::array<Id,2> parents{};
        if(!roomcats::ReadParentIds(s.cat_database+0x38,id,parents))continue;
        w.family[id]=parents;
        for(auto parent:parents)if(parent&&parent<id)stack.push_back(parent);
    }
    for(auto& c:s.cats)if(home(c.location_key)&&c.active&&!c.record_only){
        if(!w.box.empty())for(auto& o:CatMoveChoices(s,c.id))if(o.enabled&&o.destination.key==w.box)w.canBox.insert(c.id);
        if(npc)for(auto& o:CatNpcChoices(s,c.id))if(o.npc>=0&&o.npc<=5){
            if(o.enabled)w.canGive[c.id].push_back(o.npc);
            else if(w.denial.empty()||o.transient)w.denial=o.reason;
        }
    }
    if(!ReadPopulationComfort(s))return w;
    // A loose resident can coexist with this morning's visitors.
    // The original move checks also run again at queue and native commit time.
#ifdef MK_PLAYER
    // The game owns the admission decision. Collect usable destinations for
    // the actual outdoor actors even if no morning record has been saved.
    for(auto& c:s.cats)if(c.location_key.empty()&&visitor(s,c.id)){
        auto& o=w.outside[c.id];
        if(!mkEffects(c.component+0xA0,w.aura[c.id])){o.issue="房间效果待确认";continue;}
        for(auto& choice:CatMoveChoices(s,c.id))if(choice.enabled&&home(choice.destination.key))
            o.rooms.insert(choice.destination.key);
    }
#else
    int outsiders=0;
    for(auto& c:s.cats)if(c.location_key.empty())++outsiders;
    if(outsiders>4)w.visitorIssue="房外超过四只，暂停接纳";
    if(outsiders>=2&&outsiders<=4)for(auto& c:s.cats)if(c.location_key.empty()){
        auto& o=w.outside[c.id];
        Id transform=0;double x=0;
        if(!visitor(s,c.id)){o.issue="不符合两岁无双亲来猫条件，保留原位";continue;}
        if(arrival.mercy==1){o.issue="今日有救济来猫，保留原位";continue;}
        if(!mkRead(c.component+0x40,transform)||!transform||!mkRead(transform+0x80,x)||
           !std::isfinite(x)||x>0||x< -100||!mkEffects(c.component+0xA0,w.aura[c.id])){
            o.issue="位置或房间效果待确认";continue;
        }
        for(auto& choice:CatMoveChoices(s,c.id))if(choice.enabled&&home(choice.destination.key))
            o.rooms.insert(choice.destination.key);
    }
    if(outsiders==1)w.visitorIssue="房外猫来源待核实";
    if(outsiders==1)for(auto& c:s.cats)if(c.location_key.empty()&&visitor(s,c.id)){
        Id transform=0;double x=0;
        if(!mkRead(c.component+0x40,transform)||!transform||!mkRead(transform+0x80,x)||
           !std::isfinite(x)||x>=0||x< -100||!mkEffects(c.component+0xA0,w.aura[c.id]))break;
        w.visitorId=c.id;
        if(arrival.mercy==1)w.visitorIssue="今日有救济来猫，留待手动确认";
        else if(arrival.matches(s.game_day,c.id))w.visitorIssue.clear();
        for(auto& o:CatMoveChoices(s,c.id))if(o.enabled&&home(o.destination.key))w.entryRooms.insert(o.destination.key);
        break;
    }
#endif
    for(auto& l:s.locations)if(home(l.key)){
        if(!findRoom(s,l.key)||!mkEffects(l.component+0x140,w.rooms[l.key].sum))return w;
    }
    for(auto& c:s.cats)if(home(c.location_key)&&c.active&&!c.record_only){
        if(!w.rooms.count(c.location_key)||!mkEffects(c.component+0xA0,w.aura[c.id]))return w;
        ++w.rooms.at(c.location_key).count;
    }
    for(auto& l:s.locations)if(home(l.key)){
        double calc=l.comfort_base;
        for(auto& c:s.cats)if(c.location_key==l.key&&w.aura.count(c.id))calc+=w.aura.at(c.id).comfort;
        if(std::abs(calc-w.rooms.at(l.key).sum.comfort)>.001)return w;
    }
    w.effects=!w.rooms.empty()&&w.rooms.size()<=5&&mkDirector(s)==d;
    return w;
}
#else
mewkit::World fixture;
std::string mkSlot(const roomcats::RoomSnapshot&){return fixture.slot;}
mewkit::World mkWorld(roomcats::RoomSnapshot&,bool){return fixture;}
#endif
}
