// Included inside rapidLayout for opening pairs.
// The existing edge filters, room order, seats and all subsequent actions stay in force.
auto earlyRank=[&](const Edge& e,const Capacity& room,double original,const std::vector<int>& chosen){
    auto opportunity=[](const Edge& edge,const Capacity& r){
        // In a two-adult room both can initiate. This is an estimate before spares
        // are seated, not a prediction of the final room draw or kitten retention.
        const double t=edge.p.attempts(r.net());
        return t*(2-t)*edge.p.litter;
    };
    const double births=opportunity(e,room);
    if(e.f>=0 && e.f<=pure_stock::preferred && e.p.cover==7){
        // The default catalog has no maternal, paternal or best-stat modifiers.
        // Affected parents lower the health proxy. Do not reject useful carriers.
        int illness=0,defects=0;
        for(auto i:{e.i,e.j}){
            illness+=g.at(ids[i]).slots>0;
            defects+=cats[i].defects;
        }
        const double health=.98*std::pow(.85,illness)*std::pow(.5,defects);
        const double yield=births*perfectChance(e.p,room.sum.stim)*health;
        // Give viable direct crosses priority. Near-zero chances should not
        // permanently displace productive intermediate crosses.
        if(yield>0)return std::max(original,82.+6.*std::log(yield));
    }
    if(chosen.empty() || births<=0)return original;
    // B: retain the first pair. Only rank disjoint, still available partners
    // for another room. Future grandchildren need all seven and low kinship.
    const auto& m=edges[chosen.front()];
    if((masks[e.i]|masks[e.j]|masks[m.i]|masks[m.j])!=127)return original;
    auto phi=[&](int x,int y){return kin.estimate(ids[x],ids[y]);};
    const std::array<double,4> links={phi(m.i,e.i),phi(m.i,e.j),phi(m.j,e.i),phi(m.j,e.j)};
    if(*std::min_element(links.begin(),links.end())<0)return original;
    const double f=std::accumulate(links.begin(),links.end(),0.)*.25;
    if(f<0 || f>pure_stock::preferred)return original;
    const auto& lead=caps[at[m.i]];
    auto pick=[](double stim){
        const double b=stim/100.;
        return (1.+std::max(0.,b))/(2.+std::abs(b));
    };
    auto locus=[&](const Edge& p,int bit,double favor){
        int left=!!(masks[p.i]&bit),right=!!(masks[p.j]&bit);
        return left==right?double(left):favor;
    };
    const double first=pick(lead.sum.stim),side=pick(room.sum.stim);
    double next=1.;
    for(int bit=1;bit<128;bit*=2){
        double x=locus(m,bit,first),y=locus(e,bit,side);
        next*=x*y+first*(x*(1.-y)+y*(1.-x));
    }
    // Discount rare litters. Keep the score bounded so that a distant
    // hypothetical cross never overrides a strong direct A opportunity.
    next*=std::min(1.,births)*std::min(1.,opportunity(m,lead));
    return original+std::min(24.,8.*std::log1p(400.*next));
};
