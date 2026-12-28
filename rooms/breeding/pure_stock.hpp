#pragma once
// Shared by Pure's second stage and the offline V1 forecast. Individual
// inbreeding describes the cat already born. Pair kinship predicts the kitten.
namespace pure_stock {
constexpr double preferred=.10;
inline bool healthyFull(int sevens,double f,bool healthy){
    return sevens==7&&healthy&&f>=0&&f<=preferred;
}
inline bool successor(int sevens,double f,bool healthy){
    return sevens>=5&&healthy&&f>=0&&f<=preferred;
}
// A pair with seven covered loci may still have very few fixed loci.
// Reserve productive low-kinship crosses before using an ordinary founder.
inline bool viable(int cover,double kin,int carriers){
    return cover==7&&carriers>0&&kin>=0&&kin<=preferred;
}
inline double relayPair(int cover,int fixed,double kin,int carriers,bool bridge,
                        bool deficit,int line){
    if(!viable(cover,kin,carriers))return 0;
    double score=12+2*fixed+(fixed==7?18:0)+(carriers==2?5:0);
    if(line<2&&fixed>=5)score+=10;
    if(line==2&&deficit&&bridge)score+=13;
    return score;
}
#ifdef MK_PURE_PRODUCTION
struct RoomRisk {
    int pairs=0,low=0,high=0,severe=0;
    double exposure=0;
    void add(double f,bool viablePair){
        ++pairs;low+=viablePair;
        if(!(f>=0&&f<=1))f=1;
        if(f>preferred){++high;exposure+=f;}
        severe+=f>.25;
    }
    bool preserves(const RoomRisk& prior)const{
        return pairs>=prior.pairs&&low>=prior.low&&high<=prior.high&&severe<=prior.severe&&
               exposure<=prior.exposure+1e-10;
    }
};
// Kinship of a kitten from each of two different litters. A missing link
// is not a founder. Callers must also rule out shared parents.
inline double nextCross(double ac,double ad,double bc,double bd){
    for(double f:{ac,ad,bc,bd})if(!(f>=0&&f<=1))return -1;
    return (ac+ad+bc+bd)*.25;
}
// Exact test for a matching of size two on the potential parents. Any edge
// missing the first edge is sufficient. Otherwise two different outside
// partners on opposite endpoints suffice, even if the first edge is unused.
struct TwoPairs {
    int a=-1,b=-1,otherA=-1,otherB=-1;
    bool ready=false;
    void add(int i,int j){
        if(i==j||ready)return;
        if(a<0){a=i;b=j;return;}
        if(i!=a&&i!=b&&j!=a&&j!=b){ready=true;return;}
        if((i==a&&j==b)||(i==b&&j==a))return;
        int x=i==a||i==b?i:j;
        int y=x==i?j:i;
        int& same=x==a?otherA:otherB;
        int opposite=x==a?otherB:otherA;
        if(same==-1)same=y;
        else if(same!=y)same=-2;
        ready=opposite!=-1&&(same==-2||opposite==-2||same!=opposite);
    }
};
// Keep at least one room focused on high fixed coverage during backcross.
// With few fixed loci, even perfect coverage can produce very few full kittens.
inline double production(int cover,int fixed,double kin,int line,bool founder){
    if(cover!=7||kin<0||kin>preferred)return 0;
    double bonus=(line==0?12:line==1?6:2)*fixed;
    if(fixed>=5)bonus+=15;
    if(line<2&&founder&&fixed<4)bonus*=.25;
    return bonus;
}
#endif
struct Nursery {
    int qualified=0,breeders=0,visitors=0;
    static constexpr int freshScore=19,crossScore=14,kinCost=160,bridgeScore=10,fullScore=5,lowScore=8;
    bool needsBlood()const{return qualified<2;}
    bool admit(bool replaced,int sevens)const{
        return sevens==7||(!replaced&&visitors<2&&(needsBlood()||sevens>=5));
    }
    // Ordinary external founders share one planned pair. Unique carriers,
    // locks and other mandatory residents retain their separate protections.
    bool trial(bool replaced,int sevens)const{
        return sevens==7||(!breeders&&admit(replaced,sevens));
    }
    double pair(int cover,int fixed,double kin,bool fresh,bool twoCrosses)const{
        double v=.5*fixed-kinCost*std::max(0.,kin-.05);
        if(cover!=7)return v;
        if(kin>=0&&kin<.05)v+=8+1.5*fixed+(fixed>=4?lowScore:0);
        else if(kin>=0&&kin<=preferred)v+=4+.75*fixed;
        if(fixed==7)v+=fullScore;
        if(twoCrosses&&kin>=0&&kin<.05)v+=crossScore;
        if(fresh&&needsBlood()&&kin>=0&&kin<.05)v+=freshScore;
        return v;
    }
    static double reserve(int sevens,bool outcross,bool healthy,bool carrier){
        if(sevens==7)return (healthy?fullScore:0)+(carrier?3:0);
        if(outcross&&sevens>=5&&healthy)return bridgeScore;
        return 0;
    }
};
}
