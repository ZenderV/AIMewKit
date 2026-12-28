// Included inside rapidLayout after the native roster and mate checks.
// A complete pure result is final. Never re-rank it by the old expected-yield search.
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
            carries[i]=g.at(ids[i]).has(watchedPart);
            tracking|=bool(carries[i]);
        }
    }
    // Isolated B only. A single ordinary-pool sample room may host
    // expendable reserves. Full cats and carriers never enter this pool.
    const bool sole=tracking&&std::count(carries.begin(),carries.end(),1)==1;
    const bool relay=tracking&&cross;
    int targetAdults=0,strictAdults=0,lowOptions=0;
#ifdef MK_PURE_PRODUCTION
    pure_stock::TwoPairs independent;
#endif
    std::vector<bool> viableMate(ids.size());
    if(relay){
        for(const auto& e:edges){
            if(!pure_stock::viable(e.p.cover,e.f,carries[e.i]+carries[e.j]))continue;
            viableMate[e.i]=viableMate[e.j]=true;
            if(ids[e.i]!=previewVisitor&&ids[e.j]!=previewVisitor){
                ++lowOptions;
#ifdef MK_PURE_PRODUCTION
                independent.add(e.i,e.j);
#endif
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
#ifdef MK_PURE_PRODUCTION
    const bool deficit=relay&&(targetAdults<2||!independent.ready);
#else
    const bool deficit=relay&&(targetAdults<2||lowOptions<2);
#endif
    // Apply founder limits only to optional seats. Protected cats and the
    // targeted mutation must never be lost because of the outcross quota.
    auto external=[&](int i){return cross&&cats[i].stray&&cats[i].age>=2&&sevens[i]<7&&!carries[i];};
    auto admit=[&](int i){return !external(i)||((!relay||viableMate[i])&&stock.admit(cats[i].replaced,sevens[i]));};
    auto trial=[&](int i){return !external(i)||((!relay||viableMate[i])&&stock.trial(cats[i].replaced,sevens[i]));};
    int rescueRoom=-1;
    int sample=-1;
    if(cfg.labParts&&singlePart&&keys.size()>=3&&cross){
        for(int k=0;k<int(keys.size());++k)if(base[k].sum.evolution>0){
            auto r=base[k];if(sample>=0||r.sum.evolution>10)return false;
            r.sum.evolution=0;
            if(roomPlaces(r,true)<4||r.sum.suppress>0)return false;
            sample=k;
        }
    }
    branch_policy::PartSeats part;
    auto founder=[&](Id id){
        auto it=w.family.find(id);
        return id&&it!=w.family.end()&&!it->second[0]&&!it->second[1];
    };
    for(size_t i=0;i<ids.size();++i){
        auto it=w.family.find(ids[i]);if(it==w.family.end())continue;
        auto p=it->second;
        cats[i].outcross=(founder(p[0])&&full.count(p[1]))||(founder(p[1])&&full.count(p[0]));
    }
    branch_policy::Seats seats;
    for(const auto& key:keys)seats.add(w.rooms.at(key));
    int budget=seats.limit(deficit?0:qualified,returnCount(s,w),w.food,cfg.comfortMax);
    if(sample>=0){
        // Sampling uses its own beds. It should not drop the pure house
        // budget merely because this room no longer hosts a selected pair.
        auto spare=base[sample];spare.sum.evolution=0;
        int room=std::clamp(roomPlaces(spare,true)-1,0,4);
        budget=std::min(w.food,budget+std::min(2,room));
    }
    auto caps=base;
    std::vector<int> order(keys.size()),at(ids.size(),-1);
    std::iota(order.begin(),order.end(),0);
    std::stable_sort(order.begin(),order.end(),[&](int x,int y){
        return caps[x].sum.stim>caps[y].sum.stim;
    });
    int kept=0,cleanSeats=0,targetSeats=0;
    std::array<int,7> supply{};
    std::set<Id> keep;
    auto seat=[&](int i,int k,bool retain){
        at[i]=k;caps[k].adjust(effects[i],1);
        if(!retain)return;
        stock.visitors+=external(i);
        keep.insert(ids[i]);++kept;cleanSeats+=cats[i].clean;
        if(carries[i]){++part.seated;part.full+=sevens[i]==7;targetSeats+=cats[i].clean;}
        for(int j=0;j<7;++j)supply[j]+=!!(masks[i]&(1<<j));
    };
    for(size_t i=0;i<ids.size();++i)if(cfg.roomPins().count(ids[i]))seat(int(i),original[i],true);
    std::vector<int> winners;
#ifdef MK_PURE_PRODUCTION
    auto assignPairs=[&](bool joint){
    int partner=-1,partnerRoom=-1;
#endif
    for(int k:order){
        if(k==sample)continue;
        if(kept+2>budget)break;
        int pick=-1;double best=-1e99;
#ifdef MK_PURE_PRODUCTION
        std::vector<std::pair<double,int>> shortlist;
        const bool tail=joint&&order.size()>=4&&k==order[2]&&winners.size()==2&&kept+4<=budget;
#endif
        bool rescuing=false;
        for(int j=0;j<int(edges.size());++j){
            const auto& e=edges[j];
            if(at[e.i]>=0||at[e.j]>=0)continue;
            int count=carries[e.i]+carries[e.j];
            if(!(sole&&count)&&(!trial(e.i)||!trial(e.j)||(external(e.i)&&external(e.j))))continue;
            if(tracking&&!part.seated&&!count&&kept+2==budget)continue;
            auto r=caps[k];
            if(at[e.i]<0)r.adjust(effects[e.i],1);
            if(at[e.j]<0)r.adjust(effects[e.j],1);
            if(r.sum.suppress>.99||roomPlaces(r,false)<r.count+(cfg.comfortMax?0:1))continue;
            double score=branch_policy::purePair(e.p,r,e.f,g.at(e.p.a),g.at(e.p.b),
                cats[e.i],cats[e.j],cross,kept,budget,cleanSeats,stock);
            if(tracking){
                bool perfect=(carries[e.i]&&sevens[e.i]==7)||(carries[e.j]&&sevens[e.j]==7);
                score+=part.bonus(count,perfect);
                if(e.p.cover==7&&count)score+=.9*e.p.fixed;
                score-=42*e.f;
                if(!cleanSeats&&(cats[e.i].clean||cats[e.j].clean))score+=8;
#ifdef MK_PURE_PRODUCTION
                if(!sole&&keys.size()>=3){
                    score+=pure_stock::production(e.p.cover,e.p.fixed,e.f,int(winners.size()),
                        cats[e.i].stray||cats[e.j].stray);
                }
#endif
                if(relay){
                    bool bridge=external(e.i)||external(e.j)||cats[e.i].outcross||cats[e.j].outcross;
                    score+=pure_stock::relayPair(e.p.cover,e.p.fixed,e.f,count,bridge,deficit,int(winners.size()));
                    if(winners.size()==1&&e.f<=pure_stock::preferred){
                        // Prefer a side line unrelated to the two main parents.
                        auto& lead=edges[winners.front()];
                        double worst=0;
                        for(auto x:{e.i,e.j})for(auto y:{lead.i,lead.j}){
                            auto f=kin.estimate(ids[x],ids[y]);
                            worst=std::max(worst,f<0?1.:f);
                        }
                        if(worst<=pure_stock::preferred)score+=9;
                    }
                }
            }
            // A sole source may have only a few nights left. Other
            // rooms and multi-carrier families retain normal scoring.
            bool rescue=sole&&count==1&&e.f<1;
            if(rescue)score=branch_policy::rescuePair(e.p,r,e.f,g.at(e.p.a),g.at(e.p.b),watchedPart);
#ifdef MK_PURE_PRODUCTION
            if(joint&&k==order.front()&&pure_stock::viable(e.p.cover,e.f,count))
                shortlist.emplace_back(-score,j);
            if(tail&&e.p.cover==7&&count&&e.f>=0&&e.f<1)shortlist.emplace_back(-score,j);
            // The proposed partner still has to pass this room's normal gates.
            if(j==partner&&k==partnerRoom){pick=j;break;}
#endif
            if(rescue>rescuing||(rescue==rescuing&&score>best)){
                best=score;pick=j;rescuing=rescue;
            }
        }
        if(pick<0)continue;
#ifdef MK_PURE_PRODUCTION
        if(shortlist.size()>1&&(!tail||edges[pick].f>pure_stock::preferred)){
            // Bound the quadratic work even on large houses. Both rooms
            // keep their own aura, fertility and capacity checks.
            const size_t limit=std::min<size_t>(48,shortlist.size());
            std::partial_sort(shortlist.begin(),shortlist.begin()+limit,shortlist.end());
            int floor=edges[pick].p.fixed;
            if(!pure_stock::viable(edges[pick].p.cover,edges[pick].f,
                                   carries[edges[pick].i]+carries[edges[pick].j]))floor=0;
            double total=-1e99;
            for(size_t m=0;m<limit;++m){
                auto [cost,j]=shortlist[m];auto& u=edges[j];
                if(!tail&&u.p.fixed<floor)continue;
                for(size_t n=0;n<limit;++n){
                    int h=shortlist[n].second;auto& v=edges[h];
                    if(u.i==v.i||u.i==v.j||u.j==v.i||u.j==v.j)continue;
                    if((external(u.i)||external(u.j))&&(external(v.i)||external(v.j)))continue;
                    int room=order[tail?3:1];
                    auto r=caps[room];
                    r.adjust(effects[v.i],1);r.adjust(effects[v.j],1);
                    if(r.sum.suppress>.99||roomPlaces(r,false)<r.count+(cfg.comfortMax?0:1))continue;
                    auto phi=[&](int x,int y){return kin.estimate(ids[x],ids[y]);};
                    double f=pure_stock::nextCross(phi(u.i,v.i),phi(u.i,v.j),phi(u.j,v.i),phi(u.j,v.j));
                    if(f<0||(!tail&&f>pure_stock::preferred))continue;
                    double score=-cost+branch_policy::pairScore(v.p,r,v.f,g.at(v.p.a),g.at(v.p.b),false)
                        +6*v.p.fixed+4*(carries[v.i]+carries[v.j])-80*(v.f+f);
                    if(tail){
                        // Two fallback rooms can strand one close-relative
                        // pair. Price their joint risk and worst litter.
                        auto merit=[&](const Edge& e,int home){
                            auto space=caps[home];
                            space.adjust(effects[e.i],1);space.adjust(effects[e.j],1);
                            return branch_policy::pairScore(e.p,space,e.f,g.at(e.p.a),g.at(e.p.b),false)
                                +3*e.p.fixed+40*(e.f<=pure_stock::preferred)-260*e.f;
                        };
                        score=merit(u,k)+merit(v,room)-180*std::max(u.f,v.f);
                    }
                    if(score>total){total=score;pick=j;partner=h;partnerRoom=room;}
                }
            }
        }
#endif
        if(rescuing)rescueRoom=k;
        auto& e=edges[pick];stock.breeders+=external(e.i)||external(e.j);
        if(at[e.i]<0)seat(e.i,k,true);
        if(at[e.j]<0)seat(e.j,k,true);
        winners.push_back(pick);
    }
#ifdef MK_PURE_PRODUCTION
    };
    if(relay&&!sole&&sample<0&&keys.size()>=3&&budget>=kept+4){
        // Compare all selected rooms from the same starting seats. Moving
        // the two best outcrosses to the front can leave close kin behind.
        auto state=std::tie(caps,at,stock,keep,part,kept,cleanSeats,targetSeats,supply,rescueRoom,winners);
        auto snapshot=[&](){return std::make_tuple(caps,at,stock,keep,part,kept,cleanSeats,targetSeats,supply,rescueRoom,winners);};
        auto audit=[&](){
            pure_stock::RoomRisk result;
            for(int j:winners){
                auto& e=edges[j];
                result.add(e.f,pure_stock::viable(e.p.cover,e.f,carries[e.i]+carries[e.j]));
            }
            return result;
        };
        auto start=snapshot();
        assignPairs(false);
        auto baseline=snapshot();auto prior=audit();
        state=std::move(start);
        assignPairs(true);
        if(!audit().preserves(prior))state=std::move(baseline);
    }else assignPairs(false);
#endif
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
            if(k==rescueRoom)cost+=2.1;
            if(probe)cost-=4;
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
    mandatory.insert(a.homeSupport.begin(),a.homeSupport.end());
    for(int i=0;i<int(ids.size());++i){
        auto id=ids[i];
        if(id!=previewVisitor&&(essential.count(id)||(cfg.admitted(s.game_day,id))||
           branch_policy::fixedResident(*findCat(s,id),g.at(id),w,cfg)))mandatory.insert(id);
        if(!tracking&&!cfg.focus.empty()&&g.at(id).has(cfg.focus))mandatory.insert(id);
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
    while(kept<budget&&kept<int(ids.size())){
        int pick=-1;double best=-1e99;
        for(int i=0;i<int(ids.size());++i)if(at[i]<0){
            if(!admit(i))continue;
            // Open extra beds for succession, not for redundant high-F adults.
            if(deficit&&qualified>=2&&!cfg.comfortMax&&kept>=seats.base()&&
               !viableMate[i]&&!pure_stock::successor(sevens[i],cats[i].f,cats[i].healthy))continue;
            auto value=cats[i].reserve(cross,cleanSeats,supply,carries[i]);
            if(tracking){
                value+=part.bonus(carries[i],sevens[i]==7)-14*std::max(0.,cats[i].f);
                if(!cleanSeats&&cats[i].clean)value+=115;
                if(relay&&carries[i]&&cats[i].clean&&targetSeats<2)value+=125;
                if(deficit&&cats[i].healthy&&viableMate[i])value+=9;
                if(deficit&&carries[i]&&pure_stock::successor(sevens[i],cats[i].f,cats[i].healthy))value+=12;
#ifdef MK_PURE_PRODUCTION
                if(keys.size()>=3){
                    if(sevens[i]==7)value+=cats[i].healthy?36:19;
                    if(sevens[i]==6&&cats[i].healthy)value+=14;
                }
#endif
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
            return pure_crew::reserveScore(carries[i]&&sevens[i]==7&&!faults,faults,
                std::accumulate(stats.begin(),stats.end(),0),sevens[i],cats[i].age);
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
            std::vector<pure_crew::Row> rows(ids.size());
            for(int j:winners){
                const auto& e=edges[j];
                rows[e.i].parent=rows[e.j].parent=true;
                a.purePairs+=bool(carries[e.i]||carries[e.j]);
            }
            for(int i=0;i<int(ids.size());++i)if(keep.count(ids[i])){
                Id id=ids[i];auto& v=g.at(id);auto& row=rows[i];
                row.ready=ready(i)&&at[i]!=sample&&(!carries[i]||a.partBackups);
                row.adult=cats[i].age>=2;row.fertile=eligible(*findCat(s,id),v);
                row.healthy=!birthDefects(v)&&!v.slots;
                row.carrier=carries[i];row.full=sevens[i]==7;row.mask=masks[i];
                row.f=cats[i].f;row.branch=cats[i].stray||cats[i].outcross;
                row.extra=std::find(extras.begin(),extras.end(),id)!=extras.end();
                row.score=row.graduate()?a.cats.at(id).power:sevens[i]-cats[i].defects-int(v.slots>0);
#ifdef MK_PLAYER
                row.score=a.cats.at(id).power;
#endif
            }
            auto safe=[&](const std::vector<int>& proposed){
                std::set<Id> away;
                auto projected=caps;
                for(int i:proposed){
                    away.insert(ids[i]);projected[at[i]].adjust(effects[i],-1);
                }
                for(int i:proposed)if(!safeAfter(caps[at[i]],projected[at[i]],false))return false;
                return departures(s,w,a,away).conflict.empty();
            };
            auto crew=pure_crew::select(rows,a.purePairs,tracking&&w.transmittedParts.count(watchedPart),
                                        cfg.pureParty,safe);
            a.pureStable=crew.stable;a.pureClean=crew.after.clean;
            for(int i:crew.team){
                a.team.push_back(ids[i]);
                if(rows[i].graduate())a.pureFighters.push_back(ids[i]);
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
