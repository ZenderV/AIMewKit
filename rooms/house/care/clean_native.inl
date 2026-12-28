#ifdef MK_PLAYER
#include "player_furniture.hpp"
#endif
// Included in the pinned host's native UI tick translation unit.
namespace mewkit::clean {
struct NativeWorld {
    Ptr base,scene;
    template<class T> static bool get(Ptr p,T& v){return roomcats::ReadBytes(p,&v,sizeof(v));}
    static Ptr at(Ptr p){Ptr v{};return get(p,v)?v:0;}
    bool signature() const {
        unsigned char bytes[16]{};
        auto matches=[&](Ptr addr,const char* expected,size_t n){
            return get(base+addr,bytes)&&std::memcmp(bytes,expected,n)==0;
        };
        return matches(0x2ef980,"\x48\x83\xec\x28\x48\x8b\x89\xd8\x02\x00\x00\x48\x85\xc9\x74\x2f",16)
            &&matches(0x2ef9d0,"\x40\x53\x48\x83\xec\x50\x48\x8b\xd9\x48\x8b\x89\xd8\x02\x00\x00",16)
            &&matches(0x2efa05,"\x48\x8d\x15\xcc\xc1\xbe\x00\xe8\xcf\xc4\xab\x00\x85\xc0\x0f",15)
            &&matches(0x2efb9a,"\x48\x8b\x93\xe0\x02\x00\x00\x48\x8b\x0d\xf8\xad\x0e\x01\xe8",15)
            &&matches(0xedbbd8,"poop",5);
    }
    Ptr db() const {
        const Ptr d=at(base+0x13dac30);
        return d?at(d+0x598):0;
    }
    bool ready(Ptr owner) const {
        using namespace roomcats;
        if(!scene || !owner || db()!=owner || !MewUI_IsSceneReadyForUITick(reinterpret_cast<void*>(scene))
           || HasPendingCatMove() || HasPendingCatAction() || NewbornBatchActive()
           || (GetAsyncKeyState(VK_LBUTTON)&0x8000) || (GetAsyncKeyState(VK_RBUTTON)&0x8000))return false;
        const auto s=ReadFocusedRoom(base,false);
        return s.valid && s.in_house && !s.suspended && s.scene==scene && s.cat_database==owner;
    }
    bool list(std::vector<Ptr>& out) const {
        struct List{std::uint32_t capacity,size;Ptr data;};
        List v{};
        if(!get(at(scene+0x18),v)||v.size==0||v.size>v.capacity||v.size>100000||!v.data)return false;
        out.resize(v.size);
        return roomcats::ReadBytes(v.data,out.data(),v.size*sizeof(Ptr));
    }
    static bool isPoop(Ptr base,Ptr p) noexcept {
        __try {return reinterpret_cast<unsigned char(__fastcall*)(Ptr)>(base+0x2ef980)(p)!=0;}
        __except(EXCEPTION_EXECUTE_HANDLER){state.stop();return false;}
    }
    bool member(Ptr p,const char* type) const {
        return p && roomcats::ComponentHasType(p,base,type) && at(p+0x20)==scene &&
            MewUI_IsComponentInScene(reinterpret_cast<void*>(scene),reinterpret_cast<void*>(p));
    }
    bool identify(Ptr p,Item& out) const {
        if(!p||!roomcats::ComponentHasType(p,base,".?AVFurniturePiece@glaiel@@"))return false;
        const Ptr record=at(p+0x2d8), room=at(p+0x48);
        if(!record||!room)return false;
        std::string key;
        if(!roomcats::ReadNarrowString(record+8,key)||!matches(key))return false;
        if(!member(p,".?AVFurniturePiece@glaiel@@") || !member(room,".?AVFurnitureGrid@glaiel@@")
           || !get(p-8,out.generation) || !isPoop(base,p))return false;
        out.piece=p;out.record=record;out.room=room;
        return true;
    }
    bool pop(Ptr p) const noexcept {
        __try {
            reinterpret_cast<void(__fastcall*)(Ptr)>(base+0x2ef9d0)(p);
            // The game invalidates the furniture entry and schedules the component for disposal.
            if(!MewUI_IsComponentInScene(reinterpret_cast<void*>(scene),reinterpret_cast<void*>(p)))return true;
            Ptr record=1;
            return get(p+0x2d8,record)&&!record;
        } __except(EXCEPTION_EXECUTE_HANDLER){return false;}
    }
};
}
#ifdef MK_PLAYER
#include "player_furniture_native.inl"
#endif
namespace mewkit::clean {
// Use the same UI-thread capacity query as the optional pantry mod. No writes.
inline int readLimit(Ptr base,Ptr scene)noexcept{
    __try {
        if(std::memcmp(reinterpret_cast<void*>(base+0x1e36e0),"\x48\x89\x5c\x24\x10\x48\x89\x74\x24\x18\x57\x48\x83\xec\x70",15))return 0;
        if(!MewUI_IsSceneReadyForUITick(reinterpret_cast<void*>(scene)))return 0;
        auto at=NativeWorld::at;
        auto table=at(scene+0x20);if(!table)return 0;
        auto list=at(table+0x4460);unsigned count=0;
        if(!list||!NativeWorld::get(list+12,count)||count!=1)return 0;
        auto array=at(list+16);if(!array)return 0;
        auto house=at(array);
        if(!house||at(house)!=base+0xf10158||at(house+0x20)!=scene||
           !MewUI_IsComponentInScene(reinterpret_cast<void*>(scene),reinterpret_cast<void*>(house)))return 0;
        auto value=reinterpret_cast<int(__fastcall*)(void*)>(base+0x1e36e0)(reinterpret_cast<void*>(house));
        return value>=1&&value<=100000?value:0;
    }__except(EXCEPTION_EXECUTE_HANDLER){return 0;}
}
inline void tick(Ptr base,Ptr scene){
    NativeWorld world{base,scene};
    static const bool valid=world.signature();
    if(!valid){state.stop();return;}
    const Ptr db=world.db();
    static ULONGLONG nextLimit=0;
    if(!db||!scene){foodLimit.clear();nextLimit=0;}
    else if(GetTickCount64()>=nextLimit||foodLimit.db!=db||foodLimit.scene!=scene){
        int amount=readLimit(base,scene);
        foodLimit.clear();foodLimit.value=amount;foodLimit.scene=scene;foodLimit.db=db;
        nextLimit=GetTickCount64()+(amount?1000:250);
    }
#ifdef MK_PLAYER
    furniture::tick(base,scene);
#endif
    if(state.failed)return;
    if(!scene){
        state.once=false;
        // The scene registry is unavailable early in startup. Only query it
        // after a house has been bound to this live database.
        if(!state.owner)return;
        if(!db||state.owner!=db||MewUI_GetSceneByName("MainMenu")||MewUI_GetSceneByName("TitleScreen")||
           MewUI_GetSceneByName("SaveSelection")){
            ++menuGeneration;
            state.reset();
        }
        return;
    }
    state.bind(db);
    static ULONGLONG next=0;
    const ULONGLONG now=GetTickCount64();
    if((!state.automatic&&!state.once)||now<next)return;
    auto result=step(state,world);
    next=now+(result==Result::Removed?130:result==Result::Empty?850:220);
}
}
