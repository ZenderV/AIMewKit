// Included from delivery.hpp. Every input edge has already passed the
// per-cat checks. This is a snapshot of competition, never a send queue.
struct Allocation {
    std::array<std::vector<Id>,6> picks;
    std::map<Id,int> assigned;
    int shared=0;
    bool assignedTo(Offer o)const{
        auto it=assigned.find(o.cat);
        return it!=assigned.end()&&it->second==o.npc;
    }
};
inline Allocation allocateOffers(const std::vector<Offer>& edges,const World& w,int limit){
    Allocation plan;
    if(edges.empty()||limit<=0)return plan;
    std::map<Id,unsigned> mask;
    std::array<std::vector<Id>,6> pool;
    std::vector<int> order;
    for(auto o:edges){
        if(o.npc<0||o.npc>=6||!o.cat||!w.tasks[o.npc].ready())continue;
        unsigned bit=1u<<o.npc;
        if(mask[o.cat]&bit)continue;
        mask[o.cat]|=bit;
        auto& list=pool[o.npc];
        if(list.empty())order.push_back(o.npc);
        list.push_back(o.cat);
    }
    // Hall's condition for all subsets of six recipients with multiple
    // slots each. Slack equals distinct candidates minus slots requested.
    std::array<int,64> slack{};
    for(auto [id,bits]:mask){
        plan.shared+=(bits&(bits-1))!=0;
        for(int group=1;group<64;++group)if(group&bits)++slack[group];
    }
    std::array<int,6> demand{};
    auto request=[&](int i,int count){
        int take=std::min(limit,count);
        for(int group=1;group<64;++group)if(group&(1<<i))take=std::min(take,slack[group]);
        if(take<=0)return;
        for(int group=1;group<64;++group)if(group&(1<<i))slack[group]-=take;
        demand[i]+=take;limit-=take;
    };
    // Seek one distinct cat per active unlock in priority order, then fill
    // the gaps of those stages. Only spare capacity goes to max-level rewards.
    for(bool tail:{false,true}){
        for(auto i:order)if(maxStage(w.tasks[i])==tail)request(i,1);
        for(auto i:order)if(maxStage(w.tasks[i])==tail)
            request(i,w.tasks[i].goal-w.tasks[i].points-demand[i]);
    }
    for(auto i:order){
        for(auto id:pool[i]){
            if(!demand[i])break;
            if(plan.assigned.count(id))continue;
            auto bits=mask.at(id);
            // Removing this cat and the slot at i must leave every group
            // which does not contain i with enough candidates.
            bool safe=true;
            for(int group=1;group<64;++group)
                if(!(group&(1<<i))&&(group&bits)&&!slack[group]){safe=false;break;}
            if(!safe)continue;
            for(int group=1;group<64;++group)
                if(!(group&(1<<i))&&(group&bits))--slack[group];
            plan.picks[i].push_back(id);
            plan.assigned[id]=i;--demand[i];
        }
    }
    return plan;
}
