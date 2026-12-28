#ifdef MK_BETA_PURE
#include "branch_policy.inl"
#include "pure_crew.hpp"
#ifdef MK_PX_SHARED
#include "px_crew.hpp"
#endif
#endif
// D150-155: four full litters from the same high-F pair left no
// replacements. Rotate once two litters are on record, retaining a
// positive score for the only viable pair. Unknown F is not evidence.
inline double repeatCost(bool wash,int fixed,double f,int recent){
    if(!wash||fixed!=7||f<.25||f>=1.||recent<2)return 1.;
    return 1.+std::min(3,recent-1)*.5;
}
// D166-170: #475 was admitted, yet got one night with a full seven.
// Value the first usable hybrid as an intermediate, then switch back
// to recovering all seven. This affects the side room score only.
inline int bridgeWeight(int fixed,double f,bool unusedFounder,bool recovery){
    if(f==0&&unusedFounder&&fixed>0)return std::max(4,fixed);
    if(recovery&&f>=0&&f<.125&&fixed>=3)return std::min(7,fixed+2);
    return fixed;
}
// Relative weight for the selected trait, computed once per eligible pair.
// The disease draw is a two-slot estimate. Skill and mutation competition
// are ranking heuristics, not the probability of a newborn carrying a trait.
inline double traitWeight(Pair& p,const Genes& x,const Genes& y,const std::string& goal){
    assessTarget(p,x,y,goal);
    if(!p.carriers||goal=="P/SKILLSHARE")return 0.;
    if(goal.rfind("D/",0)==0)return p.draw;
    if(goal.rfind("M/",0)==0)
        return p.carriers/(1.+compareParts(x,y,{goal}).goalConflicts);
    int extra=0;
    if(goal.rfind("A/",0)==0||goal.rfind("P/",0)==0)
        for(auto parent:{&x,&y})for(auto& [key,level]:parent->skills)
            if(key.size()>1&&key[0]==goal[0]&&key!=goal&&key!="P/SKILLSHARE")++extra;
    return double(p.carriers)/(1+extra);
}
// First-seven mode. Re-evaluate resident effects on every candidate layout.
// A shared parent is counted once in the matching; a crowded room dilutes
// its best cross. Scores compare layouts and are not nightly probabilities.
inline bool rapidLayout(const RoomSnapshot& s,const Profiles& g,const World& w,const Options& cfg,
                        const std::vector<Pair>& pairs,Kinship& kin,Today& a,Id previewVisitor=0){
    if(!cfg.rush||!a.complete||a.remains||!w.effects||!w.resources||w.rooms.empty()||
       !cfg.uses.empty()||a.explorer||w.defense()||!w.defenseKnown||a.holdBox)return false;
#ifndef MK_PLAYER
    if(pairs.empty())return false;
#endif
    std::vector<std::string> keys;
    std::vector<Capacity> base;
    std::map<std::string,int> rooms;
    for(auto& [key,cap]:w.rooms){
        if(!home(key)||!findRoom(s,key))return false;
        rooms[key]=int(keys.size());keys.push_back(key);base.push_back(cap);
    }
    std::vector<Id> ids;
    std::vector<int> sevens,masks;
    std::map<Id,int> number;
    std::vector<Effects> effects;
    std::vector<int> original,movable;
    for(auto& c:s.cats)if(home(c.location_key)){
        if(!rooms.count(c.location_key)||!w.aura.count(c.id)||!g.count(c.id)||g.at(c.id).dead||
           !c.active||c.record_only||!g.at(c.id).complete)return false;
        int n=int(ids.size()),r=rooms[c.location_key];
        number[c.id]=n;ids.push_back(c.id);original.push_back(r);sevens.push_back(genetic7(c));
        masks.push_back(sevenMask(c));
        effects.push_back(w.aura.at(c.id));base[r].adjust(effects.back(),-1);
        if(!cfg.roomPins().count(c.id))movable.push_back(n);
    }
    if(int(ids.size())!=a.housed||keys.size()>5)return false;
#ifdef MK_BETA_PURE
    if(ids.size()>64&&!branch_policy::enabled(cfg))return false;
#else
    if(ids.size()>64)return false;
#endif
    for(auto& c:base)if(c.count)return false;
    struct Edge {int i,j;Pair p;double f;bool improves;int recent;bool backcross;};
    std::vector<Edge> edges;
    for(auto p:pairs)
    if(number.count(p.a)&&number.count(p.b)&&p.measured()&&p.litter>0&&p.attempts(0)>0){
        if(cfg.autoTeam&&(std::find(a.team.begin(),a.team.end(),p.a)!=a.team.end()||
           std::find(a.team.begin(),a.team.end(),p.b)!=a.team.end()))continue;
        auto f=kin.estimate(p.a,p.b);
        int i=number[p.a],j=number[p.b];
        auto past=w.recentLitters.find({p.a,p.b});
        auto mixed=[&](Id id){
            auto it=w.family.find(id);
            if(it==w.family.end())return false;
            auto origin=kin.estimate(it->second[0],it->second[1]);
            return origin>=0&&origin<.125;
        };
        // Two complementary sixes can recover all seven loci as well.
        bool backcross=!p.kin&&f>=0&&f<.25&&p.cover==7&&p.fixed>=3&&
            (mixed(p.b)||mixed(p.a));
        edges.push_back({i,j,p,f<0?1.:f,p.cover>std::max(sevens[i],sevens[j]),
                         past==w.recentLitters.end()?0:past->second,backcross});
    }
    if(edges.empty())return false;
#ifdef MK_BETA_PURE
#ifdef MK_PX_SHARED
    if(w.decision){
#include "px_layout.inl"
    }else
#endif
    {
#include "pure_layout.inl"
    }
    if(ids.size()>64)return false;
#endif
    auto value=[](const Pair& p,const Capacity& r){
        return p.cover==7?fullYield(p,r):p.attempts(r.net())*p.litter*std::pow(2.,p.cover-7)*(.5+.1*p.fixed);
    };
    // Approximate the chance of exceeding the best resident's number of
    // sevens. Like fullYield, this is conditional on choosing the pair.
    int peak=*std::max_element(sevens.begin(),sevens.end());
    // D66-70: two high-output rooms repeatedly selected the same five
    // stats. Keep both rooms capable of beating the current resident and
    // give the missing stats a route into a different high-stat family.
    int reachable=0,available=0;
    for(const auto& e:edges)if(e.p.cover>peak){
        reachable=std::max(reachable,e.p.cover);
        available|=masks[e.i]|masks[e.j];
    }
    const bool combineRooms=cfg.complement&&keys.size()>1&&peak>=4&&peak<6&&
        reachable<7&&available==127;
    auto improvement=[&](const Pair& p,const Capacity& r){
        if(p.cover<=peak)return 0.;
        double b=r.sum.stim/100.,pick=(1.+std::max(0.,b))/(2.+std::abs(b));
        int need=peak+1-p.fixed,n=p.cover-p.fixed;
        double mass=1.,tail=0.;
        for(int i=0;i<n;++i)mass*=pick;
        for(int k=n;k>=need;--k){
            tail+=mass;
            mass*=k*(1.-pick)/((n-k+1)*pick);
        }
        return tail*p.attempts(r.net())*p.litter;
    };
    // D127: the last full pair can still breed alongside a disjoint
    // hybrid recovery pair. A new donor still needs a third full mate.
    bool production=cfg.phased&&a.perfect>=2&&keys.size()>1&&cfg.mateSkill.empty()&&
        a.lines.size()<=1&&std::any_of(edges.begin(),edges.end(),
            [](const Edge& e){return e.p.fixed==7;});
    const std::string goal=!cfg.focus.empty()?cfg.focus:
        a.lines.empty()?"":a.lines.begin()->first;
    bool diversify=production&&cfg.newBlood;
    // A single resident founder can supply several unrelated-to-core
    // crosses but still be the parent of every promising recruit.
    std::set<Id> donors;
    std::set<Id> sourceParents;
    if(diversify)for(size_t i=0;i<ids.size();++i){
        auto it=w.family.find(ids[i]);
        if(it==w.family.end()||sevens[i]<3)continue;
        auto origin=kin.estimate(it->second[0],it->second[1]);
        if(origin>=0&&origin<.125)sourceParents.insert(it->second.begin(),it->second.end());
    }
    bool targeting=production&&!goal.empty()&&goal!="P/SKILLSHARE";
    std::vector<double> sourceWeight(edges.size());
    if(targeting)for(size_t j=0;j<edges.size();++j){
        auto& p=edges[j].p;
        sourceWeight[j]=traitWeight(p,g.at(p.a),g.at(p.b),goal);
    }
    auto fresh=[&](const Edge& e){
        return !e.p.kin&&e.f<.125&&e.p.fixed>0&&(sevens[e.i]==7||sevens[e.j]==7);
    };
    if(diversify)for(auto& e:edges)if(fresh(e)&&e.f==0&&e.p.attempts(2)>=.05){
        for(int i:{e.i,e.j}){
            const auto& parents=w.family.at(ids[i]);
            if(!parents[0]&&!parents[1])donors.insert(ids[i]);
        }
    }
    std::vector<int> sideWeight;
    for(auto& e:edges){
        bool unused=false;
        for(auto id:{e.p.a,e.p.b})
            if(donors.count(id)&&!sourceParents.count(id))unused=true;
        sideWeight.push_back(bridgeWeight(e.p.fixed,e.f,unused&&!e.recent,e.backcross));
    }
    // At maturity a fourth or fifth nest competes with recovery space.
    // Credit a clinic only for an injured resident who can actually use it.
    std::vector<int> patients;
    if(production&&keys.size()>=4)for(int i=0;i<int(ids.size());++i)
        if(g.at(ids[i]).injuries&&!a.cats.at(ids[i]).preserveDisease)patients.push_back(i);
    using Score=std::tuple<double,int,int,int,double,double,double,int,double,int,double,double,double,double,int,double,int>;
    struct Layout {
        std::vector<int> at;
        std::vector<Capacity> caps;
        Score score;
        std::vector<int> winners;
    };
    auto evaluate=[&](const std::vector<int>& at){
        auto caps=base;
        int moves=0;
        std::vector<bool> preserve(keys.size());
        for(size_t i=0;i<ids.size();++i){
            caps[at[i]].adjust(effects[i],1);moves+=at[i]!=original[i];
            if(a.cats.at(ids[i]).preserveDisease)preserve[at[i]]=true;
        }
        double penalty=0;
        for(size_t k=0;k<keys.size();++k)if(caps[k].count){
            auto& r=caps[k];
            if(!compatible(r,preserve[k]))penalty+=1000*r.count;
            penalty+=r.stress();
        }
        std::vector<int> best(keys.size(),-1),count(keys.size());
        std::vector<double> total(keys.size()),gain(keys.size()),competition(keys.size());
        std::vector<double> pressure(ids.size()),cost(edges.size()),progress(edges.size());
        auto rank=[&](int j){
            auto& e=edges[j];auto& cap=caps[at[e.i]];
            return std::make_tuple(e.p.cover==7,progress[j],e.improves,value(e.p,cap),e.p.cover,e.p.fixed,-e.f);
        };
        for(int j=0;j<int(edges.size());++j){
            auto& e=edges[j];int k=at[e.i];auto& r=caps[k];
            if(k!=at[e.j]||r.sum.suppress>.99||r.net()<=-10)continue;
            cost[j]=.5+e.p.attempts(r.net())+e.recent;
            if(diversify&&e.p.kin)cost[j]*=2.;
            pressure[e.i]+=cost[j];pressure[e.j]+=cost[j];
            ++count[k];total[k]+=value(e.p,r);
            if(e.improves)gain[k]+=value(e.p,r);
            // Model competition for mates using both mutual attraction and
            // observed litters. Do not infer failure from a group night.
            if(!e.improves&&e.p.cover<7)
                competition[k]+=e.p.attempts(r.net())+2*e.recent;
        }
        // Only competing mates of either parent dilute this cross. A
        // productive pairing elsewhere in the room does not block it.
        double breakthrough=0,yield=0;
        std::vector<int> stable(keys.size(),-1),cross(keys.size(),-1);
        std::vector<double> bridge(keys.size()),productionValue(keys.size());
        std::vector<int> selected(keys.size(),-1);
        std::vector<double> trait(keys.size());
        for(int j=0;j<int(edges.size());++j)if(cost[j]>0){
            auto& e=edges[j];int k=at[e.i];
            double other=std::max(0.,pressure[e.i]+pressure[e.j]-2*cost[j]);
            // D79-80: the sole LCK parent had five competing mates.
            // Count those rivals even when they improve a weaker genotype.
            // A disjoint pair in this room can still produce its own litter.
            auto full=fullYield(e.p,caps[k])/(1.+other);
            if(production&&full>0){
                // Keep a productive room even when the only full pair
                // is related. Prefer lower F when comparable pairs exist.
                auto output=diversify?full/(1.+2.*e.f+int(e.p.kin)):full;
                output/=repeatCost(diversify,e.p.fixed,e.f,e.recent);
                if(e.p.fixed==7&&output>productionValue[k]){
                    productionValue[k]=output;stable[k]=j;
                }
                if(diversify&&(fresh(e)||e.backcross)&&e.p.attempts(caps[k].net())>=.05){
                    // Prefer returning to seven over repeating a one-locus
                    // founder cross. Competing mates matter on both sides.
                    double merit=e.p.attempts(caps[k].net())*e.p.litter*std::pow(2.,sideWeight[j]-7)/
                        ((1.+other)*(1.+8.*e.f));
                    if(merit>bridge[k]){bridge[k]=merit;cross[k]=j;}
                }
            }
            // Once another room can keep producing sevens, a rare source
            // need not cover all seven loci to found a replacement line.
            if(sourceWeight[j]>0){
                double stim=std::max(0.,caps[k].sum.stim);
                double boost=goal.rfind("D/",0)==0?1.:
                    goal.rfind("A/",0)==0?std::min(1.,.20+.025*stim):
                    goal.rfind("P/",0)==0?std::min(1.,.05+.01*stim):1.+.01*stim;
                double merit=e.p.attempts(caps[k].net())*e.p.litter*sourceWeight[j]*boost*
                    (1.+.1*(e.p.cover+e.p.fixed))/((1.+other)*(1.+e.f));
                if(merit>trait[k]){trait[k]=merit;selected[k]=j;}
            }
            yield+=full/repeatCost(diversify,e.p.fixed,e.f,e.recent);
            progress[j]=e.p.cover==7?full:improvement(e.p,caps[k])/(1.+other);
            breakthrough+=progress[j];
            if(best[k]<0||rank(j)>rank(best[k]))best[k]=j;
        }
        // Keep one candidate per room and union of loci. There are at
        // most 28 five- or six-stat masks per room, regardless of roster.
        double joint=0;
        int first=-1,second=-1;
        if(combineRooms){
            std::array<std::array<int,128>,5> top{};
            std::vector<std::pair<int,int>> seen;
            for(int j=0;j<int(edges.size());++j)if(progress[j]>0){
                const auto& e=edges[j];
                int room=at[e.i],mask=masks[e.i]|masks[e.j];
                auto& slot=top[room][mask];
                if(!slot)seen.emplace_back(room,mask);
                if(!slot||rank(j)>rank(slot-1))slot=j+1;
            }
            for(auto [room,mask]:seen)for(auto [other,bits]:seen){
                if(room>=other||(mask|bits)!=127)continue;
                int x=top[room][mask]-1,y=top[other][bits]-1;
                if(std::max(edges[x].p.cover,edges[y].p.cover)<reachable)continue;
                double merit=progress[x]*progress[y];
                if(merit>joint){joint=merit;first=x;second=y;}
            }
            if(joint>0){
                best[at[edges[first].i]]=first;
                best[at[edges[second].i]]=second;
            }
        }
        double split=0,goalYield=0;
        if(production){
            // Score actual disjoint rooms. Neither parent can appear in
            // both lines. Favor a balanced chance of producing both litters.
            size_t main=0,side=0;
            for(size_t i=0;i<keys.size();++i)if(stable[i]>=0)
                for(size_t k=0;k<keys.size();++k)if(k!=i&&cross[k]>=0){
                    double joint=productionValue[i]*bridge[k];
                    if(joint>split){split=joint;main=i;side=k;}
                }
            if(split>0){best[main]=stable[main];best[side]=cross[side];}
            // Keep one full pair elsewhere while selecting a source cross.
            for(size_t i=0;i<keys.size();++i)if(stable[i]>=0)
                for(size_t k=0;k<keys.size();++k)if(k!=i&&selected[k]>=0){
                    double joint=productionValue[i]*trait[k];
                    if(joint>goalYield){goalYield=joint;main=i;side=k;}
                }
            if(goalYield>0){
                first=best[main]=stable[main];
                second=best[side]=selected[side];
            }
        }
        double quality=0,risk=0,advance=0;int maxCover=0,complementary=0;
        std::vector<int> winners;
        for(size_t k=0;k<keys.size();++k)if(best[k]>=0){
            auto& e=edges[best[k]];winners.push_back(best[k]);
            double dilution=count[k]+competition[k];
            quality+=total[k]/count[k];
            if(gain[k]>0){++complementary;advance+=gain[k]/dilution;}
            risk+=e.f;maxCover=std::max(maxCover,e.p.cover);
        }
        std::sort(winners.begin(),winners.end(),[&](int x,int y){
            if(goalYield>0){
                auto role=[&](int j){return j==first?0:j==second?1:2;};
                if(role(x)!=role(y))return role(x)<role(y);
            }
            bool left=x==first||x==second,right=y==first||y==second;
            return left!=right?left:rank(x)>rank(y);
        });
        // Keep room for selection within each nest. A difference of one
        // or two residents is fine, concentrating everyone else is not.
        int imbalance=0;
        for(size_t k=0;k<keys.size();++k)if(best[k]>=0)
            for(size_t j=0;j<keys.size();++j)if(j!=k)
                imbalance+=std::max(0,caps[j].count-caps[k].count-2);
        // High libido alone cannot make a 1+0 cross produce two inherited
        // sevens. Prefer disjoint rooms where each parent adds a new locus.
        double recovery=0;
        for(int i:patients){
            auto& r=caps[at[i]];
            if(r.sum.health>=10)recovery+=std::min(25.,r.sum.health)+(best[at[i]]<0?3.:0.);
        }
        int active=int(winners.size());
        int parallel=production?std::min(3,active):active;
        Score score{-penalty,int(yield>0),parallel,-imbalance,goalYield,split,recovery,active,yield,complementary,joint,breakthrough,advance,quality,maxCover,-risk,-moves};
        return Layout{at,caps,score,winners};
    };
    auto best=evaluate(original);
    auto probe=[&](const std::vector<int>& at){
        auto result=evaluate(at);
        if(result.score>best.score)best=std::move(result);
    };
#ifdef MK_BETA_PURE
    // Add one greedy simulator layout to the live search. The ordinary
    // evaluator still checks the final auras, comfort, rivals and balance.
    if(branch_policy::enabled(cfg)){
        auto seed=original;
        auto caps=base;
        std::vector<bool> seated(ids.size());
        for(size_t i=0;i<ids.size();++i)if(cfg.roomPins().count(ids[i])){
            seated[i]=true;caps[original[i]].adjust(effects[i],1);
        }
        std::vector<int> order(keys.size());
        std::iota(order.begin(),order.end(),0);
        std::stable_sort(order.begin(),order.end(),[&](int i,int j){
            return caps[i].sum.stim>caps[j].sum.stim;
        });
        for(int k:order){
            const Edge* pick=nullptr;
            double top=0;
            for(auto& e:edges){
                if(seated[e.i]||seated[e.j])continue;
                auto r=caps[k];
                r.adjust(effects[e.i],1);r.adjust(effects[e.j],1);
                if(r.sum.suppress>.99||r.net()<0||!compatible(r,false))continue;
                double score=branch_policy::pairScore(e.p,r,e.f,g.at(e.p.a),g.at(e.p.b),peak==7);
                if(!pick||score>top){pick=&e;top=score;}
            }
            if(pick)for(int i:{pick->i,pick->j}){
                seated[i]=true;seed[i]=k;caps[k].adjust(effects[i],1);
            }
        }
        for(int i:movable)if(!seated[i]){
            int to=-1;
            std::tuple<bool,double,int,bool> rank;
            for(int k:order){
                auto r=caps[k];r.adjust(effects[i],1);
                auto v=std::make_tuple(!compatible(r,a.cats.at(ids[i]).preserveDisease),
                    r.stress()-caps[k].stress(),r.count,k!=original[i]);
                if(to<0||v<rank){rank=v;to=k;}
            }
            seed[i]=to;caps[to].adjust(effects[i],1);
        }
        probe(seed);
    }
#endif
    size_t size=1;
    for(auto i:movable)if((size*=keys.size())>4096)break;
    if(size<=4096){
        auto at=original;
        for(size_t n=0;n<size;++n){
            auto v=n;
            for(auto i:movable){at[i]=int(v%keys.size());v/=keys.size();}
            probe(at);
        }
    }else{
        // Seed alternative nests, then improve using single moves and swaps.
        // Per-frame work stays bounded even with a large existing roster.
        // The six local passes alone cannot redistribute a large group
        // on the first morning after a room unlock. Try both the ordinary
        // plan and a capacity-aware split with locks in their original room.
        if(keys.size()>=3){
            auto seed=original;
            bool valid=a.safe;
            for(int i:movable){
                auto to=rooms.find(a.cats.at(ids[i]).target);
                if(to==rooms.end()){valid=false;break;}
                seed[i]=to->second;
            }
            if(valid)probe(seed);
            auto caps=base;
            for(int i=0;i<int(ids.size());++i)if(cfg.roomPins().count(ids[i]))
                caps[original[i]].adjust(effects[i],1);
            for(int i:movable){
                std::tuple<bool,double,int,bool> rank;
                int to=-1;
                for(int k=0;k<int(keys.size());++k){
                    auto next=caps[k];next.adjust(effects[i],1);
                    auto r=std::make_tuple(!compatible(next,a.cats.at(ids[i]).preserveDisease),
                        next.stress()-caps[k].stress(),next.count,k!=original[i]);
                    if(to<0||r<rank){rank=r;to=k;}
                }
                seed[i]=to;caps[to].adjust(effects[i],1);
            }
            probe(seed);
        }
        int budget=std::max(80,24000/int(edges.size()+1));
        for(auto& e:edges){
            for(int k=0;k<int(keys.size())&&budget>0;++k){
                if((cfg.roomPins().count(ids[e.i])&&original[e.i]!=k)||
                   (cfg.roomPins().count(ids[e.j])&&original[e.j]!=k))continue;
                auto at=original;at[e.i]=at[e.j]=k;probe(at);--budget;
            }
            if(budget<=0)break;
        }
        budget=std::max(160,60000/int(edges.size()+1));
        for(int pass=0;pass<6&&budget>0;++pass){
            auto at=best.at;
            for(auto i:movable){
                int old=at[i];
                for(int k=0;k<int(keys.size())&&budget>0;++k)if(k!=old){
                    at[i]=k;probe(at);--budget;
                }
                at[i]=old;
                for(auto j:movable)if(i<j&&at[i]!=at[j]&&budget>0){
                    std::swap(at[i],at[j]);probe(at);std::swap(at[i],at[j]);--budget;
                }
            }
            if(best.at==at)break;
        }
    }
    if(best.winners.empty()||std::get<0>(best.score)<-.001)return false;
    a.shifts=0;a.projected.clear();a.nursery.clear();a.secondary.clear();a.groupRoom.clear();
    a.safe=true;a.relief=false;a.problem.clear();a.hazards.clear();a.secondGoal.clear();
    a.successorStim=false;a.successor=0;
    for(size_t k=0;k<keys.size();++k)a.projected[keys[k]]=best.caps[k];
    for(size_t i=0;i<ids.size();++i){
        auto& v=a.cats.at(ids[i]);v.target=keys[best.at[i]];
        if(v.role=="主亲本"||v.role=="后备亲本")v.role="留家候补";
        a.shifts+=best.at[i]!=original[i];
    }
    a.backup={};a.backupF=-1;a.nests.clear();a.additionalPairs.clear();
    for(size_t j=0;j<best.winners.size();++j){
        auto& e=edges[best.winners[j]];auto& p=e.p;
        int k=best.at[e.i];auto& room=keys[k];
        a.nests[room]=j==1&&std::get<4>(best.score)>0?Today::Purpose::Trait:
            production&&p.fixed==7?Today::Purpose::Produce:
            diversify&&(fresh(e)||e.backcross)?Today::Purpose::Cross:Today::Purpose::Push;
        if(j==0){a.pair=p;a.mainF=kin.estimate(p.a,p.b);a.nursery=room;}
        if(j==1){a.backup=p;a.backupF=kin.estimate(p.a,p.b);a.secondary=room;}
        if(j>=2)a.additionalPairs.emplace(room,p);
        if(best.caps[k].count>2){a.groupRoom=room;a.relief=true;}
        for(auto id:{p.a,p.b}){
            auto& v=a.cats.at(id);v.reserve=true;v.role=j?"并行亲本":"主亲本";
        }
    }
    a.stage=best.winners.size()>1?"多房并行繁育":"集中互补繁育";
    for(int i:patients){
        auto& v=a.cats.at(ids[i]);
        if(!v.reserve&&!a.nests.count(v.target)&&best.caps[best.at[i]].sum.health>=10)v.role="疗伤安置";
    }
    if(diversify){
        if(std::get<5>(best.score)>0)a.stage="全 7 量产与旁系洗血";
        a.seekOutcross=a.perfect>=3&&((donors.size()==1&&sourceParents.count(*donors.begin()))||
            std::none_of(edges.begin(),edges.end(),[&](const Edge& e){
            return fresh(e)&&e.f==0&&e.p.attempts(2)>=.05;
        }));
    }
    if(std::get<4>(best.score)>0){
        a.stage=goal=="P/GOOFBALL"?"全 7 量产与活宝传承":"全 7 量产与指定传承";
        a.priority=goal;
    }
    a.problem="实际可育房间 "+std::to_string(best.winners.size())+"，近亲风险按家谱记录";
    if(std::get<10>(best.score)>0){
        a.stage="两房互补冲刺";
        a.problem+="。两对亲本合计覆盖七项，单对最多覆盖 "+std::to_string(reachable)+" 项";
    }
    a.mainParts=compareParts(g.at(a.pair.a),g.at(a.pair.b),{});
    a.backupParts=a.backup.a?compareParts(g.at(a.backup.a),g.at(a.backup.b),{}):PartFit{};
    return true;
}
