#pragma once
#include "pf_model.hpp"
namespace puref {
inline Tier combine(Tier x,Tier y) {
    for(int i=0;i<3;i++) x[i]=max({0.,x[i],y[i]});
    return x;
}
template<class Rate> Tier firstAt(Rate rate,Tier goals) {
    for(auto& v:goals) {
        int i=0;
        while(i<=300 && rate(i)<v-1e-12) ++i;
        require(i<=300,"tier out of range");
        v=i;
    }
    return goals;
}
inline double comfort(double a,double b,double target) {
    const double q=target/min(a,b);
    return max(0.,std::ceil(10*(max(target/(a*b),q*q)-1)-1e-10));
}
inline Tier health(const Room& room,double available) {
    if(!room.live) return {};
    auto net=firstAt([](double i){return std::ceil(20+15*std::tanh((18+.5*i-20)/15));},
                     room.main?Tier{20,21,23}:Tier{19,20,21});
    if(room.older) net=combine(net,firstAt([](double i){return std::tanh(.1*i);},{.25,.5,.75}));
    Tier plus=room.sick && available>=11 ? Tier{11,15,20} : room.injured?Tier{1,5,10}:Tier{};
    for(auto& v:plus) v-=room.negativeHealth;
    return combine(net,plus);
}
inline Tier conflict(const Room& room) {
    Tier result{};
    for(auto [w,rival]:room.conflicts) {
        double useful=max(0.,std::ceil(10*w-1e-10));
        if(rival) useful=min(3.,useful);
        result=combine(result,{0,min(useful,max(0.,std::ceil(10*(w-.1)-1e-10))),useful});
    }
    return result;
}
inline Tier stimulation(int gaps,int missing,bool transfer,bool defect,double kinship) {
    auto high=[](double s){ return (100+s)/(200+s); };
    Tier t{};
    if(gaps) t=firstAt(high,missing?Tier{.50,.51,.53}:Tier{.51,.53,.55});
    if(transfer) t=combine(t,firstAt([&](double s){return high(s)*54/55;},{.50,.525,.55}));
    if(defect) t=combine(t,firstAt([&](double s){
        double b=2*kinship-.01*s;
        return (1+max(-b,0.))/(2+std::abs(b));
    },{.50,.525,.55}));
    return t;
}
inline Problem targets(const Home& home) {
    Problem p(home.size());
    vector<Tier> levels(home.size());
    vector<double> fixed(home.size()),reserve(home.size()),assigned(home.size());
    Effect supply{};
    auto account=[&](const Item& item,int count,int room) {
        if(!item.mobile()) return;
        for(int k=0;k<4;k++) {
            supply[k]+=count*max(0.,item.value[k]);
            if(room>=0) fixed[home.key(room,k)]-=item.value[k];
        }
    };
    for(int i=0;i<int(home.catalog.size());i++) account(home.catalog[i],home.stock[i],-1);
    for(int r=0;r<home.count();++r) {
        auto& room=home.rooms[r];
        for(int k=0;k<4;k++) p.now[home.key(r,k)]+=room.value[k];
        for(auto piece:room.pieces) if(!piece.pinned) account(home.catalog[piece.id],1,r);
    }
    for(int i=0;i<home.size();i++) fixed[i]+=p.now[i];
    vector<int> priority(home.count(),home.count()+1);
    int production=0;
    for(int r=0;r<home.count();++r) {
        const auto& room=home.rooms[r];
        const auto& x=room.a; const auto& y=room.b;
        int c=home.key(r,C),s=c+1,h=c+2;
        double fixedPenalty=room.negativeHealth;
        for(auto piece:room.pieces) {
            const auto& item=home.catalog[piece.id];
            if(home.movable(piece)) fixedPenalty+=min(0.,item.value[H]);
        }
        levels[h]=health(room,fixed[h]+fixedPenalty+supply[H]);
        Tier safety=conflict(room);
        double crowd=max(0,room.count-4);
        if(room.live) for(int i=0;i<3;++i) levels[c][i]=safety[i]+crowd;
        if(room.rank<0 || min(x.weight,y.weight)<=0) continue;
        priority[r]=room.rank;
        int gaps=0,missing=0;
        for(int i=0;i<7;++i) {
            int best=max(x.stats[i],y.stats[i]);
            missing+=best<7;
            gaps+=best==7 && x.stats[i]!=y.stats[i];
        }
        production+=room.kinship<=.1 && !missing && !gaps;
        bool single=home.stage=="single" && ((x.head==759)!=(y.head==759));
        levels[s]=stimulation(gaps,missing,room.combined?room.transfer:single && (!x.kind||!y.kind),x.defect||y.defect,room.kinship);
        Tier rates=missing?Tier{.25,.35,.50}:gaps?Tier{.40,.60,.75}:Tier{.50,.75,.90};
        double last=0;
        for(int i=0;i<3;i++) {
            double target=comfort(x.weight,y.weight,rates[i]);
            if(target+crowd<=fixed[c]+supply[C]) last=target;
            levels[c][i]=crowd+max(last,safety[i]);
        }
        if(room.main || (room.combined?room.sole:single && home.carriers==1)) {
            reserve[c]=min(room.value[C],comfort(x.weight,y.weight,1)+crowd);
            reserve[s]=min(room.value[S],levels[s][1]);
            reserve[h]=min(room.value[H],levels[h][1]);
        }
    }
    levels[home.key(0,A)]=home.stage=="grow"?Tier{1,5,10}:
        home.stage=="seven" || production==1?Tier{5,20,40}:production==0?Tier{20,40,60}:Tier{};
    // Reserve existing effects only after evaluating every room against the same inventory.
    for(int r=0;r<home.count();r++) if(priority[r]<=home.count()) {
        auto& z=home.rooms[r];
        if(!z.main && !(z.combined?z.sole:home.stage=="single" && home.carriers==1 && (z.a.head==759||z.b.head==759))) continue;
        for(int k=0;k<3;k++) {
            int i=home.key(r,k);
            double add=max(0.,reserve[i]-fixed[i]);
            require(add<=supply[k]+eps,"reservation exceeds stock");
            fixed[i]+=add; supply[k]=max(0.,supply[k]-add);
            for(double& v:levels[i]) v=max(v,reserve[i]);
        }
    }
    for(int k=0;k<4;k++) {
        vector<int> keys;
        for(int r=0;r<(k==A?1:home.count());r++) {
            int i=home.key(r,k);
            if(levels[i]==Tier{}) continue;
            keys.push_back(i);
            assigned[i]=min(fixed[i],levels[i][2]);
        }
        auto byRank=keys;
        if(k!=A) std::stable_sort(byRank.begin(),byRank.end(),[&](int a,int b){return priority[a/3]<priority[b/3];});
        double left=supply[k];
        for(int i:byRank) {
            double v=min(left,max(0.,levels[i][0]-assigned[i]));
            assigned[i]+=v; left-=v;
        }
        for(int tier:{1,2}) while(left>0) {
            double before=left;
            for(int i:keys) if(assigned[i]<levels[i][tier]) {
                double v=min({1.,left,levels[i][tier]-assigned[i]});
                assigned[i]+=v; left-=v;
            }
            if(left==before) break;
        }
        for(int i:keys) {
            double offset=min(0.,p.now[i]);
            if(assigned[i]>offset) {
                p.need[i]=assigned[i]-offset;
                p.basic[i]=min(p.need[i],levels[i][0]-offset);
                p.now[i]-=offset; p.order.push_back(i);
            }
        }
    }
    if(home.lab>=0) {
        int i=home.key(home.lab,E);
        p.now[i]=home.rooms[home.lab].value[E];
        double available=p.now[i];
        for(int j=0;j<int(home.catalog.size());++j) available+=home.stock[j]*home.catalog[j].value[E];
        p.basic[i]=p.need[i]=min(50.,available);
        p.order.push_back(i);
    }
    p.total=sum(p.need)+sum(p.basic);
    return p;
}
}
