// Included inside mewkit, after the two nurseries have been reserved.
#ifdef MK_BETA_PURE
inline bool openMutationGroup(const Genes& g,const std::string& goal){
    if(goal.rfind("M/",0)!=0||g.has(goal))return false;
    auto prefix=goal.substr(0,goal.rfind('/')+1);
    unsigned legs=0;
    for(auto& key:g.keys)if(key.rfind(prefix,0)==0){
        if(prefix!="M/legs/"||!g.limb(key))return false;
        legs|=g.limb(key);
    }
    return legs!=3;
}
#endif
inline bool watchedDisease(const Genes& g,const std::set<std::string>& goals){
    for(auto& k:g.keys)if(k.rfind("D/",0)==0&&goals.count(k))return true;
    return false;
}
inline void care(const RoomSnapshot& s,const Profiles& profiles,const World& w,
                 const Options& cfg,const std::set<std::string>& goals,Today& a){
    if(!a.complete||!w.effects||a.projected.empty())return;
    std::set<Id> disease;
    std::set<std::string> trialRooms;
    for(auto& c:s.cats)if(home(c.location_key)){
        if(!w.rooms.count(c.location_key)||!w.aura.count(c.id)){a.safe=false;a.problem="住户效果不全";return;}
        if(!a.cats.at(c.id).dead&&a.cats.at(c.id).preserveDisease)disease.insert(c.id);
    }
    auto& caps=a.projected;
#ifdef MK_BETA_PURE
    std::string seek=cfg.focus;
    if(seek.empty()&&goals.size()==1)seek=*goals.begin();
    if(!cfg.rush||!cfg.phased||seek.rfind("M/",0)!=0)seek.clear();
    bool acquired=false;
    if(!seek.empty())for(auto& c:s.cats)if(home(c.location_key)&&profiles.count(c.id)&&
        profiles.at(c.id).complete&&!profiles.at(c.id).dead&&profiles.at(c.id).has(seek))acquired=true;
#endif
    // Count only alternative living parents outside both the box and trial room.
    // The active must have a backup. Every untracked mutation requires two.
    auto expendable=[&](const Cat& c){
        auto& g=profiles.at(c.id);auto& v=a.cats.at(c.id);
#ifdef MK_BETA_PURE
        if(!seek.empty()&&(acquired||!openMutationGroup(g,seek)))return false;
#endif
        if(v.reserve||!g.gearKnown||!g.worn.empty()||cfg.locked.count(c.id)||!eligible(c,g)||g.aging==2||g.injuries||g.retired||g.slots||
           !c.parents.valid||g.skills.size()>1||
           !c.parents.ids[0]||!c.parents.ids[1]||genetic7(c)!=7||
           (!c.details.marker.empty()&&c.details.marker!="None"))return false;
        if(!g.skills.empty()&&!g.keys.count(g.skills.begin()->first))return false;
        int mutations=0;
        bool jointBackup=false;
        for(auto& key:g.keys){
            if(goals.count(key)||key==cfg.focus)return false;
            bool part=key.rfind("M/",0)==0;
            if(part){
                if(!cfg.repeatParts)return false;
                ++mutations;
            }else if(key.rfind("A/",0)!=0||!g.skills.count(key))return false;
            int needed=part?2:1;
            for(auto& other:s.cats)if(home(other.location_key)&&other.id!=c.id){
                auto& copy=profiles.at(other.id);
                if(!copy.complete||cfg.locked.count(other.id)||!eligible(other,copy)||genetic7(other)!=7||!copy.has(key)||
                   std::find(a.team.begin(),a.team.end(),other.id)!=a.team.end())continue;
                const auto& safe=caps.at(a.cats.at(other.id).target);
                if(!compatible(safe,false)||safe.net()<0)continue;
                if(part&&!jointBackup)jointBackup=sameParts(g,copy);
                if(needed)--needed;
                if(!needed&&(!part||jointBackup))break;
            }
            if(needed)return false;
        }
        return (!mutations||jointBackup)&&size_t(mutations)==c.details.good.size()+c.details.bad.size();
    };
    auto acceptable=[&](const std::string& key,const Capacity& next,Id skip,Id add){
        if(next.count<0)return false;
        if(next.count==0)return true;
        if(!compatible(next,disease.count(add))||next.net()<0)return false;
        if(next.sum.health>10)for(Id id:disease)
            if(id!=skip&&a.cats.at(id).target==key)return false;
        return true;
    };
    auto available=[&](const std::string& key){
        return key!=a.nursery&&key!=a.secondary&&!trialRooms.count(key);
    };
    // Safeguard tracked residents even when the day's main goal is a skill.
    // Don't disturb a fixed assignment, the two pairs, or speculative plans.
    const bool crowded=worstShortfall(w.rooms)>=4;
    // Existing opt-ins retain the old five-room/20-point ceiling.
    auto trialEffect=[&](double v){
#ifdef MK_BETA_PURE
        if(v<=10&&(seek=="M/head/759"||seek=="M/body/758"||seek=="M/tail/324"))return false;
#endif
        return cfg.wideExplore?v>10&&v<=30:v>=10&&v<=20;
    };
    const bool trial=cfg.explore&&!crowded&&a.safe&&!a.relief&&a.stable&&a.pair.fixed==7&&a.backup.fixed==7&&
       w.rooms.size()>=(cfg.wideExplore?3u:5u)&&w.resources&&w.food>=a.housed+4&&w.defenseKnown&&!w.defense();
    if(a.safe&&!a.relief){
        for(auto& c:s.cats)if(home(c.location_key)){
            auto& v=a.cats.at(c.id);
            if(v.dead||cfg.roomPins().count(c.id)||!available(v.target))continue;
            auto& src=caps.at(v.target);
            const auto& g=profiles.at(c.id);
            const bool staying=trial&&!a.explorer&&!cfg.uses.count(v.target)&&src.count==1&&trialEffect(src.sum.evolution)&&
                src.net()>=2&&src.sum.health>=0&&src.sum.risk<=0&&expendable(c);
            if(staying){a.explorer=c.id;v.reserve=true;v.role="变异探索";trialRooms.insert(v.target);continue;}
            bool protect=(v.reserve&&(!compatible(src,disease.count(c.id))||src.net()<0))||src.sum.evolution>0;
            bool heal=g.injuries&&!v.reserve&&!disease.count(c.id)&&src.sum.health<10;
            if(!protect&&!heal)continue;
            auto& aura=w.aura.at(c.id);
            auto left=src;left.adjust(aura,-1);
            if(!acceptable(v.target,left,c.id,0)&&left.count&&
                (left.sum.evolution!=src.sum.evolution||left.sum.health!=src.sum.health||
                 left.net()<src.net()||left.sum.risk>src.sum.risk))continue;
            std::string dest;double score=-1e9;
            for(auto& [k,cap]:caps)if(available(k)&&k!=v.target){
                auto right=cap;right.adjust(aura,1);
                if(!acceptable(k,right,0,c.id))continue;
                if(!protect&&(right.net()<1||right.sum.health<10||right.sum.health<src.sum.health+5))continue;
                double q=std::min(heal?25.:8.,right.sum.health)+std::min(4.,right.net())+2*(right.sum.suppress>0);
                if(q>score){score=q;dest=k;}
            }
            if(dest.empty())continue;
            src=left;caps.at(dest).adjust(aura,1);v.target=dest;
            if(heal)v.role="疗伤安置";
        }
    }
    if(cfg.explore&&!trial)a.exploreNote=crowded?"严重拥挤，暂停变异探索。":
        std::string("暂缓探索，需")+(cfg.wideExplore?"至少三房":"五房")+"、两对全 7、安全分房、余粮至少 4 份且无需守家。";
    if(trial&&!a.explorer){
        bool occupied=false;
        for(auto& [k,cap]:caps)if(cap.sum.evolution>0&&cap.count)occupied=true;
        a.exploreNote=occupied?"突变房仍有住户，请先安置。":"未找到有足够留家备份且无保护用途的健康全 7 成猫。";
        Id picked=0;std::string dest;int best=-1;
        if(!occupied)for(auto& c:s.cats)if(home(c.location_key)){
            auto& v=a.cats.at(c.id);
            if(!available(v.target)||!expendable(c))continue;
            if(w.rooms.at(c.location_key).sum.evolution>0)continue;
            a.exploreNote="已有候选，请检查空房突变、舒适、卫生和原房移出后的净值。";
            auto& e=w.aura.at(c.id);
            auto left=caps.at(v.target);left.adjust(e,-1);
            if(!acceptable(v.target,left,c.id,0))continue;
            for(auto& [key,cap]:caps)if(available(key)&&!cfg.uses.count(key)&&!cap.count&&key!=v.target){
                auto right=cap;right.adjust(e,1);
                if(!trialEffect(right.sum.evolution)||right.sum.health<0||
                   right.sum.risk>0||right.net()<2)continue;
                int value=int(right.sum.evolution*100)-v.power-100*int(c.details.good.size());
                if(value>best){picked=c.id;dest=key;best=value;}
            }
        }
        if(picked){
            a.exploreNote.clear();
            auto& v=a.cats.at(picked);auto& e=w.aura.at(picked);
            caps.at(v.target).adjust(e,-1);caps.at(dest).adjust(e,1);
            v.target=dest;v.role="变异探索";v.reserve=true;a.explorer=picked;
            trialRooms.insert(dest);
        }
    }
    // A birth wave can consume the last free bed during balancing. Re-evaluate
    // withdrawal against the unmodified grid, even on days without a pair.
    bool hungry=w.resources&&w.food<a.housed;
    bool withdraw=false;
    for(auto& c:s.cats)if(home(c.location_key)){
        auto& v=a.cats.at(c.id);
        if(v.dead||cfg.roomPins().count(c.id)||w.rooms.at(c.location_key).sum.evolution<=0)continue;
        if(hungry||crowded||!a.safe||(c.id!=a.explorer&&caps.at(v.target).sum.evolution>0))withdraw=true;
    }
    if(withdraw){
        auto rooms=w.rooms;
        std::set<std::string> reserved={a.nursery,a.secondary};
        for(auto pair:{a.pair,a.backup})if(pair.a&&pair.b){
            std::string x,y;
            for(auto& c:s.cats){
                if(c.id==pair.a)x=c.location_key;
                if(c.id==pair.b)y=c.location_key;
            }
            if(x==y&&rooms.count(x)&&rooms.at(x).count==2)reserved.insert(x);
        }
        std::map<Id,std::string> rescued;
        for(int pass=0;pass<2;++pass)for(auto& c:s.cats)if(home(c.location_key)){
            auto& v=a.cats.at(c.id);
            auto& src=rooms.at(c.location_key);
            if(v.dead||cfg.roomPins().count(c.id)||src.sum.evolution<=0||int(!v.reserve)!=pass)continue;
            auto& e=w.aura.at(c.id);
            auto left=src;left.adjust(e,-1);
            if(left.count<0||(left.count&&(left.sum.evolution!=src.sum.evolution||
               left.sum.health!=src.sum.health||left.sum.risk>src.sum.risk||left.net()<src.net())))continue;
            double best=-1e9;std::string dest;
            for(auto& [k,cap]:rooms)if(k!=c.location_key&&!reserved.count(k)&&cap.sum.evolution==0){
                auto right=cap;right.adjust(e,1);
                if(!compatible(right,disease.count(c.id))||right.net()<0)continue;
                bool danger=false;
                if(right.sum.health>10)for(auto& other:s.cats)
                    if(disease.count(other.id)&&(other.location_key==k||
                       (rescued.count(other.id)&&rescued.at(other.id)==k)))danger=true;
                if(danger)continue;
                double score=std::min(10.,right.net())+20*(right.sum.suppress>0)-.01*right.count;
                if(score>best){best=score;dest=k;}
            }
            if(dest.empty())continue;
            src=left;rooms.at(dest).adjust(e,1);rescued[c.id]=dest;
        }
        if(!rescued.empty()&&burden(rooms)<=burden(w.rooms)+.001){
            for(auto& c:s.cats){
                auto& v=a.cats.at(c.id);
                v.target=rescued.count(c.id)?rescued.at(c.id):c.location_key;
                if(c.id==a.explorer||v.role=="疗伤安置")v.role="留家";
                if(rescued.count(c.id)){v.reserve=true;v.role="撤离突变房";}
            }
            caps=rooms;a.nursery.clear();a.secondary.clear();a.explorer=0;
            a.safe=a.relief=true;a.exploreNote.clear();
            a.problem="优先撤离突变房，本批仅转移到有安全空位的房间，暂停新配种。";
        }else a.exploreNote="突变房撤离缺少安全空位，请腾出零突变且净舒适非负的房间。";
    }
    a.shifts=0;
    for(auto& c:s.cats)if(home(c.location_key)){
        auto& v=a.cats.at(c.id);auto& cap=caps.at(v.target);
        bool moved=c.location_key!=v.target;
        a.shifts+=moved;
        if(!v.dead&&c.id!=a.explorer&&(cap.sum.evolution>0||(v.reserve&&!compatible(cap,disease.count(c.id))))){
            a.hazards.push_back(c.id);
            auto& now=w.rooms.at(c.location_key);
            if(moved||cap.sum.evolution!=now.sum.evolution||cap.sum.risk>now.sum.risk||
               cap.sum.health!=now.sum.health){
                a.safe=false;a.problem="保护猫可能受到突变、卫生或冲突影响，先调整家具";
            }
        }
    }
}
struct Furnish {
    std::string role;
    int comfort=0,stim=0,health=0;
    bool preserve=false;
};
// Current/projected occupants already include everyone not in the box.
// Calculate only incremental places, at fixed room effects. Treat known
// unsafe spaces and rooms reserved for trials as unavailable.
struct CapacityForecast {
    int spare=0,shared=0,returning=0,blocked=0,breeders=0;
    int minimum()const{return returning+breeders;}
    int shortfall()const{return std::max(0,returning+2*breeders-spare);}
    int lack()const{return std::max(0,returning-spare);}
    int remaining()const{return std::max(0,returning-spare-shared);}
};
inline CapacityForecast forecast(const RoomSnapshot& s,const World& w,const Today& a){
    CapacityForecast r;
    r.returning=returnCount(s,w);
    const auto& rooms=a.safe?a.projected:w.rooms;
    for(auto& [key,cap]:rooms){
        bool watch=false;
        for(auto& c:s.cats)if(a.cats.count(c.id)){
            auto& v=a.cats.at(c.id);
            if(!v.dead&&v.preserveDisease&&(a.safe?v.target:c.location_key)==key)watch=true;
        }
        if(!compatible(cap,watch)||cap.net()<0||!std::isfinite(cap.sum.comfort)){
            if(cap.count)++r.blocked;
            continue;
        }
        int free=std::max(0,roomPlaces(cap,watch)-cap.count);
        if(a.safe&&(key==a.nursery||key==a.secondary||a.nests.count(key))){r.shared+=free;++r.breeders;}
        else r.spare+=free;
    }
    return r;
}
struct Retrofit {
    std::string key;
    Capacity pairRoom;
    int redistribute=0,extra=0,comfort=0,stim=0,health=0;
};
// Compare a hypothetical one-pair layout with the current furniture. This
// does not create moves. Ignore collisions and budget, and expose the shortfall.
inline Retrofit retrofit(const RoomSnapshot& s,const World& w,const Options& cfg,const Today& a){
    Retrofit best;
    if(!w.effects||!a.complete||!a.pair.a||!a.nursery.empty()||w.rooms.size()<2)return best;
    int cost=100000000;
    for(auto& [key,room]:w.rooms){
        if(!allowNursery(cfg.uses,key))continue;
        auto caps=w.rooms;
        std::vector<Id> others;
        bool valid=true;
        for(auto& c:s.cats)if(home(c.location_key)){
            if(!w.aura.count(c.id)||!caps.count(c.location_key)){valid=false;break;}
            bool parent=c.id==a.pair.a||c.id==a.pair.b;
            if(!parent&&c.location_key!=key)continue;
            if(parent==(c.location_key==key))continue;
            if(cfg.roomPins().count(c.id)||a.cats.at(c.id).dead){valid=false;break;}
            auto& e=w.aura.at(c.id);
            caps.at(c.location_key).adjust(e,-1);
            if(parent)caps.at(key).adjust(e,1);else others.push_back(c.id);
        }
        auto& n=caps.at(key);
        if(!valid||n.count!=2||n.sum.suppress||n.sum.risk>0||n.sum.evolution!=0)continue;
        for(auto id:others){
            auto& delta=w.aura.at(id);
            std::string dest;double last=-1e9;
            for(auto& [k,before]:caps)if(k!=key){
                auto after=before;after.adjust(delta,1);
                if(after.sum.risk>0||after.sum.evolution!=0)continue;
                double score=after.net()-std::max(0.,-after.sum.health)-.01*after.count;
                if(score>last){last=score;dest=k;}
            }
            if(dest.empty()){valid=false;break;}
            caps.at(dest).adjust(delta,1);
        }
        if(!valid)continue;
        Retrofit current;
        current.key=key;current.pairRoom=n;current.redistribute=int(others.size());
        current.comfort=std::max(0,int(std::ceil(3-n.net())));
        int target=w.rooms.size()==2?10:w.rooms.size()==3?20:32;
        current.stim=std::max(0,int(std::ceil(target-n.sum.stim)));
        current.health=std::max(0,int(std::ceil(3-n.sum.health)));
        for(auto& [k,cap]:caps)if(k!=key&&cap.count)current.extra+=std::max(0,int(std::ceil(-cap.net())));
        int score=3*current.extra+2*current.comfort+current.health+current.stim+current.redistribute/4;
        if(score<cost){cost=score;best=current;}
    }
    return best;
}
inline int stimulationGoal(const Today& a,const std::string& key){
    auto n=a.projected.size();
    auto role=roomUse(a.uses,key);
    if(role==RoomUse::Housing)return 0;
#ifdef MK_BETA_PURE
    if(a.pure&&a.pureRoles.count(key)){
        int pool=0,weight=0;
        auto share=[](const std::string& r){return r=="main"?4:r=="side"||r=="relay"?3:2;};
        for(auto& [k,r]:a.pureRoles){
            pool+=std::max(0,int(a.projected.at(k).sum.stim));
            weight+=share(r);
        }
        return (pool*share(a.pureRoles.at(key))+weight-1)/weight;
    }
#endif
    if(a.nests.count(key)){
        auto purpose=a.nests.at(key);
        if(purpose==Today::Purpose::Trait)return a.priority.rfind("D/",0)==0?10:32;
        if(purpose==Today::Purpose::Produce)return 10;
        if(purpose==Today::Purpose::Cross)return 20;
        if(key!=a.nursery&&key!=a.secondary)return 10;
    }
    if(n==1)return 5;
    if(!breedingUse(role)&&key!=a.nursery&&key!=a.secondary)return 0;
    return n==2?10:n==3||role==RoomUse::Second||key==(a.successorStim?a.nursery:a.secondary)?20:32;
}
inline Furnish furnishing(const Today& a,const std::string& key,bool preserve){
    auto& cap=a.projected.at(key);
    Furnish tip;tip.preserve=preserve;
    auto role=roomUse(a.uses,key);
    bool main=key==a.nursery||role==RoomUse::Main,second=key==a.secondary||role==RoomUse::Second;
    bool only=a.projected.size()==1&&role!=RoomUse::Housing;
    int desired=main||second||a.nests.count(key)?3:2;
    tip.comfort=std::max(0,int(std::ceil(desired-cap.net())));
    tip.health=std::max(0,int(std::ceil(3-cap.sum.health)));
    if(main||second||only||a.nests.count(key)){
        tip.role=only?"单房轮换":main?"主繁育":"副繁育";
        if(a.nests.count(key)){
            auto p=a.nests.at(key);
            tip.role=p==Today::Purpose::Trait?"指定传承":p==Today::Purpose::Produce?"全 7 量产":
                     p==Today::Purpose::Cross?"旁系洗血":"属性冲刺";
#ifdef MK_BETA_PURE
            if(a.pure&&a.pureRoles.count(key)){
                auto& r=a.pureRoles.at(key);
                tip.role=r=="main"?"主繁育":r=="side"?"并行副线":r=="cross"?"低亲缘回交":
                    r=="relay"?"变异接替":"全 7 量产";
            }
#endif
        }
        if(breedingUse(role)&&key!=a.nursery&&key!=a.secondary)tip.role+="（待用）";
        int target=stimulationGoal(a,key);
        tip.stim=std::max(0,int(std::ceil(target-cap.sum.stim)));
    }else if(cap.sum.evolution>0)tip.role="变异探索";
    else if(cap.sum.health>=10&&!preserve)tip.role="疗养战备";
    else if(cap.sum.suppress>0)tip.role="禁繁安置";
    else tip.role=preserve?"疾病保留":"候补安置";
    return tip;
}
