// Included after rapidLayout. Preview only. The live admission commits
// one cat at a time and always replans from the native room receipt.
inline bool competeForSeat(const RoomSnapshot& s,const Profiles& profiles,const World& w,
                           const Options& cfg,const Today& plan,Arrival& row){
    const auto room=findRoom(s,row.room);
    if(!plan.pure||!plan.safe||!row.regular||!room||!visitor(s,row.id)||
       !w.rooms.count(row.room)||!w.aura.count(row.id)||!plan.cats.count(row.id)||
       !profiles.count(row.id)||cfg.roomPins().count(row.id))return false;
    const auto& guest=profiles.at(row.id);
    if(!guest.complete||guest.dead||!guest.seed||guest.seed==UINT64_MAX||
       !guest.gearKnown||!guest.worn.empty()||!guest.founderMetadata)return false;
    auto site=w;
    auto& cap=site.rooms.at(row.room);
    cap.adjust(site.aura.at(row.id),1);
    if(cap.count>roomPlaces(cap,false)||cap.sum.suppress>.99)return false;
    if(!site.family.count(row.id))site.family[row.id]={};
    if(site.family.at(row.id)!=std::array<Id,2>{})return false;
    RoomSnapshot roster=s;
    CatIndex index;
    for(auto& c:roster.cats){
        if(c.id==row.id){c.location_key=row.room;c.location=room->component;}
        index.emplace(c.id,&c);
    }
    auto edges=pairs(roster,profiles,{},0,false);
    edges.erase(std::remove_if(edges.begin(),edges.end(),[&](const Pair& p){
        return cfg.roomPins().count(p.a)||cfg.roomPins().count(p.b)||
               !profiles.at(p.a).complete||!profiles.at(p.b).complete;
    }),edges.end());
    Today joined=plan;
    ++joined.housed;
    joined.sevens.build(edges,index);
    joined.pure=false;joined.pureKeep.clear();
    Kinship kin{site.family};
    if(!rapidLayout(roster,profiles,site,cfg,edges,kin,joined,row.id)||
       !joined.pure||!joined.safe||!joined.pureKeep.count(row.id)||
       joined.pureKeep.size()>size_t(joined.pureBudget))return false;
    auto member=[&](const Pair& p){return p.a==row.id||p.b==row.id;};
    bool parent=member(joined.pair)||member(joined.backup);
    for(auto& item:joined.additionalPairs)parent|=member(item.second);
    row.reason=row.gaps?"纯属性试配可补缺项":parent?"纯属性试配入选亲本":"纯属性试配入选后备";
    return true;
}
