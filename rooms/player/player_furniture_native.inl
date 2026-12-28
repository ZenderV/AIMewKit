#include "player_furniture.hpp"
// Steam 27561992 only. Move existing entries via the game's House UI tick.
// A drawer entry has no FurniturePiece actor. Materialize its existing id,
// exactly as the drawer does. Never grant, delete, or rewrite a database row.
namespace mewkit::furniture {
using Native=clean::NativeWorld;
static P at(P p){return Native::at(p);}
template<class T> static bool read(P p,T& v){return Native::get(p,v);}
static bool room(P p,const std::string& name){
    std::string key;
    return roomcats::ReadNarrowString(p,key)&&key==name;
}
static bool present(const Native& n,const Item& i){
    unsigned char flags=0;
    if(!i.id||!i.record||at(i.record)!=i.id||!room(i.record+8,i.key)||
       !room(i.record+0x30,i.room)||!read(i.record+0x28,flags)||flags!=i.flags)return false;
    if(!i.actor)return !i.grid&&i.room.empty();
    int x,y;unsigned short moving=0;
    return n.member(i.actor,".?AVFurniturePiece@glaiel@@")&&at(i.actor+0x318)==i.record&&
        at(i.actor+0x320)==i.id&&at(i.actor+0x48)==i.grid&&
        read(i.actor+0x2f0,moving)&&!moving&&read(i.record+0x50,x)&&read(i.record+0x54,y)&&
        x==i.x&&y==i.y;
}
// Codes 12-16 are returned before any game mutation.
static int validate(const Native& n,const Job& j){
    if(j.scene!=n.scene||j.menu!=clean::menuGeneration||j.index>=j.items.size())return 1;
    if(!n.ready(j.owner))return 12;
    if(!n.member(j.drawer,".?AVFurnitureBuildingUI@glaiel@@"))return 13;
    auto s=roomcats::ReadFocusedRoom(n.base,false);
    if(s.generation!=j.generation||s.game_day!=j.day||s.cat_database!=j.owner||!s.valid||s.suspended)return 1;
    for(auto off:{0x4b0,0x4d8,0x4da,0x4db}){
        unsigned char v=1;if(!read(j.scene+off,v)||v)return 12;
    }
    if(j.grid&&(!n.member(j.grid,".?AVFurnitureGrid@glaiel@@")||!room(j.grid+0x40,j.room)))return 14;
    auto& selected=j.items[j.index];
    if(selected.key=="poop"||selected.key=="autofeeder"||selected.grid==j.grid||
       (selected.grid&&!n.member(selected.grid,".?AVFurnitureGrid@glaiel@@")))return 14;
    unsigned count=0;
    if(!read(j.drawer+0x4c,count)||count>2048)return 13;
    P data=at(j.drawer+0x50);
    std::set<P> stock;
    for(unsigned k=0;k<count;++k){
        P record=data?at(data+8*k):0;
        if(!record||!stock.insert(record).second)return 13;
    }
    for(auto& i:j.items){
        if(!i.actor&&!stock.erase(i.record))return 13;
        if(!present(n,i))return i.actor?15:16;
    }
    return stock.empty()?0:13;
}
static int move(P b,Job& j)noexcept{
    const Item& a=j.items[j.index];
    using Unary=void(__fastcall*)(P);
    auto lift=reinterpret_cast<Unary>(b+0x2fd730);
    auto put=reinterpret_cast<void(__fastcall*)(P,P)>(b+0x2fd590);
    auto store=reinterpret_cast<Unary>(b+0x96e060);
    auto fits=reinterpret_cast<unsigned char(__fastcall*)(P,P,int)>(b+0x2fd1c0);
    __try{
        P actor=a.actor;
        if(!actor){
            P entity=reinterpret_cast<P(__fastcall*)(P)>(b+0x98aa70)(j.scene);
            if(!entity)return 2;
            P id=a.id;
            actor=reinterpret_cast<P(__fastcall*)(P,P,P*)>(b+0x1b2fa0)(j.scene,entity,&id);
            if(!actor||at(actor+0x318)!=a.record||at(actor+0x48)||at(actor+0x320)!=a.id)return 3;
        }
        P transform=at(actor+0x38);
        if(!transform||!at(actor+0x50)||!at(actor+0x58))return 4;
        auto pos=reinterpret_cast<double*>(transform+0x80);
        double old[3]={pos[0],pos[1],pos[2]};
        if(j.grid){
            P origin=at(j.grid+0x38);
            if(!origin)return 5;
            auto base=reinterpret_cast<const double*>(origin+0x80);
            // Native load uses ceil((12 - 0.5) * scale) for each axis.
            double sx=pos[7],sy=pos[8];
            if(std::abs(sx)!=1.||std::abs(sy)!=1.){
                if(!a.actor)store(actor);
                return 6;
            }
            double x=0,y=0;
            bool ok=false;
            // Test alternate cells before lifting. Commit at most one move.
            for(size_t k=0;k<j.cells.size();++k){
                x=base[0]+j.cells[k].first+std::ceil(11.5*sx);
                y=base[1]+j.cells[k].second+std::ceil(11.5*sy);
                pos[0]=x;pos[1]=y;pos[2]=0;
                __try {ok=fits(actor,j.grid,0)!=0;}
                __finally {std::memcpy(pos,old,sizeof(old));}
                if(ok){j.x=j.cells[k].first;j.y=j.cells[k].second;break;}
            }
            if(!ok){
                if(!a.actor)store(actor);
                return 7;
            }
            if(a.actor)lift(actor);
            pos[0]=x;pos[1]=y;pos[2]=0;
            put(actor,j.grid);
            int rx=0,ry=0;
            if(at(actor+0x48)!=j.grid||!read(a.record+0x50,rx)||!read(a.record+0x54,ry)||rx!=j.x||ry!=j.y){
                lift(actor);
                if(a.actor){std::memcpy(pos,old,sizeof(old));put(actor,a.grid);}
                else store(actor);
                return 8;
            }
        }else{
            lift(actor);
            store(actor); // Retire only the scene entity, keep the entry.
        }
        return 0;
    }__except(EXCEPTION_EXECUTE_HANDLER){return 9;}
}
inline void tick(P base,P scene){
    int expected=Queued;
    if(!phase.compare_exchange_strong(expected,Working))return;
    error=1;
    try{
        error=validate({base,scene},job);
        if(!error){
            error=move(base,job);
            // FurnitureBuildingUI rebuilds the set of placed IDs on its
            // update. Invalidate the drawer for that update, not mid-move.
            *reinterpret_cast<unsigned char*>(job.drawer+0x58)=1;
            if(!error&&!room(job.items[job.index].record+0x30,job.room))error=10;
        }
    }catch(...){error=11;}
    phase=error?Rejected:Applied;
}
}
