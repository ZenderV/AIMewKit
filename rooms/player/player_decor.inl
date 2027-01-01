#ifdef MK_PLAYER
// Recompute only after cleanup and admission, before resident moves or live donation.
bool mkArrangeFurniture(ULONGLONG now){
#ifdef MK_PANEL_TEST
    return false;
#else
    using namespace mewkit;
    namespace f=mewkit::furniture;
    auto& run=clickRun;
    if(!run.guestsDone||run.furnished||(!preferences.furnish&&!run.initialize)||run.approved||run.waiting)return false;
    auto& s=g_snapshot;
    auto stop=[&](const std::string& why){
        Log("MK_FURN stop "+why+" code="+std::to_string(f::error));
        controller.pause(why);return true;
    };
    auto skipRest=[&](const std::string& why){
        if(run.initialize)return stop(why);
        Log("MK_FURN skip remaining "+why);
#ifdef MK_PX_LIVE
        run.flow.skip(why);
#endif
        run.furnished=run.omitDecor=true;run.search={};run.scanSince=0;
        controller.updated=controller.stableSince=0;g_last_poll=0;
        return true;
    };
    auto settling=[&](){
        if(!run.scanSince)run.scanSince=now;
        return now-run.scanSince<2500;
    };
    if(run.checkFurniture&&f::busy())return true;
    MKDecorReader reader;
    bool collecting=false;
#ifdef MK_PF_LIVE
    collecting=run.initialize&&run.live.pinned&&(!run.pf.ready||run.pf.lifting());
#endif
    auto scan=decor::read(s,world,reader,collecting);
    if(!scan.valid||!scan.stock.valid||scan.waste){
        if(settling())return true;
#ifdef MK_PF_LIVE
        if(scan.layoutMismatch&&!run.checkFurniture&&!run.pf.started()){
            if(!run.live.pinned)return stop("家具摆位与原版网格不符，无法自动收纳。请手动检查房间后再布置");
            return skipRest("家具摆位与原版网格不符，已保留原布局。请检查扩房或家具 Mod");
        }
        if(!run.live.pinned)return stop("无法核实妨碍繁育的家具，请检查房间和抽屉");
        if(run.pf.started())return stop("家具清单或位置有变化，已停止布置，请核对房间和抽屉");
#endif
        if(!run.checkFurniture)return skipRest("房间家具或抽屉暂不可读");
        Log("MK_FURN scan valid="+std::to_string(scan.valid)+" drawer="+std::to_string(scan.stock.valid));
        if(run.initialize)return stop("收纳回执未核实，请检查房间和抽屉后重试");
        return stop("家具或抽屉状态未能核实。可在锁猫面板关闭自动摆家具后重试");
    }
    f::Job next;
    next.owner=s.cat_database;next.scene=s.scene;next.generation=s.generation;next.day=s.game_day;next.menu=profileMenu;
    Id table=0,list=0,data=0;
    if(!mkRead(s.scene+0x20,table)||!table||!mkRead(table+0x3ec0,list)||!list||
       !mkRead(list+16,data)||!data||!mkRead(data,next.drawer)||!next.drawer)return stop("家具抽屉已变化，请重试");
    auto grid=[&](const std::string& name)->Id{
        for(auto& l:s.locations)if(l.key==name)return l.component;
        return 0;
    };
    std::map<Id,size_t> index;
    for(auto pool:{&scan.pieces,&scan.stock.pieces})for(auto& p:*pool){
        f::Item i;
        if(!p.record||!mkRead(p.record,i.id)||!i.id||!index.emplace(i.id,next.items.size()).second||
           !mkRead(p.record+0x28,i.flags)||bool(i.flags&2)!=p.rare)return stop("家具编号或品质无法核对");
        i.key=p.key;i.record=p.record;i.actor=p.actor;i.x=p.x;i.y=p.y;
        if(!p.room.empty()){
            if(!p.actor||!(i.grid=grid(p.room)))return stop("家具房间已变化，请重试");
            i.room=p.room.substr(5);
        }
        next.items.push_back(i);
    }
#ifdef MK_PF_LIVE
    if(!run.live.pinned){
        try{
            auto& work=run.pf;
            auto key=px::householdKey(mkStudy,s,profiles,world,preferences);
            if(!work.started()){
                work.plan=pf::repair(s,profiles,world,mkStudy,preferences,next,run.flow.blockers);
                if(work.plan.steps.empty())return false;
                run.decorKey=key;
                work.expected.rows=pf::index(next);
                work.ready=true;
                run.flow.planned();
                Log("MK_PF repair 警告 · 家具妨碍繁育，正在收起"+run.flow.blockers);
            }else if(!work.repairing()||key!=run.decorKey)return stop("收纳期间家园已变化，请重新布置");
        }catch(const std::exception& e){
            Log(std::string("MK_PF repair failed ")+e.what());
            return stop("无法安全收纳影响繁育的家具，请检查摆放和支撑");
        }
    }
#include "player_pf_apply.inl"
#else
    if(run.checkFurniture){
        const auto& prev=f::job;
        auto outcome=f::reconcile(prev,next);
        const int code=f::error;
        if(outcome==f::Outcome::Conflict){
            if(settling())return true;
            return stop("家具清单或位置有变化，已停止布置，请核对房间和抽屉");
        }
        const auto& pick=prev.items[prev.index];
        auto note="id="+std::to_string(pick.id)+" "+pick.key+" code="+std::to_string(code);
        if(f::phase==f::Idle||code==1)return stop("已离开原家园，本次布置已取消");
        if(code==9||code==11)return stop("游戏处理家具时发生异常，已停止布置");
        auto action=f::resolve(outcome,code,run.retriedDecor);
        if(action==f::Action::Accept){
            run.moved.insert(pick.record);
            Log("MK_FURN verified "+note+" xy="+std::to_string(prev.x)+","+std::to_string(prev.y));
        }else if(action!=f::Action::Stop){
            run.checkFurniture=false;f::phase=f::Idle;run.scanSince=0;
            if(action==f::Action::SkipRest)return skipRest(note);
            if(action==f::Action::Retry){
                run.retriedDecor=true;
                Log("MK_FURN retry "+note);
                controller.updated=controller.stableSince=0;g_last_poll=0;
                return true;
            }
            run.skipped.insert(pick.record);
            Log("MK_FURN skip "+note);
        }else{
            if(settling())return true;
            return stop("家具未到目标位置，已停止布置，请核对房间和抽屉");
        }
        run.retriedDecor=false;
        run.checkFurniture=false;f::phase=f::Idle;
    }
    run.scanSince=0;
    auto& search=run.search;
    if(!search.ready){
        auto a=today;a.decorSource=DecorSource::All;
        if(!search.begin(scan,s,world,a,profiles,3,true))return skipRest("房间用途暂不可用");
        search.fixed=run.moved;search.fixed.insert(run.skipped.begin(),run.skipped.end());
        run.decorKey=mkFingerprint();
        Log("MK_FURN plan placed="+std::to_string(scan.pieces.size())+" drawer="+std::to_string(scan.stock.pieces.size())+
            " main="+a.nursery+" side="+a.secondary);
    }else if(run.decorKey!=mkFingerprint())return stop("分房条件已变化，请重新布置");
    if(search.items.size()!=next.items.size())return stop("家具清单已变化，请重试");
    for(size_t k=0;k<next.items.size();++k){
        auto& i=next.items[k];auto& p=search.items[k];
        if(i.record!=p.record||i.actor!=p.actor||i.key!=p.key||i.x!=p.x||i.y!=p.y||
           p.rare!=bool(i.flags&2)||i.grid!=grid(p.room))return stop("家具清单已变化，请重试");
    }
    search.advance(3400);
    if(search.running())return true;
    if(!search.ready)return stop("家具位置无法复核，请重试");
    if(search.plan.empty()){
        run.furnished=true;search={};
        Log("MK_FURN complete moved="+std::to_string(run.moved.size()));
        return false;
    }
    auto h=search.plan.front();
    if(!h.to.empty()){
        if(!(next.grid=grid(h.to)))return stop("目标房间不可用");
        next.room=h.to.substr(5);
        int x=0,y=0;
        if(!scan.layout.fit(h.item,h.to,x,y,&next.cells)||x!=h.x||y!=h.y)return skipRest("落点已变化");
    }
    next.index=h.index;next.x=h.x;next.y=h.y;
    const auto& i=next.items.at(h.index);
    Log("MK_FURN queue id="+std::to_string(i.id)+" "+i.key+" "+i.room+" -> "+next.room+
        " xy="+std::to_string(h.x)+","+std::to_string(h.y));
    f::error=0;f::job=std::move(next);run.checkFurniture=true;search={};
    controller.updated=controller.stableSince=0;g_last_poll=0;
    f::phase=f::Queued;
    return true;
#endif
#endif
}
#endif
