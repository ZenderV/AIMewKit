// Called after the native scanner has verified room totals, stock and actor IDs.
    auto& work=run.pf;
    try{
        if((!work.repairing()&&(!run.live.pinned||!today.safe||!today.pure))||!run.current(s)||
           !mkStudy.matches(s,slotName,profileMenu)||mkDate.paused())
            return stop("分房方案已变化，停止家具布置");
        auto path=pf::ledgerFile(MKSettings().parent_path(),slotName);
        auto actual=pf::index(next);
        const auto& history=mkStudy.record.history;
        auto labPath=path.parent_path()/("exploration-"+slotName+".txt");
        if(!work.started()){
            work.expected={slotName,pf::stageFor(s,world,mkStudy),s.game_day,int(world.rooms.size()),actual};
            auto old=pf::previous(path,work.expected);
            if(history.active){
                work.lab.load(labPath,work.expected);
                work.review=work.lab.due(history);
            }
            const bool changed=history.active&&work.lab.generation!=history.targets.generation;
            auto boxes=std::count_if(next.items.begin(),next.items.end(),pf::storedBox);
            if(!boxes&&!work.review&&!changed&&!work.expected.due(old)){
                run.furnished=true;
                return false;
            }
            work.added=work.expected.added(old);
            auto demand=pf::demand(s,profiles,world,today,mkStudy,next,work.added);
            work.input=demand.input;
            if(boxes){
                work.plan=pf::placeStorage(demand,next,s,world,run.live);
                work.ready=!work.plan.steps.empty();
                if(!work.ready)run.flow.skip("储藏柜缺少安全摆位，仍有"+std::to_string(boxes)+"件在抽屉");
            }
            if(!work.ready&&work.review){
                if(!history.explore)work.plan=pf::withdraw(demand,next,work.lab.owned.rows);
                else if(work.placements<12)work.plan=pf::placeOne(demand,next,world);
                if(!work.plan.steps.empty()){
                    if(!pf::safeAfter(actual,work.plan.finalRows,s,world,run.live))
                        return skipRest("进化家具调整会影响分房，保留现有布局");
                    work.ready=work.labPlan=true;
                }else{
                    work.lab.enabled=history.explore;
                    work.lab.reviewed=s.game_day;
                }
            }
            if(!work.ready){
                run.flow.planning(now);
                work.ticket=pf::worker.start(work.input);
                return true;
            }
        }
        if(!work.ready){
            if(!pf::same(actual,work.expected.rows))return stop("规划期间家具已变化，请重新布置");
            if(pf::worker.busy())return true;
            if(work.input!=pf::demand(s,profiles,world,today,mkStudy,next,work.added).input)
                return stop("规划期间房间或猫咪资料已变化，请重新布置");
            work.plan=pf::preflight(work.input,pf::worker.take(work.ticket),next,work.added);
            run.flow.planned();
            if(work.plan.mode=="skip"){
                for(auto& item:next.items)if(!item.room.empty()&&(item.flags&2))
                    return skipRest("房间内有稀有家具，保留原布局");
                return skipRest("家具布局无法核实");
            }
            if(!pf::safeAfter(actual,work.plan.finalRows,s,world,run.live))
                return skipRest("新布局无法满足已锁定的分房方案");
            work.ready=true;run.flow.progress(now);
            Log("MK_PF mode="+work.plan.mode+" before="+std::to_string(work.plan.before)+
                " upper="+std::to_string(work.plan.upper)+" after="+std::to_string(work.plan.after)+
                " steps="+std::to_string(work.plan.steps.size()));
        }
        if(run.checkFurniture){
            const auto& prev=f::job;
            auto outcome=f::reconcile(prev,next);
            if(outcome==f::Outcome::Conflict&&settling())return true;
            if(f::phase==f::Idle||prev.index>=prev.items.size()||
               prev.items[prev.index].id!=work.plan.steps.at(work.cursor).id)
                return stop("家具回执不匹配，已停止布置");
            auto action=f::resolve(outcome,f::error,run.retriedDecor);
            if(action==f::Action::Accept){
                run.moved.insert(prev.items[prev.index].record);
                work.accepted();run.retriedDecor=false;
                if(work.labPlan){
                    const auto id=prev.items[prev.index].id;
                    if(work.plan.mode=="explore"&&pf::ordinaryEvolution(actual.at(id)))
                        work.lab.owned.rows[id]=actual.at(id);
                    else work.lab.owned.rows.erase(id);
                    work.lab.save(labPath);
                }
                // A whole-house plan may span hundreds of UI ticks. Only a
                // verified move renews the idle timeout, never waiting/retry.
                run.flow.progress(now);
            }else if(action==f::Action::Retry)run.retriedDecor=true;
            else return stop("家具未按计划到位，剩余操作已取消，请检查房间和抽屉");
            run.checkFurniture=false;f::phase=f::Idle;
        }
        run.scanSince=0;
        if(!pf::same(actual,work.expected.rows))return stop("家具数量、品质或摆放已变化，已停止布置");
        if(work.complete()){
            if(work.repairing()){
                if(!pf::same(actual,work.plan.finalRows))return stop("收纳结果与预演不符，请检查家具");
                Log("MK_PF repair verified 已收起"+run.flow.blockers);
                run.flow.repaired=true;run.flow.stage=workflow::Stage::Breed;
                work={};run.live={};run.decorKey.clear();
                controller.updated=controller.stableSince=0;g_last_poll=0;
                return true; // fresh real-world decision, then normal pureF
            }
            if(!pf::same(actual,work.plan.finalRows)||!run.live.project(s,world,today))
                return stop("最终布局或房效未通过复核，已停止布置");
            if(work.labPlan||work.plan.mode=="storage"){
                if(work.plan.mode=="explore")++work.placements;
                work.cursor=0;work.ready=work.labPlan=false;work.plan={};
                controller.updated=controller.stableSince=0;g_last_poll=0;
                return true;
            }
            if(history.active){
                work.lab.generation=history.targets.generation;
                work.lab.save(labPath);
            }
            if(!same_day::write(path,work.expected.encode()))return stop("家具记录保存失败，请检查插件目录权限");
            run.furnished=true;
            return false;
        }
        work.prepare(next,s);
        if(work.plan.mode=="storage"&&pf::storedBox(next.items.at(next.index)))
            run.live.storageFood=world.food;
        f::error=0;f::job=std::move(next);run.checkFurniture=true;
        controller.updated=controller.stableSince=0;g_last_poll=0;
        f::phase=f::Queued;
        return true;
    }catch(const std::exception&){
        return stop("家具资料或规划未通过复核，请检查后重新布置");
    }catch(...){return stop("家具规划异常，已停止布置");}
