#pragma once
#include "pure_stock.hpp"
// Index-based policy shared by the native planner and offline forecast.
// Input rows are the retained census. Only dispatchable rows may leave.
namespace px_crew {
struct Row {
    bool ready=false,parent=false,carrier=false,full=false,healthy=false;
    bool adult=false,fertile=false,branch=false,extra=false;
    double f=-1;
    int mask=0,score=0;
    bool graduate()const{return carrier&&full&&healthy&&adult;}
};
struct Pool {
    int clean=0,sources=0,branches=0,full=0,coverage=0,quality=0;
    void add(const Row& c,double maxF=pure_stock::preferred){
        bool good=c.full&&c.healthy&&c.f>=0&&c.f<=maxF;
        clean+=good&&c.carrier&&c.adult;
        sources+=c.carrier&&c.fertile;
        branches+=c.branch&&c.fertile;
        full+=c.full;quality+=good;coverage|=c.mask;
    }
    bool protects(const Pool& p)const{
        return clean>=std::min(2,p.clean)&&sources>=std::min(2,p.sources)&&
            branches>=std::min(1,p.branches)&&full>=std::min(1,p.full)&&
            quality>=std::min(2,p.quality)&&coverage==p.coverage;
    }
};
struct Selection {
    std::vector<int> team;
    int graduates=0,standins=0;
    bool stable=false;
    Pool before,after;
};
inline bool blocked(const Row& c,bool stable,bool inherited,int pairs,const Pool& pool,bool succession){
    if(!c.carrier)return false;
    if(succession)return !inherited||pairs<1||pool.sources<2;
    return c.graduate()?!stable:(!inherited||pairs<1||pool.sources<2);
}
template<class Check>
Selection select(const std::vector<Row>& rows,int pairs,bool inherited,int party,Check safe,bool succession,double maxF=pure_stock::preferred){
    Selection out;
    for(auto& c:rows)out.before.add(c,maxF);
    out.after=out.before;
    out.stable=inherited&&pairs>=2&&out.before.clean>=2&&out.before.sources>=2;
    std::vector<int> order;
    for(int i=0;i<int(rows.size());++i){
        auto& c=rows[i];
        if(!c.ready||c.parent)continue;
        if(blocked(c,out.stable,inherited,pairs,out.before,succession))continue;
        order.push_back(i);
    }
    auto rank=[](const Row& c){
        // F is a tie-breaker for graduates, never a substitute for combat quality.
        return std::make_tuple(c.graduate()?2:c.carrier?0:1,c.graduate()||c.extra,
                               c.score,c.graduate()?c.f:-1.);
    };
    // The score-first ordering persists even when the last carrier has died.
    std::stable_sort(order.begin(),order.end(),[&](int a,int b){if(succession&&rows[a].score!=rows[b].score)return rows[a].score>rows[b].score;
        return rank(rows[a])>rank(rows[b]);});
    std::vector<bool> away(rows.size());
    for(int i:order){
        if(int(out.team.size())>=std::clamp(party,1,4))break;
        away[i]=true;
        Pool left;
        for(int j=0;j<int(rows.size());++j)if(!away[j])left.add(rows[j],maxF);
        out.team.push_back(i);
        if(!left.protects(out.before)||!safe(out.team)){
            away[i]=false;out.team.pop_back();continue;
        }
        out.after=left;
        out.graduates+=rows[i].graduate();
        out.standins+=rows[i].carrier&&!rows[i].graduate();
    }
    return out;
}
inline auto reserveScore(bool graduate,int faults,int sum,int sevens,int age){
    return std::make_tuple(graduate,-faults,sum,sevens,-age);
}
}
