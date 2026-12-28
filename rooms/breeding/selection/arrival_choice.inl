inline bool specialVisitor(const Cat& c,const Genes& g){
    static const std::set<std::string> names={
#include "stray_names.inl"
    };
    static const std::set<std::array<int,6>> templates={
#include "stray_parts.inl"
    };
    auto name=c.name;
    for(auto at=name.find("\xe2\x80\x8b");at!=std::string::npos;at=name.find("\xe2\x80\x8b"))name.erase(at,3);
    return names.count(name)||templates.count(g.appearance);
}
// A seven on the wrong side of a cross does not replace a mate. Reserve
// just one usable source for each missing locus of the leading breeder.
// A juvenile is a prospective mate only; never count it in tonight's pairs.
struct ComplementSources {
    const Cat* lead=nullptr;
    std::map<int,const Cat*> mates;
    int missing=0;
};
inline ComplementSources complementSources(const RoomSnapshot& s,const Profiles& profiles,
                                           const Options& cfg,const Today& plan){
    ComplementSources out;
    if(!cfg.rush)return out;
    std::vector<const Cat*> pool;
    auto rank=[&](const Cat& c){
        auto& g=profiles.at(c.id);
        return std::make_tuple(genetic7(c),g.aging!=2,eligible(c,g),g.fertility*g.libido,-c.details.age,c.id);
    };
    for(auto& c:s.cats){
        if(!home(c.location_key)||!c.active||c.record_only||!c.details.valid||!knownOrigin(c)||
           !profiles.count(c.id)||cfg.roomPins().count(c.id)||plan.explorer==c.id||
           (cfg.autoTeam&&std::find(plan.team.begin(),plan.team.end(),c.id)!=plan.team.end()))continue;
        auto& g=profiles.at(c.id);
        bool young=c.details.age==1&&!g.banned&&!g.has("D/EternalYouth")&&g.fertility>0;
        if(!g.complete||g.dead||(!young&&!eligible(c,g)))continue;
        pool.push_back(&c);
        if(!out.lead||rank(c)>rank(*out.lead))out.lead=&c;
    }
    if(!out.lead||genetic7(*out.lead)<3||genetic7(*out.lead)==7)return {};
    auto& lead=*out.lead;auto& parent=profiles.at(lead.id);
    int gaps=127&~sevenMask(lead);
    out.missing=gaps;
    for(auto c:pool){
        auto& mate=profiles.at(c->id);
        if(!matchesPair(lead,parent,*c,mate))continue;
        if(lead.details.age>1&&c->details.age>1&&
           (mateWeight(lead,parent,*c,mate)<=0||mateWeight(*c,mate,lead,parent)<=0))continue;
        int adds=gaps&sevenMask(*c);
        for(int bit=1;bit<=64;bit<<=1)if(adds&bit){
            auto& choice=out.mates[bit];
            if(!choice||rank(*c)>rank(*choice))choice=c;
            out.missing&=~bit;
        }
    }
    return out;
}
// D100: one six-stat parent and just one usable LCK source. A second
// source can replace the first without increasing the seven-stat ceiling.
// Count residents, not edges. Never reserve more than one alternate.
inline Id lastLocusMate(const RoomSnapshot& s,const Profiles& profiles,const Options& cfg,
                        const Today& a,const Cat& donor){
    if(!cfg.rush||!cfg.complement||!cfg.newBlood||cfg.autoTeam||!cfg.uses.empty()||
       !a.safe||a.perfect||a.remains||a.explorer||a.holdBox||a.pair.cover!=7||
       !a.backup.a||a.secondary.empty()||a.secondary==a.nursery||
       cfg.roomPins().count(donor.id)||!profiles.count(donor.id))return 0;
    auto& g=profiles.at(donor.id);
    // supply counts eligible adults only. A compatible kitten is a
    // prospective replacement, never a second adult on the current night.
    bool resident=home(donor.location_key);
    bool young=resident&&donor.details.age==1&&!g.dead&&!g.banned&&!g.has("D/EternalYouth")&&
        g.fertility>0&&g.libido>0;
    if(!g.complete||g.aging==2||(!young&&!eligible(donor,g)))return 0;
    int count=resident&&!young?2:1;
    for(Id id:{a.pair.a,a.pair.b}){
        if(id==donor.id||cfg.roomPins().count(id)||!profiles.count(id))continue;
        auto parent=findCat(s,id);
        if(!parent||!knownOrigin(*parent)||genetic7(*parent)!=6||(!resident&&closeKin(*parent,donor)))continue;
        auto& mate=profiles.at(id);
        if(!mate.complete||!eligible(*parent,mate)||!matchesPair(*parent,mate,donor,g)||
           mateWeight(*parent,mate,donor,g)<=0||mateWeight(donor,g,*parent,mate)<=0)continue;
        int gap=127&~sevenMask(*parent);
        for(int j=0;j<7;++j)if(gap==(1<<j)&&a.supply[j]==count&&(sevenMask(donor)&gap))return id;
    }
    return 0;
}
#ifdef MK_BETA_PURE
inline bool competeForSeat(const RoomSnapshot&,const Profiles&,const World&,const Options&,
                           const Today&,Arrival&);
#endif
inline void assessVisitor(const RoomSnapshot& s,const Profiles& profiles,const World& w,const Options& cfg,
        const std::set<std::string>& goals,const std::array<int,7>& supply,const Today& plan,
        const std::set<std::string>& rooms,Arrival& row){
    auto id=row.id;
    if(!row.reason.empty())return;
    if(id&&profiles.count(id)){
        auto guest=visitor(s,id);auto& data=profiles.at(id);
        if(guest&&specialVisitor(*guest,data)){row.reason="可能是特殊来猫，请手动确认";return;}
        if(!data.gearKnown||!data.worn.empty()||!data.founderMetadata||data.banned){
            row.reason="来猫有装备或特殊记录，请手动确认";return;
        }
    }
    if(!id)return;
    if(!profiles.count(id)||!w.aura.count(id)||!plan.complete||!w.effects){row.reason="资料或房间效果不全";return;}
    if(!w.resources||w.food<plan.housed+4){row.reason="未确认接纳后仍有三份余粮";return;}
    if(!w.defenseKnown||w.defense()){row.reason="守家或日程待确认";return;}
    auto c=visitor(s,id);auto& g=profiles.at(id);
    if(!c||!g.complete||!eligible(*c,g)||g.retired||g.defended||g.injuries||g.act||g.chapter||
       (!c->details.marker.empty()&&c->details.marker!="None")){row.reason="来源、状态或经历不符";return;}
    row.regular=true;
    row.sevens=genetic7(*c);
    bool disease=plan.cats.at(id).preserveDisease;
    std::string why;
    for(auto& key:goals)if(g.has(key)){
#ifdef MK_BETA_PURE
        if(plan.pure&&cfg.focus.empty()&&goals.size()==1&&key.rfind("M/",0)==0&&
           !plan.perfect&&!w.crossed&&w.priorFull.empty())continue;
#endif
        row.hits.push_back(key);
        if(key==cfg.focus)row.focus+=2;
        if(key==cfg.mateSkill)++row.focus;
        if(why.empty())why="携带关注目标";
    }
    for(int i=0;i<7;++i)if(!supply[i]&&c->details.genetic[i]==7)++row.gaps;
    if(cfg.roomPins().count(id)){row.reason="已锁定";return;}
#ifdef MK_BETA_PURE
    // Defer ordinary admissions to the resident planner. Keep the live
    // identity, unlock, food, gear and safe entry checks in this function.
    const bool compete=plan.pure&&cfg.autoRooms&&cfg.autoAdmit&&cfg.autoCull&&
        cfg.complement&&why.empty()&&(cfg.focus.empty()||!g.has(cfg.focus));
    if(compete)why="纯属性试配";
#endif
    if(why.empty()&&row.gaps)why="补齐缺失的单项 7";
    if(why.empty()&&row.sevens==7)why="补充全 7 新血";

    bool newBlood=false;
    if(why.empty()&&cfg.rush&&cfg.complement&&cfg.autoAdmit&&row.sevens&&plan.bestCoverage<7){
        auto sources=complementSources(s,profiles,cfg,plan);
        if(sources.lead&&(sources.missing&sevenMask(*c))){
            auto& lead=*sources.lead;auto& mate=profiles.at(lead.id);
            if(matchesPair(*c,g,lead,mate)&&(lead.details.age==1||
               (mateWeight(*c,g,lead,mate)>0&&mateWeight(lead,mate,*c,g)>0))){
                why="补上 #"+std::to_string(lead.id)+" 缺少的互补配偶";
                newBlood=true;
            }
        }
    }
    // A house can contain every 7 while all viable carriers of the
    // missing axes have the same sex as the most promising breeder.
    if(why.empty()&&cfg.complement&&cfg.autoAdmit&&plan.bestCoverage<7&&row.sevens){
        int best=plan.bestCoverage;
        Id partner=0;
        for(auto& other:s.cats){
            if(!home(other.location_key)||cfg.roomPins().count(other.id)||!profiles.count(other.id)||
               !knownOrigin(other)||plan.explorer==other.id||
               (cfg.autoTeam&&std::find(plan.team.begin(),plan.team.end(),other.id)!=plan.team.end()))continue;
            auto& mate=profiles.at(other.id);
            if(!mate.complete||!eligible(other,mate)||!matchesPair(*c,g,other,mate)||closeKin(*c,other)||
               mateWeight(*c,g,other,mate)<=0||mateWeight(other,mate,*c,g)<=0)continue;
            int coverage=0;
            for(int bits=sevenMask(*c)|sevenMask(other);bits;bits&=bits-1)++coverage;
            if(coverage>=4&&coverage>best){best=coverage;partner=other.id;}
        }
        if(partner){
            why="与 #"+std::to_string(partner)+" 互补，可配组合覆盖 "+std::to_string(best)+" 项 7";
            newBlood=true;
        }
    }
    bool alternate=false;
    if(why.empty()&&cfg.autoAdmit&&row.sevens&&!returnCount(s,w)){
        if(auto id=lastLocusMate(s,profiles,cfg,plan,*c)){
            bool waiting=std::any_of(s.cats.begin(),s.cats.end(),[&](const Cat& k){
                return home(k.location_key)&&k.details.age==1&&lastLocusMate(s,profiles,cfg,plan,k)==id;
            });
            if(!waiting){
                why="为六项 7 的 #"+std::to_string(id)+" 补一只互补后备";
                alternate=newBlood=true;
            }
        }
    }
    if(why.empty()&&cfg.newBlood&&cfg.autoAdmit){
        Kinship kin{w.family};
        for(auto& other:s.cats){
            if(!home(other.location_key)||cfg.roomPins().count(other.id)||!profiles.count(other.id)||
               !knownOrigin(other)||((cfg.autoTeam||!cfg.complement)&&
               std::find(plan.team.begin(),plan.team.end(),other.id)!=plan.team.end())||
               plan.explorer==other.id)continue;
            auto& mate=profiles.at(other.id);
            if(!mate.complete||!eligible(other,mate)||!matchesPair(*c,g,other,mate)||closeKin(*c,other))continue;
            if(mateWeight(*c,g,other,mate)==0||mateWeight(other,mate,*c,g)==0)continue;
            bool rescue=false,shared=false;
            for(auto& [key,line]:plan.lines)
                if(key!="P/SKILLSHARE"&&mate.has(key)&&line.partners.empty())rescue=true;
            for(auto& [keys,line]:plan.sharedTargets)
                if(line.partners.empty()&&hasSet(mate,keys))shared=rescue=true;
            const bool restore=cfg.complement&&!plan.pair.a&&!plan.backup.a&&
                mateWeight(*c,g,other,mate)>0&&mateWeight(other,mate,*c,g)>0;
            if((cfg.grow||(cfg.rush&&cfg.phased&&plan.perfect>=3)
#ifdef MK_BETA_PURE
                ||plan.pure
#endif
                )&&plan.seekOutcross&&row.sevens&&genetic7(other)==7&&
               mateWeight(*c,g,other,mate)>0&&mateWeight(other,mate,*c,g)>0&&
               kin.estimate(id,other.id)==0){
                why="引入无共同祖先的新血，可配全 7 #"+std::to_string(other.id);
                newBlood=true;break;
            }
            if(!rescue&&!restore&&(plan.housed>=4||plan.backup.a))continue;
            why=(shared?"补上同猫组合的配偶 #":rescue?"补上目标配偶 #":"早期引入可配新血，可配 #")+std::to_string(other.id);
            newBlood=true;break;
        }
    }
    if(why.empty()){row.reason="未满足当前接纳条件";return;}
    // One bare room has four unpenalized places. A two-cat plan occupies
    // the only nursery, so explicitly weigh new blood against its isolation.
    bool starter=w.rooms.size()==1&&(newBlood||plan.missing||!plan.pair.a||!plan.perfect||
        std::any_of(goals.begin(),goals.end(),[&](const auto& key){return g.has(key);}));
    auto space=forecast(s,w,plan);
    // A parallel plan can use every unlocked room. A useful newcomer
    // may join a nest if both the live and planned layouts still fit.
    const bool parallel=cfg.rush&&cfg.uses.empty()&&w.rooms.size()>1&&plan.safe&&
        !plan.holdBox&&!plan.remains&&!plan.explorer&&!returnCount(s,w)&&
        plan.projected.size()==w.rooms.size();
    bool shortBeds=false;
    double best=-1e100;
    for(auto& [key,cap]:w.rooms){
        if(!rooms.count(key)||(!parallel&&((!starter&&key==plan.nursery)||key==plan.secondary||key==plan.groupRoom))||
           breedingUse(roomUse(cfg.uses,key)))continue;
        auto next=cap;next.adjust(w.aura.at(id),1);
        if(next.sum.health>10){
            bool danger=false;
            for(auto& resident:s.cats)if(resident.location_key==key&&plan.cats.at(resident.id).preserveDisease)danger=true;
            if(danger)continue;
        }
        bool baseSlot=starter&&next.count<=4&&next.net()>=0&&next.sum.suppress==0;
        if((next.net()<1&&!baseSlot&&!(parallel&&next.net()>=0))||!compatible(next,disease)||next.sum.suppress<0)continue;
        if(parallel){
            if(!plan.projected.count(key)||next.sum.suppress>0)continue;
            auto after=plan.projected.at(key);
            after.adjust(w.aura.at(id),1);
            bool keep=disease;
            for(auto& [other,v]:plan.cats)if(!v.dead&&v.target==key&&v.preserveDisease)keep=true;
            if(after.net()<0||after.sum.suppress!=0||!compatible(after,keep)){shortBeds=true;continue;}
            if(alternate){
                int change=roomPlaces(after,keep)-roomPlaces(plan.projected.at(key),keep)-1;
                if(space.shared+space.spare+change<space.minimum()){shortBeds=true;continue;}
            }
        }else if(!starter&&plan.safe&&space.breeders){
            // Admission precedes room moves. Check the current room above
            // and the same room in the proposed layout, including its residents.
            auto after=plan.projected.at(key);
            bool keep=disease;
            for(auto& [other,v]:plan.cats)if(!v.dead&&v.target==key&&v.preserveDisease)keep=true;
            int oldSpare=std::max(0,roomPlaces(after,keep)-after.count);
            after.adjust(w.aura.at(id),1);
            int available=roomPlaces(after,keep)-after.count;
            if(available<0||space.spare-oldSpare+available<space.minimum()){
                shortBeds=true;continue;
            }
        }
        double score=std::min(8.,next.net())+std::min(5.,next.sum.health)-next.count*.5+(next.sum.suppress>0?25.:0.);
        if(score>best){best=score;row.room=key;}
    }
    if(row.room.empty()){
        row.reason=why+(shortBeds?"，接纳后房间不安全或返家和幼猫空位不足，先留在屋外。":"，暂无可安全入住的房间");
        return;
    }
#ifdef MK_BETA_PURE
    if(compete){
        if(!competeForSeat(s,profiles,w,cfg,plan,row)){
            row.room.clear();row.reason="当前配对与后备已有更合适的猫，暂不接纳";
        }
        return;
    }
#endif
    if(starter)why+="，单房接纳后无法隔离双亲";
    row.reason=why;
}
inline bool chooseArrival(Today& plan,const Arrival& row){
    if(row.room.empty()||!row.regular)return false;
    plan.entryReason=row.reason;plan.incoming=row.id;plan.entry=row.room;
    plan.cats.at(row.id).role="来猫候选";return true;
}
inline void recommendVisitor(const RoomSnapshot& s,const Profiles& profiles,const World& w,const Options& cfg,
                             const std::set<std::string>& goals,const std::array<int,7>& supply,Today& plan){
    if(w.outside.empty()){
        Arrival row;row.id=w.visitorId;row.reason=w.visitorIssue;
        assessVisitor(s,profiles,w,cfg,goals,supply,plan,w.entryRooms,row);
        if(!chooseArrival(plan,row))plan.entryReason=row.reason;
        return;
    }
    bool clean=w.outside.size()>=2&&w.outside.size()<=4;
    for(auto& [id,o]:w.outside){
        Arrival row;row.id=id;row.reason=o.issue;
        if(row.reason.empty()&&(!o.seed||!profiles.count(id)||profiles.at(id).seed!=o.seed))
            row.reason="未通过次晨存档核对";
        assessVisitor(s,profiles,w,cfg,goals,supply,plan,o.rooms,row);
        clean&=row.regular;
        plan.arrivals.push_back(std::move(row));
    }
    std::sort(plan.arrivals.begin(),plan.arrivals.end(),[](const auto& a,const auto& b){
        return a.rank()!=b.rank()?a.rank()>b.rank():a.id<b.id;
    });
    if(!clean)plan.entryReason="房外名单含特殊或未核实个体，暂停自动接纳";
    else if(!cfg.autoAdmit||!cfg.autoBatch)plan.entryReason="多猫手选，每天最多接纳一只";
    else if(!chooseArrival(plan,plan.arrivals.front()))plan.entryReason="本批暂无合适的来猫";
}
