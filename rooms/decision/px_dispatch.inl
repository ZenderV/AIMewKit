// Dispatch and protect the last young carrier from this exact retained roster.
            std::vector<px_crew::Row> rows(ids.size());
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
                if(decision.multi){
                    unsigned left=0;
                    for(auto id:keep)if(!away.count(id))left|=decision.multi->mask.at(id);
                    if(left!=decision.multi->all)return false;
                }
                return departures(s,w,a,away).conflict.empty();
            };
            if(inherited){
                // Protect a real compatible pair if one survives the cull. Prefer parents already protected.
                int best=-1,chosen=-1;
                for(int k=0;k<int(edges.size());++k){
                    auto& e=edges[k];int i=e.i,j=e.j;
                    if(e.f<0||e.f>.10||!cats[i].clean||!cats[j].clean||!keep.count(ids[i])||!keep.count(ids[j]))continue;
                    int v=10*(rows[i].parent+rows[j].parent)+carries[i]+carries[j];
                    if(v>best){best=v;chosen=k;}
                }
                if(chosen>=0)rows[edges[chosen].i].parent=rows[edges[chosen].j].parent=true;
                for(int i=0;i<int(rows.size());++i)if(keep.count(ids[i])){
                    auto& stats=findCat(s,ids[i])->details.genetic;
                    rows[i].score=std::accumulate(stats.begin(),stats.end(),0)+carries[i]-2*(cats[i].defects+g.at(ids[i]).slots);
                }
            }

            if(decision.multi)for(int i=0;i<int(rows.size());++i)if(keep.count(ids[i]))
                rows[i].score+=decision.multi->fighter.at(ids[i]);
            auto crew=px_crew::select(rows,a.purePairs,tracking&&w.transmittedParts.count(watchedPart),
                                        cfg.pureParty,safe,decision.inherited);
            if(decision.multi&&decision.multi->advanced&&cfg.pureParty>1){
                // Keep incomplete sets of fighters until enough can leave together.
                // If a full alternate crew cannot go, use the already safe plan.
                int target=0;
                for(int i:crew.team)target+=decision.multi->fighter.at(ids[i])>0;
                if(target&&target<cfg.pureParty){
                    auto alternate=rows;
                    for(int i=0;i<int(rows.size());++i)if(keep.count(ids[i])&&decision.multi->fighter.at(ids[i])>0)
                        alternate[i].ready=false;
                    auto other=px_crew::select(alternate,a.purePairs,tracking&&w.transmittedParts.count(watchedPart),
                                              cfg.pureParty,safe,decision.inherited);
                    if(int(other.team.size())==cfg.pureParty){crew=other;rows=alternate;}
                }
            }
            // Intervene only against the baseline's complete, already safe expedition.
            decision.audit.guarded.clear();
            if(tracking&&cross&&(decision.members||watchedPart==px::twin)&&!crew.team.empty()){
                auto youngSource=[&](int i){
                    if(!rows[i].carrier||g.at(ids[i]).aging)return false;
                    if(rows[i].adult)return rows[i].fertile;
                    auto grown=*findCat(s,ids[i]);
                    grown.details.age=2; // A kitten counts as a successor, never as a fighter.
                    return eligible(grown,g.at(ids[i]));
                };
                // Keep the lowest-ranked departing young source, if it is the last one.
                int save=-1;
                for(int i:crew.team)if(youngSource(i))save=i;
                if(save>=0){
                    bool youngLeft=false,agingLeft=false;
                    for(int i=0;i<int(rows.size());++i)if(rows[i].carrier&&
                        std::find(crew.team.begin(),crew.team.end(),i)==crew.team.end()){
                        youngLeft|=youngSource(i);
                        agingLeft|=rows[i].fertile&&bool(g.at(ids[i]).aging);
                    }
                    if(!youngLeft&&agingLeft){
                        decision.audit.guarded.push_back(ids[save]);
                        for(int i:crew.team)decision.audit.guarded.push_back(ids[i]);
                        rows[save].ready=false;
                        crew=px_crew::select(rows,a.purePairs,w.transmittedParts.count(watchedPart),
                                              cfg.pureParty,safe,decision.inherited);
                    }
                }
            }

            // First failing gate per resident. Non-retained rows are never candidates.
            for(int i=0;i<int(rows.size());++i){
                auto& r=rows[i];
                int reason=!keep.count(ids[i])?0:!r.adult?1:r.parent?2:!r.ready?3:
                    px_crew::blocked(r,crew.stable,tracking&&w.transmittedParts.count(watchedPart),a.purePairs,crew.before,decision.inherited)?
                    (r.graduate()?4:5):6;
                ++decision.audit.counts[reason];
                if(reason==6 && r.full&&r.healthy)++decision.audit.counts[7];
                if(r.extra)++decision.audit.counts[8];
                if(r.parent && r.full&&r.healthy)++decision.audit.counts[9];
            }
            decision.audit.counts[10]=crew.before.clean;decision.audit.counts[11]=a.purePairs;
            a.pureStable=crew.stable;a.pureClean=crew.after.clean;
            for(int i:crew.team){
                a.team.push_back(ids[i]);
                if(rows[i].graduate())a.pureFighters.push_back(ids[i]);
            }
