// Included beside the sidebar's UiTick in the native game UI translation unit.
// Input is local to the game's buttons. No OS pointer or key injection.
// The SDK's node search treats +0x38 of every scene component as a UI
// root. Some NPCOffice components store unrelated data there. Resolve the
// actual exit from the owner instead. Beta 27388741 NPCOffice::init creates
// "exitbutton" at 28F926 and stores the Button at +0x90 at 28F94B.
static void* mkOfficeExit(void* scene,std::uintptr_t base,std::uintptr_t& office){
#ifndef MK_VERIFIED_OFFICE_EXIT
    return nullptr;
#else
    if(!scene||!base)return nullptr;
    auto addr=reinterpret_cast<std::uintptr_t>(scene);
    auto read=[](std::uintptr_t p,auto& value){return ReadBytes(p,&value,sizeof(value));};
    std::uintptr_t table=0;
    MewPodVectorPtr entries{};
    if(!read(addr+MEW_OFF_SCENE_COMPONENT_LISTS,table)||!table||!read(table,entries)||
       !entries.data||!entries.size||entries.size>entries.capacity||entries.size>1024)return nullptr;
    std::uintptr_t owner=0;
    for(std::uint32_t j=0;j<entries.size;++j){
        std::uintptr_t item=0;
        if(!read(reinterpret_cast<std::uintptr_t>(entries.data)+j*sizeof(void*),item))return nullptr;
        if(!item||!ComponentHasType(item,base,".?AVNPCOffice@glaiel@@"))continue;
        if(owner)return nullptr;
        owner=item;
    }
    std::uintptr_t button=0,manager=0;
    if(!owner||!read(owner+MEW_OFF_COMPONENT_MANAGER,manager)||manager!=addr||
       !read(owner+0x90,button)||!button||
       !MewUI_IsComponentInScene(scene,reinterpret_cast<void*>(button))||
       !ComponentHasType(button,base,".?AVButton@glaiel@@")||
       !read(button+MEW_OFF_COMPONENT_MANAGER,manager)||manager!=addr)return nullptr;
    office=owner;
    return reinterpret_cast<void*>(button);
#endif
}
#ifdef MK_VERIFIED_OFFICE_EXIT
// NPCOffice::init links its NPCDialogController to the same NPC. Only
// request the game's one-update advance input on text or a final autopass.
// Leave wait_for, purchases, cutscenes, rewards and sequence changes native.
static bool mkAdvanceLine(void* scene,std::uintptr_t base,std::uintptr_t office,int npc){
    using Ptr=std::uintptr_t;
    auto read=[](Ptr p,auto& v){return ReadBytes(p,&v,sizeof(v));};
    Ptr ctl=0,manager=0,seq=0,first=0,end=0;
    int who=-1,actor=-1,type=-1,index=-1;
    if(!office||!read(office+0x38,who)||who!=npc||!read(office+0x48,ctl)||!ctl||
       !ComponentHasType(ctl,base,".?AVNPCDialogController@glaiel@@")||
       !read(ctl+MEW_OFF_COMPONENT_MANAGER,manager)||manager!=reinterpret_cast<Ptr>(scene)||
       !MewUI_IsComponentInScene(scene,reinterpret_cast<void*>(ctl))||
       !read(ctl+0xf0,actor)||actor!=npc||!read(ctl+0xc8,seq)||!seq||
       !read(seq+0xa8,type)||!read(ctl+0xf4,index)||index<0||index>=4096)return false;
    Ptr piece=seq;
    if(type==3||type==4){
        if(!read(seq+0x38,first)||!read(seq+0x40,end)||!first||end<=first||
           (end-first)%0xb0||(end-first)/0xb0<=Ptr(index))return false;
        piece=first+Ptr(index)*0xb0;
    }else if(index!=0)return false;
    std::string tag;
    unsigned char pending=0;
    using namespace mewkit::overnight;
    if(!ReadNarrowString(piece+0x88,tag))return false;
    // Beta 912615 -> 912658 completes autopass without a choice. Only
    // reveal terminal text. Never pulse through a following wait_for_cancel.
    const bool finalText=tag=="dialog_and_autopass"&&first&&end-piece==0xb0;
    if(tag!="dialog"&&!finalText){
        if(tag=="choice"||tag=="purchase"||tag=="purchase_item"||tag=="wait_for_cancel")run.block=Block::Choice;
        else if(tag=="delay"||tag=="dialog_and_autopass"||tag=="set_state"||
                tag=="lock_controls"||tag=="unlock_controls")run.block=Block::None;
        else run.block=Block::Script;
        return false;
    }
    run.block=Block::None;
    if(!read(ctl+0x60,pending)||pending)return false;
    // Beta 90EE92 / 90EEA9 sets and clears this byte each update.
    // 912546 reveals text, 912660 advances after the textbox is open.
    *reinterpret_cast<volatile unsigned char*>(ctl+0x60)=1;
    return true;
}
#endif
bool mkNightTick(void* house){
    using namespace mewkit::overnight;
    auto step=run.step.load();
    const bool fast=run.fast();
    if(run.held||(fast&&(GetAsyncKeyState(VK_ESCAPE)&0x8000)))return false;
    const int npc=run.rewardNpc.load();
    if(step==Step::House&&npc>=0&&mewkit::lab::staged&&!mewkit::lab::fault){
        static RewardExit gate;
        static ULONGLONG sample=0;
        auto tick=GetTickCount64();
        if(tick<sample)return false;
        sample=tick+(fast?80:300);
        auto id=run.quickReward.load();
        auto* menu=MewUI_GetSceneByName("NPCOffice");
        if(!menu||!MewUI_IsSceneReadyForUITick(menu)){
            run.block=Block::None;
            gate.observe(id,0,false,false,tick);
            return false;
        }
        if(MewUI_GetSceneByName("MainMenu")||MewUI_GetSceneByName("SaveSelection")||
           MewUI_GetSceneByName("Interstitial")||!run.observeRewardOffice(npc,tick))return false;
        static ULONGLONG notice=0;
        if(tick>=notice){
            notice=tick+30000;
            g_api.Log(kOwner,"MK_REWARD_WAIT day=%d npc=%d scene=NPCOffice",run.day.load(),npc);
        }
        if(!id||(!fast&&npc!=2)||run.quickReward!=id)return false;
        auto base=g_api.GetGameBase();
        std::uintptr_t office=0;
        auto* btn=mkOfficeExit(menu,base,office);
        auto state=btn?MewUI_GetButtonState(btn):MEW_BUTTON_STATE_INVALID;
        static int prior=-2;
        static ULONGLONG traceAt=0;
        if(int(state)!=prior||tick>=traceAt){
            prior=int(state);traceAt=tick+15000;
            g_api.Log(kOwner,"MK_REWARD_UI day=%d npc=%d scene=NPCOffice owner_checked=%d exit=%d",
                run.day.load(),run.rewardNpc.load(),int(btn!=nullptr),int(state));
        }
        if(run.rewardNpc!=npc||run.expired(tick,true))return false;
        auto can=reinterpret_cast<MewFnButtonCanActivate>(base+MEW_RVA_BUTTON_CAN_ACTIVATE);
        bool ready=btn&&state==MEW_BUTTON_STATE_IDLE&&
            !(GetAsyncKeyState(VK_LBUTTON)&0x8000)&&!(GetAsyncKeyState(VK_RBUTTON)&0x8000)&&
            !(GetAsyncKeyState(VK_ESCAPE)&0x8000)&&!MewUI_GetSceneByName("Interstitial")&&
            !MewUI_GetSceneByName("MainMenu")&&!MewUI_GetSceneByName("SaveSelection")&&can(btn,-1,0);
        bool leave=gate.observe(id,reinterpret_cast<std::uintptr_t>(btn),
                         state==MEW_BUTTON_STATE_DISABLED,ready,tick,fast?320:1200);
        if(run.step!=Step::House||run.quickReward!=id||run.rewardNpc!=npc||mewkit::lab::fault)return false;
#ifdef MK_VERIFIED_OFFICE_EXIT
        if(fast){
            if(state!=MEW_BUTTON_STATE_DISABLED)run.block=Block::None;
            int who=-1;
            if(!office||!ReadBytes(office+0x38,&who,sizeof(who))||who!=npc)return false;
            if(!leave&&state==MEW_BUTTON_STATE_DISABLED&&
               !(GetAsyncKeyState(VK_LBUTTON)&0x8000)&&!(GetAsyncKeyState(VK_RBUTTON)&0x8000)&&
               mkAdvanceLine(menu,base,office,npc)){
                ++run.speech;
                g_api.Log(kOwner,"MK_TURBO dialog day=%d npc=%d",run.day.load(),npc);
                return true;
            }
        }
#endif
        if(!leave)return false;
        g_api.Log(kOwner,fast?"MK_TURBO exit day=%d npc=%d cat=%llu":"MK_REWARD_EXIT day=%d npc=%d cat=%llu",run.day.load(),npc,(unsigned long long)id);
        reinterpret_cast<MewFnButtonActivate>(base+MEW_RVA_BUTTON_ACTIVATE)(btn,1);
        return true;
    }
    if(step!=Step::Request&&step!=Step::Events){run.block=Block::None;return false;}
    const auto now=GetTickCount64();
    static ULONGLONG next=0,trace=0;
    if(now<next)return false;
    next=now+(fast?50:240);
    if(!mewkit::lab::staged||mewkit::lab::fault||run.expired(now)||MewUI_GetSceneByName("SaveSelection")||
       MewUI_GetSceneByName("MainMenu")||MewUI_GetSceneByName("TitleScreen")){
        run.step=Step::Stopped;
        g_api.Log(kOwner,"MK_AUTO stopped at day %d (timeout or menu)",run.day.load());
        return false;
    }
    if(HasPendingCatAction()||HasPendingCatMove()||NewbornBatchActive()){
        run.block=Block::Busy;return false;
    }
    bool end=step==Step::Request;
    void* events=MewUI_GetSceneByName("Interstitial");
    void* scene=end?house:events;
    if(end&&(events||!mewkit::lab::matched||reinterpret_cast<std::uintptr_t>(house)!=run.house))return false;
    if(!scene||!MewUI_IsSceneReadyForUITick(scene)){run.block=Block::None;return false;}
    const char* key=end?"EndDay_Sign":"ok";
    void* buttons[2]{};
    auto count=MewUI_FindButtonsByRole(scene,key,buttons,2);
    if(!count&&!end)buttons[0]=MewUI_FindButtonByNodeName(scene,key);
    void* button=buttons[0];
    auto state=button?MewUI_GetButtonState(button):MEW_BUTTON_STATE_INVALID;
    auto base=g_api.GetGameBase();
    auto can=reinterpret_cast<MewFnButtonCanActivate>(base+MEW_RVA_BUTTON_CAN_ACTIVATE);
    if(fast&&!end){
        // Require the exact OK component and reject competing scene buttons.
        MewPodVectorPtr list{};
        std::uintptr_t table=0;
        bool other=false,seen=false;
        bool valid=ReadBytes(reinterpret_cast<std::uintptr_t>(scene)+MEW_OFF_SCENE_COMPONENT_LISTS,&table,sizeof(table))&&table&&
            ReadBytes(table,&list,sizeof(list))&&list.data&&list.size&&list.size<=list.capacity&&list.size<=1024;
        for(unsigned i=0;valid&&i<list.size;++i){
            std::uintptr_t item=0;
            valid=ReadBytes(reinterpret_cast<std::uintptr_t>(list.data)+i*sizeof(void*),&item,sizeof(item));
            if(!valid||!item||!ComponentHasType(item,base,".?AVButton@glaiel@@"))continue;
            auto ptr=reinterpret_cast<void*>(item);
            if(ptr==button)seen=true;
            else other=true;
        }
        auto why=settlementBlock(count,button!=nullptr,other,valid&&seen);
        run.block=why;
        if(why!=Block::None){
            if(now>=trace){
                trace=now+4000;
                g_api.Log(kOwner,"MK_TURBO wait day=%d page=%d reason=%s",run.day.load(),run.events.load(),blockName(why));
            }
            return false;
        }
    }
    bool ready=count<=1&&button&&MewUI_IsComponentInScene(scene,button)&&
        (state==MEW_BUTTON_STATE_IDLE||state==MEW_BUTTON_STATE_HOVERED)&&can(button,-1,0);
    if(fast)run.block=ready?Block::None:Block::Busy;
    if(!ready){
        if(now>=trace){
            trace=now+4000;
            g_api.Log(kOwner,"MK_AUTO wait %s count=%u state=%d",key,count,int(state));
        }
        return false;
    }
    if(end){
        if(!run.submit(reinterpret_cast<std::uintptr_t>(scene),now))return false;
    }else{
        if(run.step!=Step::Events)return false;
        if(++run.events>160){run.step=Step::Stopped;return false;}
    }
    // Button::activate still applies its own mode, cooldown and interaction gates.
    next=now+(fast?(end?180:160):(end?1350:850));
    g_api.Log(kOwner,"MK_AUTO native %s day=%d page=%d",key,run.day.load(),run.events.load());
    reinterpret_cast<MewFnButtonActivate>(base+MEW_RVA_BUTTON_ACTIVATE)(button,1);
    return true;
}
