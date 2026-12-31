// Included inside rapidLayout after the native roster and mate checks.
// A complete pure result is final. Never re-rank it by the old expected-yield search.
auto& decision=*w.decision;
const bool opening=decision.stage==px::Stage::Opening;
const bool transition=decision.stage==px::Stage::Transition;
const bool inherited=decision.inherited;
std::string watchedPart=cfg.focus;
if(watchedPart.empty()&&a.lines.size()==1)watchedPart=a.lines.begin()->first;
const bool singlePart=watchedPart.rfind("M/",0)==0&&
    (a.lines.empty()||(a.lines.size()==1&&a.lines.count(watchedPart)));
if(branch_policy::enabled(cfg)&&cfg.mateSkill.empty()&&cfg.quest.empty()&&
   !cfg.autoTeam&&!cfg.fieldGraduate&&cfg.outgoing.empty()&&
   (singlePart||std::none_of(ids.begin(),ids.end(),[&](Id id){
       const auto& v=g.at(id);
       if(!cfg.focus.empty()&&v.has(cfg.focus))return true;
       for(const auto& item:a.lines)if(v.has(item.first))return true;
       return false;
   }))){
    using branch_policy::PureCat;
    std::vector<PureCat> cats(ids.size());
    std::set<Id> full=w.priorFull;
    int available=0,qualified=0;
    for(size_t i=0;i<ids.size();++i){
        auto c=findCat(s,ids[i]);if(!c)return false;
        auto& row=cats[i];
        auto& genes=g.at(ids[i]);
        row.sevens=sevens[i];row.mask=masks[i];row.age=c->details.age;
        row.defects=birthDefects(genes,true);
        auto self=kin.estimate(c->id,c->id);
        row.f=self>=.5?2*self-1:-1;
        row.healthy=!birthDefects(genes)&&!genes.slots;
        if(row.sevens==7&&ids[i]!=previewVisitor){++available;full.insert(c->id);}
        row.stray=branch_policy::ordinaryFounder(*c,genes);
    }
    const bool cross=cfg.newBlood&&(available>=2||w.crossed);
    pure_stock::Nursery stock;
    for(size_t i=0;i<ids.size();++i){
        auto& row=cats[i];
        row.clean=pure_stock::healthyFull(row.sevens,row.f,row.healthy)&&(cross||row.f<=.05);
        if(ids[i]==previewVisitor)continue;
        qualified+=row.clean;
        stock.qualified+=row.clean&&row.f<.05;
        if(!cross||!pure_stock::successor(row.sevens,row.f,row.healthy)||
           !eligible(*findCat(s,ids[i]),g.at(ids[i])))continue;
        auto family=w.family.find(ids[i]);if(family==w.family.end())continue;
        for(auto id:family->second)if(id&&number.count(id))cats[number.at(id)].replaced=true;
    }
    std::vector<int> carries(ids.size());
    bool tracking=false;
    if(singlePart&&(!full.empty()||w.crossed)){
        for(size_t i=0;i<ids.size();++i){
            carries[i]=decision.members ? decision.members->count(ids[i]) : g.at(ids[i]).has(watchedPart);
            tracking|=bool(carries[i]);
        }
    }
    // Isolated B only. A single ordinary-pool sample room may host
    // expendable reserves. Full cats and carriers never enter this pool.
    const bool sole=tracking&&std::count(carries.begin(),carries.end(),1)==1;
    // Before the first genetic full seven, protect a source and at most one
    // successor. Do not mark the entire family as carriers for ordinary scoring.
    const bool earlyFocus=singlePart&&(decision.members||cfg.focus==px::twin)&&full.empty()&&!w.crossed;
    std::vector<bool> protectedHead;
    int earlyRescue=-1;
    if(earlyFocus){
        protectedHead.resize(ids.size());
        std::vector<bool> matched(ids.size());
        for(const auto& e:edges)if(e.f>=0&&e.f<1){
            matched[e.i]=true;
            matched[e.j]=true;
        }
        std::vector<int> heads;
        for(int i=0;i<int(ids.size());++i)
            if(ids[i]!=previewVisitor&&(decision.members?decision.members->count(ids[i]):g.at(ids[i]).has(cfg.focus)))heads.push_back(i);
        auto rank=[&](int i){
            const auto& c=cats[i];
            const auto& v=g.at(ids[i]);
            bool viable=c.age<2||eligible(*findCat(s,ids[i]),v);
            return std::make_tuple(viable,c.age<25,c.healthy,bool(matched[i]),
                                   c.sevens,-c.age,-std::max(0.,c.f));
        };
        std::stable_sort(heads.begin(),heads.end(),[&](int i,int j){return rank(i)>rank(j);});
        for(size_t k=0;k<heads.size()&&k<2;++k)protectedHead[heads[k]]=true;
        // Direct one mating only while there is no second viable source.
        if(!heads.empty()&&(heads.size()==1||!std::get<0>(rank(heads[1])))){
            int i=heads.front();
            if(matched[i])earlyRescue=i;
        }
    }

    const bool relay=tracking&&cross;
    int targetAdults=0,strictAdults=0,lowOptions=0;
    std::vector<bool> viableMate(ids.size());
    if(relay){
        for(const auto& e:edges){
            if(!pure_stock::viable(e.p.cover,e.f,carries[e.i]+carries[e.j]))continue;
            viableMate[e.i]=viableMate[e.j]=true;
            if(ids[e.i]!=previewVisitor&&ids[e.j]!=previewVisitor){
                ++lowOptions;
            }
        }
        for(size_t i=0;i<ids.size();++i){
            if(ids[i]==previewVisitor||!carries[i]||!cats[i].clean||
               !eligible(*findCat(s,ids[i]),g.at(ids[i])))continue;
            ++targetAdults;
            strictAdults+=cats[i].f<.05;
        }
        stock.qualified=strictAdults;
    }
    if(inherited&&relay)stock.qualified=0;

    const bool deficit=relay&&(targetAdults<2||lowOptions<2);
    // Apply founder limits only to optional seats. Protected cats and the
    // targeted mutation must never be lost because of the outcross quota.
#include "px_select.inl"
    if(winners.empty())return false;
    // A spare can still mate with either parent. Price those unintended
    // matches before placement, even when the two rooms have different sizes.
    std::vector<std::vector<std::pair<int,double>>> rivals(ids.size());
    if(relay&&keys.size()>=3)for(const auto& e:edges){
        if(e.f<=pure_stock::preferred)continue;
        double cost=1.+std::min(2.,5*(e.f-pure_stock::preferred));
        rivals[e.i].emplace_back(e.j,cost);
        rivals[e.j].emplace_back(e.i,cost);
    }
    // Work from the retained roster first. Extras still need a safe physical
    // location until their individual native donation receipts arrive.
    auto place=[&](int i,bool retain,bool extra=false){
        int to=-1;double best=1e99;
        for(int k:order){
            auto r=caps[k];r.adjust(effects[i],1);
            bool probe=k==sample;
            if(extra&&(probe||r.count+(r.sum.suppress<=.99)>roomPlaces(r,false)))continue;
            if(probe){
                if(!retain||r.count>4||r.sum.evolution!=base[k].sum.evolution||
                   carries[i]||sevens[i]==7||cfg.locked.count(ids[i])||std::find(a.homeSupport.begin(),a.homeSupport.end(),ids[i])!=a.homeSupport.end()||
                   a.cats.at(ids[i]).preserveDisease||(!w.boss.empty()&&w.countdown==1&&
                   std::find(a.guard.begin(),a.guard.end(),ids[i])!=a.guard.end())||
                   !g.at(ids[i]).gearKnown||!g.at(ids[i]).worn.empty())continue;
                r.sum.evolution=0;
            }
            int places=roomPlaces(r,a.cats.at(ids[i]).preserveDisease);
            if(places<r.count)continue;
            double cost=caps[k].count+5*std::max(0.,caps[k].count-3-r.sum.comfort);
            if(retain)for(auto [mate,penalty]:rivals[i])if(at[mate]==k)cost+=penalty;
            if(r.count==places&&r.sum.suppress<=.99)cost+=1000;
            // Leave the sole donor pair alone when a 2/4/4 split fits.
            // Bound imbalance to two extra cats plus rounding. A crowded
            // or unsafe alternative still loses to using this room.
            if(decision.multi&&decision.multi->advanced&&retain&&cats[i].age>=2){
                const auto& group=*decision.multi;
                auto pop=[](unsigned m){int n=0; for(;m;m&=m-1)++n;return n;};
                for(auto j:winners){
                    const auto& e=edges[j];
                    if(at[e.i]!=k)continue;
                    double original=pop(group.mask.at(ids[e.i]))+pop(group.mask.at(ids[e.j]));
                    for(int mate:{e.i,e.j}){
                        auto& x=*findCat(s,ids[i]);auto& y=*findCat(s,ids[mate]);
                        auto& u=g.at(x.id);auto& v=g.at(y.id);
                        if(!matchesPair(x,u,y,v)||!eligible(x,u))continue;
                        auto f=kin.estimate(x.id,y.id);
                        double mixed=pop(group.mask.at(x.id))+pop(group.mask.at(y.id));
                        int strength=0;
                        for(int d=0;d<7;++d)strength+=std::max(x.details.genetic[d],y.details.genetic[d])==7;
                        double harm=(original-mixed)*.8+2.*(e.p.cover-strength);
                        if(e.f>=0&&e.f<=.1&&(f<0||f>.10))harm+=4;
                        if(f>=0&&f<=.1&&mixed>=original&&strength==7)harm-=2;
                        cost+=std::clamp(harm,-2.,8.);
                    }
                }
            }
            if(k==rescueRoom)cost+=decision.agingSource?100.:2.1;
            if(probe)cost-=4;
            if(decision.multi&&r.tenRoom==1){
                if(decision.multi->fragile.at(ids[i])||cfg.locked.count(ids[i]))cost+=1000;
                else if(retain&&decision.multi->explore.at(ids[i])&&r.count<=4)cost-=4;
            }
            if(cost<best){best=cost;to=k;}
        }
        if(to<0)return false;
        seat(i,to,retain);return true;
    };
    // Preview-only teams do not remove real pairs from the genetic supply.
    auto essential=a.sevens.critical({});
    std::set<Id> mandatory;
    // SevenPairs sees adults only. When its sole adult is also a spare,
    // let a stronger kitten take the protected seat if it preserves all of
    // that adult's sevens and has a measured match among retained parents.
    // This forecasts eligibility only; kittens never join tonight's pairs.
    std::map<Id,Id> succession;
    if(!cross&&full.empty()){
        for(auto [old,bits]:essential){
            auto it=number.find(old);
            if(it==number.end()||keep.count(old)||old==previewVisitor||(cfg.admitted(s.game_day,old)))continue;
            int i=it->second;
            if((bits&masks[i])!=bits||branch_policy::fixedResident(*findCat(s,old),g.at(old),w,cfg))continue;
            double best=cats[i].reserve(false,cleanSeats,supply);
            for(int j=0;j<int(ids.size());++j){
                if(cats[j].age!=1||cats[j].sevens<=cats[i].sevens||
                   (masks[j]&masks[i])!=masks[i]||cats[j].f<0||cats[j].defects||cfg.locked.count(ids[j]))continue;
                auto& v=g.at(ids[j]);
                auto grown=*findCat(s,ids[j]);grown.details.age=2;
                if(!v.seed||v.seed==UINT64_MAX||v.slots||!eligible(grown,v))continue;
                double score=cats[j].reserve(false,cleanSeats,supply);
                if(score<=best)continue;
                bool match=false;
                for(int winner:winners)for(int k:{edges[winner].i,edges[winner].j}){
                    const auto& mate=*findCat(s,ids[k]);const auto& m=g.at(mate.id);
                    if(mate.id!=previewVisitor&&eligible(mate,m)&&matchesPair(grown,v,mate,m)&&
                       mateWeight(grown,v,mate,m)>0&&mateWeight(mate,m,grown,v)>0)match=true;
                }
                if(match){best=score;succession[old]=ids[j];}
            }
        }
        for(auto [old,kid]:succession){
            essential[kid]|=essential.at(old);
            essential.erase(old);
        }
    }
    if(!w.boss.empty()&&w.countdown==1){
        mandatory.insert(a.guard.begin(),a.guard.end());
        mandatory.insert(a.tomorrow.team.begin(),a.tomorrow.team.end());
    }
    if(decision.multi)mandatory.insert(decision.multi->essential.begin(),decision.multi->essential.end());
    mandatory.insert(a.homeSupport.begin(),a.homeSupport.end());
    for(int i=0;i<int(ids.size());++i){
        auto id=ids[i];
        if(id!=previewVisitor&&(essential.count(id)||(cfg.admitted(s.game_day,id))||
           branch_policy::fixedResident(*findCat(s,id),g.at(id),w,cfg)))mandatory.insert(id);
        if(earlyFocus ? protectedHead[i] : (!tracking&&!cfg.focus.empty()&&g.at(id).has(cfg.focus)))mandatory.insert(id);
        if(at[i]<0&&mandatory.count(id)&&!place(i,true))return false;
    }
    // Unpaired or juvenile carriers still need a seat.
    if(tracking&&!part.seated){
        int pick=-1;double best=-1e99;
        for(int i=0;i<int(ids.size());++i)if(carries[i]&&at[i]<0){
            double value=cats[i].reserve(cross,cleanSeats,supply);
            if(value>best){best=value;pick=i;}
        }
        if(pick<0||!place(pick,true))return false;
        mandatory.insert(ids[pick]);
    }
    if(decision.reserved && !previewVisitor && number.count(decision.reserved)){
        int i=number.at(decision.reserved);
        if(at[i]<0 && kept<budget && admit(i) && place(i,true))mandatory.insert(ids[i]);
    }

    int regular=budget;
    if(cfg.tenTargets&&cfg.trip==Options::Trip::Returned&&decision.multi&&decision.multi->advanced)
        budget=std::min({regular+2,w.food,seats.total-returnCount(s,w)-2*seats.branches-1});
    while(kept<budget&&kept<int(ids.size())){
        int pick=-1;double best=-1e99;
        for(int i=0;i<int(ids.size());++i)if(at[i]<0){
            if(!admit(i))continue;
            if(kept>=regular){
                bool readyExtra=cfg.tenTargets&&decision.multi->fighter.at(ids[i])&&!g.at(ids[i]).retired;
                if(!readyExtra)continue;
            }
            // Open extra beds for succession, not for redundant high-F adults.
            if(deficit&&qualified>=2&&!cfg.comfortMax&&kept>=seats.base()&&
               !viableMate[i]&&!pure_stock::successor(sevens[i],cats[i].f,cats[i].healthy))continue;
            auto value=cats[i].reserve(cross,cleanSeats,supply,carries[i]);
            if(decision.multi)value+=decision.multi->stock.at(ids[i]);
            if(inherited && cats[i].clean){
                auto& lead=edges[winners.front()];
                double l=kin.estimate(ids[i],ids[lead.i]), r=kin.estimate(ids[i],ids[lead.j]);
                if(l>=0&&r>=0&&l+r<=.20)value+=45;
                if(cats[i].f<=.05)value+=8;
            }
            if(inherited && cats[i].age<=1 && cats[i].healthy && sevens[i]>=6)value+=20;
            if(tracking){
                value+=part.bonus(carries[i],sevens[i]==7)-14*std::max(0.,cats[i].f);
                if(!cleanSeats&&cats[i].clean)value+=115;
                if(relay&&carries[i]&&cats[i].clean&&targetSeats<2)value+=125;
                if(deficit&&cats[i].healthy&&viableMate[i])value+=9;
                if(deficit&&carries[i]&&pure_stock::successor(sevens[i],cats[i].f,cats[i].healthy))value+=12;
            }
            if(value>best){best=value;pick=i;}
        }
        if(pick<0||(!cfg.comfortMax&&kept>=seats.base()&&best<3&&sample<0))break;
        if(!place(pick,true))return false;
    }
    // The optional crew is selected only after all Pure decisions. Preview
    // admissions compete for a breeding seat, never an expedition seat.
    const int pureCount=kept;
    std::vector<Id> extras;
    auto ready=[&](int i){
        Id id=ids[i];auto& v=g.at(id);
        return !w.box.empty()&&w.canBox.count(id)&&v.seed&&v.seed!=UINT64_MAX&&
            cats[i].age>=2&&!v.retired&&!v.banned&&!v.injuries&&!v.has("D/EternalYouth")&&
            v.gearKnown&&v.worn.empty()&&!cfg.locked.count(id)&&!mandatory.count(id)&&
            !a.cats.at(id).preserveDisease;
    };
    if(!previewVisitor&&!cfg.comfortMax&&cfg.pureExtra>0){
        int limit=std::min({w.food,seats.total-seats.branches-returnCount(s,w),
                            pureCount+std::min(4,cfg.pureExtra)});
        std::vector<int> pool;
        for(int i=0;i<int(ids.size());++i)if(at[i]<0&&ready(i))pool.push_back(i);
        auto rank=[&](int i){
            auto& stats=findCat(s,ids[i])->details.genetic;
            int faults=cats[i].defects+int(g.at(ids[i]).slots>0);
            return std::make_pair(decision.multi?decision.multi->fighter.at(ids[i]):0,px_crew::reserveScore(carries[i]&&sevens[i]==7&&!faults,faults,
                std::accumulate(stats.begin(),stats.end(),0),sevens[i],cats[i].age));
        };
        std::stable_sort(pool.begin(),pool.end(),[&](int i,int j){return rank(i)>rank(j);});
        for(int i:pool){
            if(kept>=limit)break;
            if(admit(i)&&place(i,true,true))extras.push_back(ids[i]);
        }
    }
#ifdef MK_PLAYER
    if(!previewVisitor&&!cfg.comfortMax&&cfg.minRoster>0){
        int end=std::min({w.food,seats.total-seats.branches-returnCount(s,w),cfg.minRoster});
        std::vector<int> remaining;
        for(int i=0;i<int(ids.size());++i)if(at[i]<0)remaining.push_back(i);
        auto rank=[&](int i){return std::make_tuple(sevens[i],-cats[i].defects-int(g.at(ids[i]).slots>0),-cats[i].f,-cats[i].age);};
        std::stable_sort(remaining.begin(),remaining.end(),[&](int i,int j){return rank(i)>rank(j);});
        for(int i:remaining){
            if(kept>=end)break;
            place(i,true,true);
        }
    }
#endif
    // An extra birth may exceed the physical house. Keep the pure cull
    // decision, but forbid moves until the new roster passes the safety gate.
    bool overflow=false;
    for(int i=0;i<int(ids.size());++i)if(at[i]<0&&!place(i,false))overflow=true;
    for(int k=0;k<int(caps.size());++k){
        auto r=caps[k];
        if(k==sample){
            if(r.count>4||r.sum.evolution!=base[k].sum.evolution)return false;
            r.sum.evolution=0;
        }
        if(r.count&&(!compatible(r,false)||r.stress()>0))return false;
    }
    // Break ties between otherwise identical reserve placements only.
    // Keep all winners, locks, headcounts, room effects and the roster unchanged.
    a.pureRivalsBefore=a.pureRivalsAfter=0;
    a.pureRiskBefore=a.pureRiskAfter=-1;
    if(!overflow&&winners.size()>1&&kept==int(ids.size())&&!previewVisitor){
        std::vector<int> parent(ids.size(),-1);
        for(auto j:winners){
            auto& e=edges[j];
            parent[e.i]=parent[e.j]=at[e.i];
        }
        std::vector<std::vector<int>> rival(ids.size(),std::vector<int>(keys.size()));
        for(const auto& e:edges){
            if(parent[e.i]>=0&&parent[e.j]<0)++rival[e.j][parent[e.i]];
            if(parent[e.j]>=0&&parent[e.i]<0)++rival[e.i][parent[e.j]];
        }
        auto aura=[](const Effects& t){
            return std::tie(t.comfort,t.stim,t.health,t.evolution,t.appeal,t.suppress,t.risk);
        };
        std::vector<int> spare;
        for(int i=0;i<int(ids.size());++i)if(parent[i]<0){
            a.pureRivalsBefore+=rival[i][at[i]];
            if(at[i]!=sample&&!cfg.roomPins().count(ids[i])&&!a.cats.at(ids[i]).preserveDisease)spare.push_back(i);
        }
        a.pureRivalsAfter=a.pureRivalsBefore;
        // During backcrossing even two spares can produce a high-F litter.
        // Track all possible matings outside the chosen pairs. Unknown
        // kinship has the sentinel value 1 and must not count as low risk.
        std::vector<std::vector<std::pair<int,int>>> risk(ids.size());
        if(cross){
            a.pureRiskBefore=0;
            for(const auto& e:edges)if(e.f>.05&&(parent[e.i]<0||parent[e.j]<0)){
                // Quantize for strict descent even on deep pedigrees.
                int weight=int(e.f*1000000+.5);
                risk[e.i].emplace_back(e.j,weight);risk[e.j].emplace_back(e.i,weight);
                a.pureRiskBefore+=at[e.i]==at[e.j];
            }
            a.pureRiskAfter=a.pureRiskBefore;
        }
        auto reduction=[&](int i,int j){
            int n=0,total=0;
            for(auto [k,f]:risk[i])if(k!=j){
                int d=(at[k]==at[i])-(at[k]==at[j]);
                n+=d;total+=d*f;
            }
            return std::make_pair(n,total);
        };
        // Keep the global rival count and unsafe-pair count nonincreasing.
        // During backcrossing, trade an existing rival between rooms for
        // lower kinship, but never add competition to a tracked line.
        // Bound the optional swap search for large, densely related houses.
        for(int pass=0;ids.size()<=64||pass<8;++pass){
            int x=-1,y=-1,gain=0,safer=0,lower=0;
            for(int i:spare)for(int j:spare){
                if(i>=j||at[i]==at[j]||aura(effects[i])!=aura(effects[j]))continue;
                int left=rival[i][at[i]]-rival[j][at[i]];
                int right=rival[j][at[j]]-rival[i][at[j]];
                int fewer=left+right;
                bool transfer=left<0||right<0;
                if(fewer<0||(transfer&&(!cross||tracking)))continue;
                auto [aCount,aF]=reduction(i,j);
                auto [bCount,bF]=reduction(j,i);
                int delta=aCount+bCount,drop=aF+bF;
                if(delta<0||drop<0||(transfer&&drop==0))continue;
                if(std::tie(delta,drop,fewer)<=std::tie(safer,lower,gain))continue;
                x=i;y=j;gain=fewer;safer=delta;lower=drop;
            }
            if(x<0)break;
            std::swap(at[x],at[y]);a.pureRivalsAfter-=gain;
            a.pureRiskAfter-=safer;
        }
    }
    a.sampleRoom=sample<0?"":keys[sample];
    a.purePart=tracking?watchedPart:"";
    a.partBackups=false;
    if(tracking){
        std::set<Id> fertile;
        for(const auto& e:edges)if(keep.count(e.p.a)&&keep.count(e.p.b)){
            if(carries[e.i])fertile.insert(e.p.a);
            if(carries[e.j])fertile.insert(e.p.b);
        }
        // Keep a replacement if all currently fertile carriers are old.
        a.partBackups=fertile.size()>=2&&std::any_of(fertile.begin(),fertile.end(),
            [&](Id id){return cats[number.at(id)].age<30;});
    }
    a.pure=true;a.pureKeep=keep;a.shifts=0;a.projected.clear();a.nursery.clear();
    a.pureExtras=extras;a.pureFighters.clear();a.pureStable=a.purePreview=false;
    a.purePairs=a.pureClean=0;
    a.secondary.clear();a.groupRoom.clear();a.backup={};a.backupF=-1;
    a.pureBudget=budget;a.essential=essential;
    a.pureQualified=qualified;a.pureTargetAdults=targetAdults;a.pureLowOptions=lowOptions;
    a.pureRoles.clear();
    a.nextMate=0;a.nextYoung.clear();a.neededFromChild=a.throughTwo=a.urgentSevens=0;
    a.safe=!overflow;a.relief=false;a.hazards.clear();a.priority.clear();a.secondGoal.clear();
    a.successorStim=false;a.successor=0;a.nests.clear();a.additionalPairs.clear();
    if(overflow)a.projected=w.rooms;
    else for(size_t k=0;k<keys.size();++k)a.projected[keys[k]]=caps[k];
    for(size_t i=0;i<ids.size();++i){
        auto& v=a.cats.at(ids[i]);v.target=keys[overflow?original[i]:at[i]];
        a.shifts+=!overflow&&at[i]!=original[i];
        if(!cfg.locked.count(ids[i])){
            v.reserve=keep.count(ids[i]);v.role=mandatory.count(ids[i])?"保护占位":v.reserve?"纯属性后备":"待复核";
        }
    }
    for(size_t j=0;j<winners.size();++j){
        auto& e=edges[winners[j]];auto& p=e.p;
        int k=at[e.i];auto& key=keys[k];
        p.carriers=carries[e.i]+carries[e.j];
        if(keys.size()>=3){
            bool bridge=cross&&(external(e.i)||external(e.j)||cats[e.i].outcross||cats[e.j].outcross);
            a.pureRoles[key]=!j?"main":bridge?"cross":j==1?"side":
                tracking&&p.carriers?"relay":p.fixed==7?"produce":"side";
        }
        a.nests[key]=p.carriers?Today::Purpose::Trait:p.fixed==7?Today::Purpose::Produce:
            cross&&(cats[e.i].stray||cats[e.j].stray||cats[e.i].outcross||cats[e.j].outcross)?
                Today::Purpose::Cross:Today::Purpose::Push;
        if(!j){a.pair=p;a.mainF=kin.estimate(p.a,p.b);a.nursery=key;}
        else if(j==1){a.backup=p;a.backupF=kin.estimate(p.a,p.b);a.secondary=key;}
        else a.additionalPairs.emplace(key,p);
        if(caps[k].count>2){a.groupRoom=key;a.relief=true;}
        for(auto id:{p.a,p.b})a.cats.at(id).role=j?"并行亲本":"主亲本";
    }
    std::set<std::string> parts;
    if(tracking){parts.insert(watchedPart);a.priority=watchedPart;}
    a.mainParts=compareParts(g.at(a.pair.a),g.at(a.pair.b),parts);
    for(auto [old,kid]:succession)a.cats.at(kid).role="纯属性幼猫接替";
    a.backupParts=a.backup.a?compareParts(g.at(a.backup.a),g.at(a.backup.b),parts):PartFit{};
    a.seekOutcross=cross;
    for(auto id:extras)a.cats.at(id).role="出征后备";
    if(!previewVisitor&&!cfg.comfortMax){
        a.purePreview=true;
        a.team.clear();a.squad={};
        for(auto& c:s.cats)if(!w.box.empty()&&c.location_key==w.box)a.team.push_back(c.id);
        if(!a.team.empty())a.squad=selectTeam({},a.team,a.cats,{},{},a.emphasis());
        if(a.team.empty()&&a.safe&&w.food>=kept&&(w.boss.empty()||w.countdown>1)){
            if(cfg.trip==Options::Trip::Suggest){
#include "px_dispatch.inl"
            }
            a.squad=selectTeam({},a.team,a.cats,{},{},a.emphasis());
#ifdef MK_PLAYER
            // The earlier general planner counted a different four-cat team.
            a.retained=a.supply;
            for(auto id:a.team){
                auto c=findCat(s,id);
                if(c&&eligible(*c,g.at(id))&&!cfg.locked.count(id))
                    for(int n=0;n<7;++n)a.retained[n]-=c->details.genetic[n]==7;
            }
#endif
        }
    }
    a.stage=tracking?(cross?"单变异引种回交":"单变异传承"):cross?"纯属性引种回交":"纯属性互补繁育";
    a.problem="可育房间 "+std::to_string(winners.size())+"，留猫预算 "+std::to_string(budget);
    if(!extras.empty())a.problem+="，另留出征后备 "+std::to_string(extras.size());
    if(overflow)a.problem="先分流超员猫，重算后再分房";
    return true;
}
