#pragma once
#include "breeding.hpp"

namespace mewkit {
// Exact beta birth_defect tags. The slot number alone is not a tag
// (eyes/702, for example, is not in this set).
inline int birthDefects(const Genes& g,bool partsOnly=false){
    static const std::set<std::string> keys={
        // passive_pools.gon birth_defects. Tourettes occurs twice in
        // the draw pool, but a carrier still only has a single key.
        "D/Autism","D/Tourettes","D/Narcolepsy","D/Albinism","D/Diabetes","D/Dyslexia",
        "D/Dwarfism","D/PrimordialDwarf","D/WobblyCat","D/GlassBones","D/Anemia",
        "D/SpinaBifida","D/WilliamsSyndrome","D/SavantSyndrome","D/Tachysensia",
        "D/DownsSyndrome","D/Depression","D/OCD","D/Bipolar","D/Schizophrenia","D/ADHD",
        "M/body/700","M/body/701","M/body/702","M/body/703","M/body/704",
        "M/ears/-2","M/ears/700","M/ears/701","M/ears/702","M/ears/703","M/ears/704",
        "M/eyebrows/-2","M/eyebrows/700","M/eyebrows/701","M/eyebrows/702",
        "M/eyes/-2","M/eyes/700","M/eyes/701","M/eyes/704","M/eyes/705","M/eyes/706",
        "M/head/700","M/head/701","M/head/702","M/head/703","M/head/704","M/head/705","M/head/706",
        "M/legs/700","M/legs/701","M/legs/702","M/legs/703","M/legs/704","M/legs/705","M/legs/706","M/legs/707",
        "M/mouth/-2","M/mouth/700","M/mouth/701","M/mouth/703","M/mouth/704",
        "M/tail/-2","M/tail/700","M/tail/701","M/tail/703","M/tail/704",
        "M/texture/700","M/texture/701","M/texture/702","M/texture/703","M/texture/704","M/texture/705","M/texture/706"
    };
    int n=0;
    for(auto& key:g.keys)if(!partsOnly||key.rfind("M/",0)==0)n+=keys.count(key);
    return n;
}
// Each category is a conservative bucket, not an assertion about native
// slot exclusivity. Left/right sides within a limb pair stay grouped.
struct PartValue {
    const char* key;
    int group;
    std::array<int,7> delta;
    int shield,divine;
    bool partial;
    int protection()const{return (shield+1)/2+divine*2;}
    int value()const{
        int n=protection()+delta[2]+delta[4];
        for(int x:delta)n+=x;
        return n;
    }
};
inline constexpr PartValue partTable[]={
#include "part_values.inl"
};
inline const PartValue* partOf(const std::string& k){
    if(k.rfind("M/",0)!=0)return nullptr;
    auto end=std::end(partTable);
    auto it=std::lower_bound(std::begin(partTable),end,k,[](auto& record,const auto& key){return record.key<key;});
    return it!=end&&it->key==k?it:nullptr;
}
inline bool sameParts(const Genes& source,const Genes& copy){
    for(auto& k:source.keys)if(k.rfind("M/",0)==0){
        auto slots=source.limb(k);
        if(!copy.has(k)||(copy.limb(k)&slots)!=slots)return false;
    }
    return true;
}
// Only split the leg category when each distinct ID in the comparison
// has an unambiguous front/rear position. Never double count one ID.
inline bool splitLegs(const Genes& a,const Genes& b){
    auto clear=[](const Genes& x,const Genes& y){
        for(auto& key:x.keys)if(key.rfind("M/legs/",0)==0&&
            (!x.limb(key)||x.limb(key)==3||(y.has(key)&&x.limb(key)!=y.limb(key))))return false;
        return true;
    };
    return clear(a,b)&&clear(b,a);
}
inline int extraProtection(const Genes& g){
    std::array<int,10> best{};
    bool split=splitLegs(g,g);
    for(auto& key:g.keys)if(auto p=partOf(key))
    {
        int i=split&&g.limb(key)==2?9:p->group;
        best[i]=std::max(best[i],p->protection());
    }
    int sum=0;for(int x:best)sum+=x;
    return sum;
}
struct PartFit {
    int goals=0,score=0,common=0,competing=0,unrated=0,groups=0,goalConflicts=0;
};
// Compare distinct parent options in each group. Count a shared mutation
// only once. No extra weight for inheriting both sides of one category.
inline PartFit compareParts(const Genes& a,const Genes& b,const std::set<std::string>& goals){
    PartFit fit;
    std::array<int,10> count{},sum{},watched{};
    bool split=splitLegs(a,b);
    auto add=[&](const std::string& key){
        if(key=="P/SKILLSHARE")return;
        bool wanted=goals.count(key);
        if(key.rfind("M/",0)!=0){fit.goals+=wanted;return;}
        auto p=partOf(key);
        if(!p){++fit.unrated;return;}
        int i=split&&(a.limb(key)|b.limb(key))==2?9:p->group;
        if(!count[i]++)++fit.groups;
        else if(count[i]==2)++fit.competing;
        if(wanted&&!watched[i]++)++fit.goals;
        sum[i]+=p->value();
        fit.unrated+=p->partial;
    };
    for(auto& key:a.keys){
        add(key);
        if(key.rfind("M/",0)==0&&b.has(key))++fit.common;
    }
    for(auto& key:b.keys)if(!a.has(key))add(key);
    for(size_t i=0;i<count.size();++i)if(count[i]){
        fit.score+=100*sum[i]/count[i];
        fit.goalConflicts+=watched[i]&&count[i]>1;
    }
    return fit;
}
}
