// Included inside the pinned host's native_actions.cpp anonymous namespace.
mewkit::Acceptance RemainsAcceptance(std::uintptr_t progress,std::uintptr_t data,int npc) noexcept {
    using A=mewkit::Acceptance;
    unsigned char unlocked=0;
    if(!ReadBytes(progress+0x48+npc*0x78+0x50,&unlocked,1)||unlocked>1)return A::Unknown;
    if(!unlocked)return A::Refused;
    __try {
        return g_accept_npc(reinterpret_cast<void*>(progress+0x48),npc,
                            reinterpret_cast<void*>(data))?A::Accepted:A::Refused;
    } __except(EXCEPTION_EXECUTE_HANDLER){return A::Unknown;}
}

bool VerifySurplusAction(const CatAction& a){
    auto progress=Progress(),data=FindCachedCatData(g_action_image,a.cat);
    std::uint64_t seed=0,id=0;
    unsigned char dead=1;
    if(!progress||!data||!g_accept_npc||
       !ReadBytes(data+0x7AC,&dead,1)||dead!=0||
       !ReadBytes(data,&seed,sizeof(seed))||!seed||seed==UINT64_MAX||
       a.marker!="surplus:"+std::to_string(seed)||
       !ReadBytes(data+0xC48,&id,sizeof(id))||!id||id!=a.cat)return false;
    if(a.npc>=0&&a.npc<6)return RemainsAcceptance(progress,data,a.npc)==mewkit::Acceptance::Accepted;
    return a.npc==8&&mewkit::remainsAllowed(8,[&](int npc){return RemainsAcceptance(progress,data,npc);});
}

bool VerifyRemainsAction(const CatAction& a){
    auto progress=Progress(),data=FindCachedCatData(g_action_image,a.cat);
    std::uint64_t seed=0,id=0;
    std::int64_t born=0,died=0;
    unsigned char dead=0;
    if(!progress||!data||!g_accept_npc||
       !ReadBytes(data+0x7AC,&dead,1)||dead!=1||
       !ReadBytes(data,&seed,sizeof(seed))||!seed||seed==UINT64_MAX||
       a.marker!="remains:"+std::to_string(seed)||
       !ReadBytes(data+0xC48,&id,sizeof(id))||!id||id!=a.cat||
       !ReadBytes(data+0xC38,&born,sizeof(born))||
       !ReadBytes(data+0xC40,&died,sizeof(died))||
       born < -1000000||born>died||died<0||died>a.game_day)return false;
#ifdef MK_PLAYER
    if(a.npc==8){
        unsigned char unlocked=1;
        if(!ReadBytes(progress+0x48+6*0x78+0x50,&unlocked,1)||unlocked!=0)return false;
    }
#endif
    return mewkit::remainsAllowed(a.npc,[&](int npc){return RemainsAcceptance(progress,data,npc);});
}
