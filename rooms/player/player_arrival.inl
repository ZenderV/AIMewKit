#ifdef MK_PLAYER
// Entry is a temporary placement, not a decision about breeding or retention.
// Use the current house (including the effects of earlier entries in this batch).
bool mkPlayerEntry(mewkit::Roster& dest){
    using namespace mewkit;
    const auto& s=g_snapshot;
    if(clickRun.mode!=PlayerClick::Arrange||!clickRun.cleaned||clickRun.guestsDone||
       !clickRun.current(s)||today.remains||mkRemains.id||mkOriginCard.preparing||
       !dest.same(s)||dest.running||!dest.selected.empty()||!dest.plans.empty()||
       !world.effects||!world.defenseKnown||world.defense()||!today.complete)return false;
    auto next=dest;
    next.autoSources.clear();
    for(auto& c:s.cats)next.autoSources[c.id]=c.location_key;
    auto rooms=world.rooms;
    auto add=[&](Id id,const std::set<std::string>& choices,Id seed){
        auto cat=visitor(s,id);
        if(!cat||!profiles.count(id)||!world.aura.count(id))return;
#ifdef MK_PX_LIVE
        if(px::unreadable(*cat,profiles))return;
#endif
        const auto& g=profiles.at(id);
        if(!g.complete||g.dead||!seed||seed==UINT64_MAX||g.seed!=seed)return;
        const roomcats::CatLocation* best=nullptr;
        std::tuple<bool,double,double,int> score{};
        for(const auto& key:choices){
            auto target=findRoom(s,key);
            if(!target||!home(key)||!rooms.count(key))continue;
            auto after=rooms.at(key);
            after.adjust(world.aura.at(id),1);
            auto rank=std::make_tuple(after.sum.risk<=0&&after.sum.evolution<=0&&after.sum.health>=0,
                                      -after.stress(),after.net(),-after.count);
            if(!best||rank>score){score=rank;best=target;}
        }
        if(!best)return;
        next.plans[id]={id,"",best->key,cat->generation,best->generation};
        rooms.at(best->key).adjust(world.aura.at(id),1);
    };
    if(world.outside.empty()){
        auto id=world.visitorId;
        if(id&&world.visitorIssue.empty()&&profiles.count(id))
            add(id,world.entryRooms,profiles.at(id).seed);
    }else{
        for(auto& [id,o]:world.outside)if(o.issue.empty()&&profiles.count(id))
            add(id,o.rooms,o.seed?o.seed:profiles.at(id).seed);
    }
    if(next.plans.empty())return false;
    dest=std::move(next);
    return true;
}
#endif
