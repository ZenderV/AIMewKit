// Included in assistant.hpp. Keep watched cats reserved. Only a verified
// graduate may enter one extra fixed seat in an ordinary expedition.
struct GraduatePool {
    const Options& cfg;
    const std::set<std::string>& goals;
    const World& w;
    const Profiles& genes;
    const CatIndex& index;
    Today& plan;
    Kinship& kin;
    using Proof=std::array<Id,4>;
    std::map<Id,std::vector<Id>> mates;
    std::vector<Id> choices;
    using Risk=std::pair<double,double>;
    std::array<double,2> coefficients(const Proof& proof)const{
        return {kin.estimate(proof[0],proof[1]),kin.estimate(proof[2],proof[3])};
    }
    Risk risk(const Proof& proof)const{
        auto f=coefficients(proof);
        return {std::max(f[0],f[1]),f[0]+f[1]};
    }

    bool matches(Id id,Id model=0)const{
        auto& g=genes.at(id);
        if(genetic7(*index.at(id))!=7)return false;
        auto skill=[&](const std::string& key){
            auto it=g.skills.find(key);
            return it!=g.skills.end()&&g.has(key)&&(!model||it->second>=genes.at(model).skills.at(key));
        };
        return skill(cfg.focus)&&(cfg.mateSkill.empty()||skill(cfg.mateSkill));
    }
    bool verified(Id id)const{
        if(!genes.count(id))return false;
        auto& c=*index.at(id);auto& g=genes.at(id);
        return g.seed&&g.seed!=UINT64_MAX&&knownOrigin(c)&&w.family.count(id)&&w.family.at(id)==c.parents.ids&&
            home(c.location_key)&&w.rooms.count(c.location_key)&&w.rooms.at(c.location_key).sum.evolution<=0&&
            w.aura.count(id)&&g.complete&&!g.dead&&g.aging!=2&&!cfg.locked.count(id)&&
            std::find(plan.guard.begin(),plan.guard.end(),id)==plan.guard.end();
    }
    bool runner(Id id)const{
        auto& c=*index.at(id);auto& g=genes.at(id);
        if(!w.canBox.count(id)||!verified(id)||!matches(id)||plan.cats.at(id).role!="目标携带"||
           id==plan.backup.a||id==plan.backup.b||id==plan.nextMate||id==plan.successor||
           !eligible(c,g)||g.retired||g.defended||g.injuries||!g.gearKnown||!g.gains.empty()||
           g.has("P/SKILLSHARE")||(!c.details.marker.empty()&&c.details.marker!="None"))return false;
        for(auto& key:goals)if(key!=cfg.focus&&key!=cfg.mateSkill&&g.has(key))return false;
        return true;
    }
    bool evidence(Id model,const Formation& team,Proof& proof)const{
        auto away=[&](Id id){return std::find(team.ids.begin(),team.ids.begin()+team.size,id)!=team.ids.begin()+team.size;};
        std::map<Id,std::vector<Id>> available;
        for(auto& [source,options]:mates)if(!away(source)&&matches(source,model)){
            for(auto mate:options)if(!away(mate)){
                auto& valid=available[source];valid.push_back(mate);
                if(valid.size()==3)break; // Only two other IDs can conflict.
            }
        }
        // For fixed sources and the first mate, the second source only
        // needs its lowest-risk mate distinct from the first source/mate.
        // At most two options on each side can be disqualified by overlap.
        Risk best={1.,2.};
        for(auto i=available.begin();i!=available.end();++i){
            auto j=i;
            while(++j!=available.end()){
                if(!distinctSources(*index.at(i->first),*index.at(j->first)))continue;
                for(auto x:i->second)if(x!=j->first){
                    for(auto y:j->second)if(y!=i->first&&x!=y){
                        Proof option{i->first,x,j->first,y};
                        auto rank=risk(option);
                        if(rank<best){best=rank;proof=option;}
                        if(best.first==0)return true;
                        break;
                    }
                }
            }
        }
        return best.first<1.;
    }
    void protect(const Proof& proof){
        plan.graduateKeep=proof;
        plan.graduateF=coefficients(proof);
        plan.sourceKin=kin.estimate(proof[0],proof[2]);
        for(auto id:proof){
            auto& v=plan.cats.at(id);
            if(!v.reserve){v.reserve=true;v.role="毕业留种配偶";}
        }
    }
    void prepare(const std::vector<Pair>& candidates){
        auto& note=plan.graduateNote;
        if(!graduateGoal(cfg,goals)||!plan.complete||!w.effects||!w.defenseKnown||w.box.empty()){
            note="未确认目标、住户或出征资格，继续保护。";return;
        }
        if(w.defense()){note="守家日不启用毕业猫出征。";return;}
        for(auto id:plan.team)if(matches(id)){plan.graduate=id;plan.graduateBoxed=true;break;}
        if(!plan.graduateBoxed&&plan.team.size()>=4){note="已有四名队员，保留当前选择。";return;}
        std::set<Id> keep;
        for(auto& [id,c]:index)if(verified(id)&&genetic7(*c)==7){
            keep.insert(id);
            if(!plan.graduateBoxed&&runner(id))choices.push_back(id);
        }
        if(!plan.graduateBoxed&&choices.empty()){note="暂时没有符合出征条件的富余毕业猫。";return;}
        for(auto& pair:candidates)if(pair.fixed==7&&keep.count(pair.a)&&keep.count(pair.b)){
            if(!matches(pair.a)&&!matches(pair.b))continue;
            double f=kin.estimate(pair.a,pair.b);
            if(f<0||f>=.25)continue;
            if(matches(pair.a))mates[pair.a].push_back(pair.b);
            if(matches(pair.b))mates[pair.b].push_back(pair.a);
        }
        for(auto& entry:mates){
            const Id source=entry.first;
            auto& options=entry.second;
            auto rank=[&](Id id){
                auto used=[&](const Pair& p){return (source==p.a&&id==p.b)||(source==p.b&&id==p.a);};
                return std::make_tuple(kin.estimate(source,id),!used(plan.pair),!used(plan.backup),
                                       genes.at(id).injuries,!plan.cats.at(id).reserve,id);
            };
            std::sort(options.begin(),options.end(),[&](Id a,Id b){return rank(a)<rank(b);});
        }
        if(plan.graduateBoxed){
            Proof proof{};
            if(evidence(plan.graduate,{},proof)){
                protect(proof);note="箱内已有达标猫，已保留两组可配亲本。";
            }else{
                // Preserve a remaining pairing without reserving the whole house.
                for(auto& [id,options]:mates)if(!options.empty()){
                    auto& v=plan.cats.at(*options.begin());
                    if(!v.reserve){v.reserve=true;v.role="毕业留种配偶";}
                    break;
                }
                note="箱内已有达标猫，家中不足两组同等级备份。建议出发前复核。";
            }
        }else note="未找到可同时保留两组同等级备份的四人队。";
    }
    void choose(const RoomSnapshot& s,const std::vector<const Cat*>& ordinary,const std::map<Id,int>& traits){
        if(choices.empty())return;
        struct Pick {Formation squad;Id runner=0;Proof proof{};Risk risk{1.,2.};};
        Pick strongest,balanced;
        const auto base=plan.squad;
        bool limited=false;
        auto consider=[&](Id id,const Formation& f,Risk floor){
            if(!f.valid||f.size!=4||(plan.mission.selected&&!(f.mask&32)))return false;
            if(!f.betterThan(strongest.squad)&&(floor>balanced.risk||
               (floor==balanced.risk&&!f.betterThan(balanced.squad))))return true;
            if(!plan.keepsBreeders(f)||!departures(s,w,plan,{f.ids.begin(),f.ids.end()}).conflict.empty())return false;
            Proof proof{};
            if(!evidence(id,f,proof))return false;
            auto cost=risk(proof);
            if(f.betterThan(strongest.squad))strongest={f,id,proof,cost};
            if(cost<balanced.risk||(cost==balanced.risk&&f.betterThan(balanced.squad)))
                balanced={f,id,proof,cost};
            return cost==floor;
        };
        for(auto id:choices){
            auto fixed=plan.team;fixed.push_back(id);
            Formation minimum;minimum.ids[0]=id;minimum.size=1;
            Proof safest{};
            if(!evidence(id,minimum,safest))continue;
            auto alternative=selectTeam(ordinary,fixed,plan.cats,traits,{},plan.emphasis());
            auto floor=risk(safest);
            if(!alternative.valid||alternative.size<4||(plan.mission.selected&&!(alternative.mask&32)))continue;
            if(consider(id,alternative,floor))continue;
            if(ordinary.size()+choices.size()<=32){
                // Include replacements outside the original four. In particular
                // an aura lost by the graduate may need two weaker teammates.
                auto fill=[&](auto& self,size_t pos,Formation f)->void{
                    if(f.size==4){
                        int required=0,kept=0;
                        for(auto& [source,bits]:traits){
                            required|=bits;
                            if(std::find(f.ids.begin(),f.ids.end(),source)==f.ids.end())kept|=bits;
                        }
                        if(kept==required)consider(id,f,floor);
                        return;
                    }
                    for(size_t j=pos;j<ordinary.size()&&f.size+ordinary.size()-j>=4;++j){
                        auto who=ordinary[j]->id;
                        auto& v=plan.cats.at(who);
                        if(v.reserve||std::find(f.ids.begin(),f.ids.begin()+f.size,who)!=f.ids.begin()+f.size)continue;
                        auto next=f;next.ids[next.size++]=who;next.power+=v.power;next.mask|=v.combat.mask;
                        self(self,j+1,next);
                    }
                };
                fill(fill,0,selectTeam({},fixed,plan.cats,{},{},plan.emphasis()));
                continue;
            }
            limited=true;
            // The strongest team may take a needed mate. Protect the best
            // four witnesses and recompute the remaining slots together.
            if(std::any_of(safest.begin(),safest.end(),[&](Id keep){
                return std::find(alternative.ids.begin(),alternative.ids.end(),keep)!=alternative.ids.end();
            }))consider(id,selectTeam(ordinary,fixed,plan.cats,traits,{safest.begin(),safest.end()},plan.emphasis()),floor);
            // If the optimum removes a needed mate or an aura, also try
            // substituting just one of the original non-fixed members.
            if(!base.valid||base.size!=4)continue;
            for(int i=int(plan.team.size());i<4;++i){
                auto members=plan.team;members.push_back(id);
                for(int j=int(plan.team.size());j<4;++j)if(i!=j)members.push_back(base.ids[j]);
                consider(id,selectTeam({},members,plan.cats,{},{},plan.emphasis()),floor);
            }
        }
        const Pick& chosen=cfg.balanceLines?balanced:strongest;
        const Pick& other=cfg.balanceLines?strongest:balanced;
        if(!chosen.runner){
            if(limited)plan.graduateNote+=" 候选超过 32 只，只检查部分替补。";
            return;
        }
        plan.departureNote.clear();
        auto winner=chosen.runner;auto& best=chosen.squad;
        if(other.squad.ids!=best.ids){
            plan.otherGraduate=other.runner;plan.alternativeF=coefficients(other.proof);
            plan.alternativeDelta=other.squad.score()-best.score();
        }
        protect(chosen.proof);plan.graduate=winner;plan.squad=best;
        plan.graduateDelta=best.score()-base.score();
        plan.graduateNote=base.size==4?"优先带一只毕业猫，已留两组可配亲本。":"毕业猫补齐第四席，已留两组可配亲本。";
        if(limited)plan.graduateNote+=" 候选超过 32 只，只检查部分替补。";
        for(auto& [key,line]:plan.lines){
            auto& ids=line.residents;
            ids.erase(std::remove(ids.begin(),ids.end(),winner),ids.end());
            line.topLevel=0;
            for(auto id:ids)if(genes.at(id).skills.count(key))line.topLevel=std::max(line.topLevel,genes.at(id).skills.at(key));
            for(auto it=line.shared.begin();it!=line.shared.end();){
                auto& parents=it->second;
                parents.erase(std::remove(parents.begin(),parents.end(),winner),parents.end());
                if(parents.empty())it=line.shared.erase(it);else ++it;
            }
        }
    }
};
