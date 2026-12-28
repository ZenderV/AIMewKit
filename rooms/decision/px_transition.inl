// Edges already passed the native adult and mate gates.
// Keep all existing seats, dispatch filters, main pair ranking and room checks.
std::vector<int> anchors;
if(transition){
    for(int x=0;x<int(ids.size());++x){
        if(ids[x]==previewVisitor||!pure_stock::healthyFull(sevens[x],cats[x].f,cats[x].healthy))continue;
        auto cat=*findCat(s,ids[x]);
        if(cat.details.age<2)cat.details.age=2;
        if(eligible(cat,g.at(ids[x])))anchors.push_back(x);
    }
}
auto canBridge=[&](const Edge& e,int x){
    if(e.i==x||e.j==x)return false;
    double a=kin.estimate(ids[x],ids[e.i]),b=kin.estimate(ids[x],ids[e.j]);
    return a>=0&&b>=0&&a+b<=2*pure_stock::preferred;
};
auto directCross=[](const Edge& e){
    return e.p.cover==7&&e.f>=0&&e.f<=pure_stock::preferred;
};
// D only opens an otherwise closed ordinary founder seat. Do not disturb
// the usual visitor policy while blood is already in demand.
bool reopen=(transition)&&cross&&!stock.needsBlood()&&!anchors.empty();
if(reopen){
    for(int x:anchors)for(int y:anchors)if(x<y&&(cats[x].age<2||cats[y].age<2)){
        const double f=kin.estimate(ids[x],ids[y]);
        auto u=*findCat(s,ids[x]),v=*findCat(s,ids[y]);
        u.details.age=std::max(2,int(u.details.age));v.details.age=std::max(2,int(v.details.age));
        const auto& gx=g.at(ids[x]);const auto& gy=g.at(ids[y]);
        if(f>=0&&f<=pure_stock::preferred&&matchesPair(u,gx,v,gy)&&
           mateWeight(u,gx,v,gy)>0&&mateWeight(v,gy,u,gx)>0)reopen=false;
    }
    for(const auto& e:edges){
        if(!reopen)break;
        if(!directCross(e)||e.p.fixed<4||external(e.i)||external(e.j))continue;
        if(e.p.attempts(0)*e.p.litter<.10)continue;
        for(int x:anchors)if(canBridge(e,x)){reopen=false;break;}
    }
}
auto transitionGuest=[&](const Edge& e){
    if(!reopen||stock.breeders||stock.visitors>=2||!directCross(e))return false;
    if(external(e.i)==external(e.j))return false;
    int newcomer=external(e.i)?e.i:e.j;
    if(cats[newcomer].replaced||sevens[newcomer]>=5)return false;
    for(int x:anchors)if(canBridge(e,x))return true;
    return false;
};
// C uses two-adult acceptance, the AB health proxy and exact default-catalog
// seven inheritance. Reward a reachable, retained mate over repeated volume.
auto partnerGain=[&](const Edge& e,const Capacity& r,const std::vector<int>& assigned){
    if(!directCross(e))return 0.;
    int count=0;
    for(int x:anchors){
        // Already seated parents, kittens, or a small protected quality stock.
        if(assigned[x]<0&&cats[x].age>=2&&anchors.size()>2)continue;
        if(canBridge(e,x))++count;
    }
    if(!count)return 0.;
    const double t=e.p.attempts(r.net());
    double expected=t*(2-t)*e.p.litter*perfectChance(e.p,r.sum.stim)*.98;
    for(int x:{e.i,e.j}){
        if(g.at(ids[x]).slots>0)expected*=.85;
        expected*=std::pow(.5,cats[x].defects);
    }
    return 10.*std::log1p(240.*expected*(1.-std::pow(.5,count)));
};
