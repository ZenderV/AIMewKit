// Select primary and secondary parents in room order.
    auto external=[&](int i){return cross&&cats[i].stray&&cats[i].age>=2&&sevens[i]<7&&!carries[i];};
    auto admit=[&](int i){return !external(i)||((!relay||viableMate[i])&&stock.admit(cats[i].replaced,sevens[i]));};
    auto trial=[&](int i){return !external(i)||((!relay||viableMate[i])&&stock.trial(cats[i].replaced,sevens[i]));};
#include "px_transition.inl"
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
    if(inherited)budget=std::min({w.food,seats.total-seats.branches-returnCount(s,w),std::max(budget,seats.base()+3)});
    if(decision.multi&&decision.multi->advanced)
        budget=std::min({budget+std::min(3,cfg.pureExtra),seats.total-seats.branches-returnCount(s,w),w.food});
    if(decision.multi&&decision.multi->advanced){
        int free=std::max(2,seats.branches*2+1);
        budget=std::min(budget,std::max(2*seats.branches,seats.total-returnCount(s,w)-free));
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
#include "px_opening.inl"
    std::vector<int> winners;
    for(int k:order){
        if(k==sample||base[k].tenRoom==2)continue;
        if(kept+2>budget)break;
        int pick=-1;double best=-1e99;
        bool rescuing=false;
        for(int j=0;j<int(edges.size());++j){
            const auto& e=edges[j];
            if(at[e.i]>=0||at[e.j]>=0)continue;
            int count=carries[e.i]+carries[e.j];
            if(decision.multi&&base[k].tenRoom==1&&(decision.multi->fragile.at(ids[e.i])||decision.multi->fragile.at(ids[e.j])))continue;
            bool incomingPath=!winners.empty()&&transitionGuest(e);
            if(!(sole&&count)&&!incomingPath&&(!trial(e.i)||!trial(e.j)||(external(e.i)&&external(e.j))))continue;
            if(tracking&&!part.seated&&!count&&kept+2==budget)continue;
            auto r=caps[k];
            if(at[e.i]<0)r.adjust(effects[e.i],1);
            if(at[e.j]<0)r.adjust(effects[e.j],1);
            if(r.sum.suppress>.99||roomPlaces(r,false)<r.count+(cfg.comfortMax?0:1))continue;
            double score=branch_policy::purePair(e.p,r,e.f,g.at(e.p.a),g.at(e.p.b),
                cats[e.i],cats[e.j],cross,kept,budget,cleanSeats,stock);
            if(inherited && !sole && relay && e.f>=0 && e.f<=.10 && e.p.cover==7){
                bool outside=external(e.i)||external(e.j);
                bool crossKid=cats[e.i].outcross||cats[e.j].outcross;
                if(inherited&&outside)score+=30;
                if(inherited&&crossKid&&e.p.fixed>=4)score+=18;
                if(inherited&&e.p.fixed>=5&&!winners.empty()){
                    // Compare predicted litter kinship with every prior winner.
                    int compatible=0;
                    for(int prev:winners){
                        auto& v=edges[prev];if(v.f>.10||v.p.fixed<5)continue;
                        double sum=0;
                        for(int m:{v.i,v.j})for(int n:{e.i,e.j}){
                            double f=kin.estimate(ids[m],ids[n]);sum+=f>=0?f:1;
                        }
                        compatible+=sum<=.40;
                    }
                    if(compatible)score+=22+6*compatible;
                }
            }

            if(inherited && !winners.empty() && !sole && e.f<=.1 && e.p.cover==7){
                auto& lead=edges[winners.front()];
                double sum=0;
                for(int u:{lead.i,lead.j})for(int v:{e.i,e.j}){
                    auto f=kin.estimate(ids[u],ids[v]);sum+=f<0?1.:f;
                }
                if(sum<=.4)score+=(e.p.fixed>=6?55.:e.p.fixed>=4?26.:10.);
            }
            if(inherited && !sole){
                // Avoid wasting productive rooms on weakly compatible parents.
                score+=13*std::log(.02+std::min(1.0,e.p.attempts(r.net())*e.p.litter));
                if(count==2 && e.p.fixed==7)score+=15;
                if(count==0 && tracking)score-=12;
            }
            if(inherited && e.f>=0 && e.f<=.10 && cats[e.i].clean && cats[e.j].clean)
                score+=(winners.empty()?140.:28.);
            if(inherited && !sole && e.p.fixed==7)
                score+=(e.f<=.1?24:4)+5*count;
            if(tracking){
                bool perfect=(carries[e.i]&&sevens[e.i]==7)||(carries[e.j]&&sevens[e.j]==7);
                score+=part.bonus(count,perfect);
                if(e.p.cover==7&&count)score+=.9*e.p.fixed;
                score-=42*e.f;
                if(!cleanSeats&&(cats[e.i].clean||cats[e.j].clean))score+=8;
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
            if(opening)score=earlyRank(e,r,score,winners);
            if(incomingPath)score+=pure_stock::Nursery::freshScore;
            if(transition&&!winners.empty())score+=partnerGain(e,r,at);
            // A sole source may have only a few nights left. Other
            // rooms and multi-carrier families retain normal scoring.
            bool rescue=e.f<1 && ((sole&&count==1)||earlyRescue==e.i||earlyRescue==e.j);
            if(rescue){
                score=branch_policy::rescuePair(e.p,r,e.f,g.at(e.p.a),g.at(e.p.b),watchedPart);
                if(decision.agingSource)score+=55*e.p.attempts(r.net())*e.p.litter+23*e.f;
            }
            if(decision.multi&&decision.multi->advanced&&!rescue){
                score*=.22;
                auto& policy=*decision.multi;
                bool fresh=external(e.i)||external(e.j);
                unsigned mi=policy.mask.at(ids[e.i]),mj=policy.mask.at(ids[e.j]);
                auto bits=[](unsigned m){int n=0;for(;m;m&=m-1)++n;return n;};
                int ni=bits(mi),nj=bits(mj);
                bool low=e.f>=0&&e.f<=.10;
                if(winners.size()==2&&fresh&&low&&e.p.cover==7)
                    score+=950+30*(ni+nj)+27*e.p.fixed;
                if(winners.size()>=3&&low&&e.p.cover==7)
                    score+=820+15*e.p.fixed+10*(ni+nj);
                if(low&&(mi|mj)==policy.all&&e.p.fixed>=5)score+=190;
                if(winners.size()==1&&low&&(ni+nj)>=8)
                    score+=330;
                if(low&&e.p.cover==7){
                    // Predict the pedigree of a future child without sampling it.
                    int best=0;
                    for(int x=0;x<int(ids.size());++x){
                        if(x==e.i||x==e.j||!cats[x].healthy||cats[x].age>=30)continue;
                        double u=kin.estimate(ids[x],ids[e.i]),v=kin.estimate(ids[x],ids[e.j]);
                        if(u<0||v<0||u+v>.20)continue;
                        int score=bits(policy.mask.at(ids[x]))+sevens[x]-7;
                        best=std::max(best,score);
                    }
                    if(best>=4&&ni+nj>=best)
                        score+=8*best+9*(ni+nj);
                    if(!winners.empty()){
                        auto& p=edges[winners[0]];
                        double sum=0;
                        for(int x:{p.i,p.j})for(int y:{e.i,e.j}){
                            double f=kin.estimate(ids[x],ids[y]);sum+=f>=0?f:1.;
                        }
                        if(sum<=.40&&p.f<=.1&&ni+nj>=6)score+=120+8*(ni+nj);
                    }
                }
            }
            if(decision.bonus&&!rescue)score+=decision.bonus(e.p.a,e.p.b,e.f,e.p.attempts(r.net())*e.p.litter,r.sum.stim);
            if(rescue>rescuing||(rescue==rescuing&&score>best)){
                best=score;pick=j;rescuing=rescue;
            }
        }
        if(pick<0)continue;
        if(rescuing)rescueRoom=k;
        auto& e=edges[pick];stock.breeders+=external(e.i)||external(e.j);
        if(at[e.i]<0)seat(e.i,k,true);
        if(at[e.j]<0)seat(e.j,k,true);
        winners.push_back(pick);
    }
