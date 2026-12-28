#include "nights.hpp"
#include "bedtime.hpp"
#include "training.hpp"
namespace {
#include "control.inl"
#ifdef MK_PX_LIVE
#include "player_px_flow.inl"
#endif
#include "move_evidence.inl"
#include "update.inl"
#include "batch.inl"
#ifndef MK_PANEL_TEST
struct MKDecorReader {
    bool drawer(mewkit::Id p){
        auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        return roomcats::ComponentHasType(p,base,".?AVFurnitureBuildingUI@glaiel@@");
    }
    template<class T>bool get(mewkit::Id addr,T& v){return mkRead(addr,v);}
    bool name(mewkit::Id addr,std::string& v){return roomcats::ReadNarrowString(addr,v);}
    bool piece(mewkit::Id p){
        auto base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
        return roomcats::ComponentHasType(p,base,".?AVFurniturePiece@glaiel@@");
    }
};
#endif
#include "player_decor.inl"
#include "remains.inl"
#include "surplus.inl"
#include "cycle.inl"
}
