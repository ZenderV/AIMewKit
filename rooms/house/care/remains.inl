// Included inside the panel's anonymous namespace. This path never consumes
// the ordinary live-cat donation queue or changes the player's roster locks.
int mkRemainsDestination(const std::vector<roomcats::NpcChoice>& choices){
    bool enabled[9]={},seen[9]={};
    for(auto& c:choices){
        if(c.npc<0||c.npc>8||seen[c.npc]||c.transient)return -1;
        seen[c.npc]=true;
        enabled[c.npc]=c.enabled;
    }
    // The native action rechecks both death and this recipient again.
    // Another visible recipient must not veto an available Organ Grinder.
    if(enabled[7])return -1;
    if(enabled[6])return 6;
#ifdef MK_PLAYER
    // The native menu omits locked recipients. Refusal is not a locked NPC.
    if(seen[6])return -1;
#endif
    for(int n=0;n<6;++n)if(enabled[n])return -1;
    // 7 (Steven) has no donation action. 8 is the native discard entry.
    return enabled[8]?8:-1;
}

bool mkDeathProof(const mewkit::Genes& g,MKId id,MKId actual,MKId seed,
                  std::int64_t born,std::int64_t died,int day){
    return g.complete&&g.dead&&id&&actual==id&&seed&&seed!=UINT64_MAX&&g.seed==seed&&
           born>=-1000000&&born<=died&&died>=0&&died<=day;
}

bool mkCheckRemains(){
    auto& r=mkRemains;
    auto& s=g_snapshot;
    controller.stableSince=controller.updated=0;
    if(!s.valid||!s.in_house||s.suspended)return true;
    if(r.owner!=s.cat_database||r.slot!=slotName||r.day!=s.game_day){
        Log("MK_REMAINS scene changed id="+std::to_string(r.id));
        mkRemains={};controller.pause("遗体处理时场景发生变化，请核对");return true;
    }
    bool present=false;
    for(auto& c:s.cats)if(c.id==r.id&&c.active&&!c.record_only)present=true;
    if(!r.failed&&(!r.done||present)&&GetTickCount64()<r.deadline)return true;
    bool ok=r.done&&!r.failed&&!present;
    auto message=std::string("遗体 #")+std::to_string(r.id)+(ok?
        (r.npc==8?std::string(" 已遗弃"):std::string(" 已捐给 ")+(r.npc==6?"风琴师":mewkit::npcName(r.npc))):
        std::string(" 处理未确认，暂停托管，不自动重试"));
    Log("MK_REMAINS result day="+std::to_string(r.day)+" id="+std::to_string(r.id)+
        " npc="+std::to_string(r.npc)+" verified="+std::to_string(ok));
    mkJournal.add(r.day,message);
    mkRemains={};
    if(!ok)controller.pause(message);
    else {
#ifdef MK_PLAYER
#ifdef MK_PX_LIVE
        if(clickRun.mode){
            clickRun.flow.progress(GetTickCount64());clickRun.flow.stage=MKStage::Guests;
            ++clickRun.cleared;
        }
        g_last_poll=0;
#else
        ++clickRun.cleared;g_last_poll=0;
#endif
#endif
        controller.note=message;
    }
    return true;
}

bool mkClearRemains(ULONGLONG now){
#if !defined(MK_PANEL_TEST) || defined(MK_PLAYER)
    auto& s=g_snapshot;
    if(delivery.pending||mkRemains.id||!preferences.autoRooms||!preferences.autoRemains||
#ifdef MK_PLAYER
       !clickRun.current(s)||clickRun.mode!=PlayerClick::Arrange||!clickRun.cleaned||
       (mkLiveOnly()&&playerHouse.failed)||
#else
       !mewkit::same_day::valid(slotName)||
#endif
#ifndef MK_PANEL_TEST
       !mkDirector(s)||
#endif
       world.slot!=slotName)return false;
    for(auto& c:s.cats){
        // Locks protect living cats. Death and identity are rechecked before dispatch.
        if(!mewkit::home(c.location_key)||!c.active||c.record_only||
           !profiles.count(c.id)||!profiles.at(c.id).dead||!mewkit::findCat(s,c.id))continue;
#ifdef MK_PX_LIVE
        if(mewkit::px::unreadable(c,profiles))continue;
#endif
        auto& g=profiles.at(c.id);
        auto confirmed=[&](){
#ifdef MK_PANEL_TEST
            return mkDeathProof(g,c.id,c.id,g.seed,0,s.game_day,s.game_day);
#else
            auto image=reinterpret_cast<UINT_PTR>(GetModuleHandleW(nullptr));
            auto data=roomcats::FindCachedCatData(image,c.id);
            MKId id=0,seed=0;std::int64_t born=-1,died=-1;
            unsigned char dead=0;
            return data&&mkRead(data+0x7AC,dead)&&dead==1&&
                mkRead(data+0xC48,id)&&mkRead(data,seed)&&mkRead(data+0xC38,born)&&
                mkRead(data+0xC40,died)&&mkDeathProof(g,c.id,id,seed,born,died,s.game_day);
#endif
        };
        if(!confirmed()){
            controller.pause("遗体身份或死亡日期未确认，停止处理 #"+std::to_string(c.id));
            return true;
        }
        auto choices=roomcats::CatNpcChoices(s,c.id);
        auto npc=mkRemainsDestination(choices);
        std::string menu="MK_REMAINS menu day="+std::to_string(s.game_day)+" id="+std::to_string(c.id);
        for(auto& opt:choices)menu+=" "+std::to_string(opt.npc)+"="+
            (opt.enabled?"yes":opt.transient?"busy":"no")+"("+opt.reason+")";
        static std::string lastMenu;
        if(menu!=lastMenu){Log(menu);lastMenu=menu;}
        controller.stableSince=0;
        if(npc<0){
#ifdef MK_PLAYER
            if(std::none_of(choices.begin(),choices.end(),[](const auto& option){return option.transient;})){
                controller.pause("无法确认风琴师接收或丢弃条件，已保留遗体");return true;
            }
#endif
            controller.note="遗体 #"+std::to_string(c.id)+" 等待原生投送菜单可用";
            for(auto& opt:choices)if((opt.transient||opt.npc==8)&&!opt.reason.empty()){
                controller.note+=" · "+opt.reason;break;
            }
            return true;
        }
        // A rejected NPC operation must never turn into a discard retry.
        if(!confirmed()||mkRemainsDestination(roomcats::CatNpcChoices(s,c.id))!=npc||
           !roomcats::QueueCatAction(s,c.id,roomcats::CatActionKind::Donate,npc,"remains:"+std::to_string(g.seed))){
            controller.pause("遗体投送条件变化，未改为遗弃，请核对");return true;
        }
        mkRemains={s.cat_database,c.id,g.seed,s.game_day,npc,slotName,now+90000};
        controller.note="等待核实遗体处理 #"+std::to_string(c.id);
        Log("MK_REMAINS queue day="+std::to_string(s.game_day)+" id="+std::to_string(c.id)+
            " npc="+std::to_string(npc));
        return true;
    }
#endif
    return false;
}
