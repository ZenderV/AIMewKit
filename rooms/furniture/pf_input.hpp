#pragma once
#include "pf_model.hpp"

namespace puref {
inline Home parse(const char* packet) {
    require(packet!=nullptr,"missing furniture packet");
    std::istringstream in(packet);
    in.imbue(std::locale::classic());
    in.exceptions(std::ios::failbit|std::ios::badbit);
    auto count=[&](int limit) {
        int v; in>>v; require(v>=0 && v<=limit,"invalid count");
        return v;
    };
    Home home;
    string magic;
    in>>magic>>home.stage>>home.carriers;
    require((magic=="PF2"||magic=="PF3") && (home.stage=="grow"||home.stage=="seven"||
             home.stage=="stable"||home.stage=="single"),"unsupported furniture stage");
    int items=count(4096),rooms=count(12);
    require(rooms>0,"empty home");
    home.catalog.resize(items); home.stock.resize(items); home.delivery.resize(items);
    for(int i=0;i<items;i++) {
        auto& item=home.catalog[i];
        in>>item.name>>item.special;
        if(i) require(home.catalog[i-1].name<item.name,"unsorted items");
        for(double& v:item.value) in>>v;
        item.body.resize(count(576));
        for(auto& cell:item.body) in>>cell.x>>cell.y>>cell.kind;
        item.feet.resize(count(576));
        for(auto& cell:item.feet) in>>cell.x>>cell.y;
        home.stock[i]=count(10000); home.delivery[i]=count(home.stock[i]);
    }
    home.rooms.resize(rooms);
    for(auto& room:home.rooms) {
        in>>room.name;
        room.w=count(40);room.h=count(20);
        in>>room.grid>>room.invalid;
        require(room.grid.size()==size_t(room.stride()*(room.h+2)) && room.grid.size()<=512,"invalid room grid");
        room.pieces.resize(count(512));
        for(auto& piece:room.pieces) {
            piece.id=count(items-1);
            int x=count(64),y=count(64);
            piece.at=x+room.stride()*y;
        }
        for(double& v:room.value) in>>v;
        in>>room.negativeHealth>>room.count>>room.live>>room.main>>room.older>>room.injured>>room.sick;
        room.conflicts.resize(count(100000));
        for(auto& [w,rival]:room.conflicts) in>>w>>rival;
        in>>room.rank;
        if(room.rank<0) continue;
        require(room.rank<rooms,"invalid pair order");
        in>>room.kinship;
        for(auto* parent:{&room.a,&room.b}) {
            in>>parent->weight>>parent->head>>parent->kind;
            for(int& v:parent->stats) in>>v;
            for(int i=count(64);i>0;i--) {
                int a,b; in>>a>>b;
                parent->defect|=a==-1 && b==0;
            }
        }
    }
    if(magic=="PF3"){
        require(count(12)==rooms,"missing room annotations");
        for(int i=0;i<rooms;++i){
            string key;in>>key;
            auto it=std::find_if(home.rooms.begin(),home.rooms.end(),[&](auto& room){return room.name==key;});
            require(it!=home.rooms.end()&&!it->combined,"duplicate or unknown room");
            it->combined=true;it->transfer=count(1);it->sole=count(1);
        }
        in.exceptions(std::ios::badbit);string extra;
        require(!(in>>extra),"trailing annotations");
    }
    return home;
}
}
