#pragma once
namespace mewkit::px {
inline bool canDepart(const RoomSnapshot& s,const Profiles& g,const World& w,
                      const Options& cfg,const Today& a,Id id){
    auto c=findCat(s,id);
    if(!c||!home(c->location_key)||!c->active||c->record_only||!c->details.valid||
       c->details.age<2||!w.canBox.count(id)||cfg.locked.count(id)||!g.count(id)||
       !a.cats.count(id)||a.cats.at(id).preserveDisease||!w.aura.count(id))return false;
    const auto& v=g.at(id);
    return v.complete&&v.seed&&v.seed!=UINT64_MAX&&!v.dead&&!v.retired&&!v.banned&&
           !v.injuries&&!v.has("D/EternalYouth")&&v.gearKnown&&v.worn.empty();
}

}
