#pragma once
#include "equipment.hpp"
namespace mewkit {
struct Encounter {
    const char* key;
    int chapter;
    const char *area,*bosses;
    int emphasis;
    const char* reasons;
};
inline constexpr Encounter encounters[]={
#include "routes.inl"
};
inline const Encounter* route(int chapter){
    if(chapter>0)for(auto& e:encounters)if(chapter==e.chapter)return &e;
    return nullptr;
}
inline const Encounter* defenseRoute(const std::string& boss){
    if(!boss.empty())for(auto& e:encounters)if(!e.chapter&&boss==e.key)return &e;
    return nullptr;
}
inline int matchupBonus(int mask,int emphasis){
    int matched=mask&emphasis;
    return 3*(bool(matched&1)+bool(matched&2)+bool(matched&4)+bool(matched&8));
}
struct SkillData {const char* owner;int mask;};
struct CombatData {int mask=0;std::string specialty;};
inline CombatData abilityProfile(const Cat& c,const Genes& g,const Armory* gear=nullptr){
    static const std::map<std::string,SkillData> skills={
#include "combat_skills.inl"
    };
    struct ClassInfo {const char* key;const char* label;std::array<int,3> stats;};
    static const ClassInfo roles[]={
#include "roles.inl"
    };
    CombatData info;
    std::map<std::string,int> classes;
    for(auto& [key,level]:g.skills){
        auto skill=skills.find(key);if(skill==skills.end())continue;
        info.mask|=skill->second.mask;++classes[skill->second.owner];
    }
    if(c.details.collar=="Jester"){info.specialty="小丑";return info;}
    if(!c.details.collar.empty()&&c.details.collar!="None"&&c.details.collar!="Colorless"){
        for(auto& role:roles)if(c.details.collar==role.key){info.specialty=role.label;return info;}
        info.specialty="项圈待核实";return info;
    }
    int best=-1000000,ties=0;
    for(auto& role:roles){
        if(gear&&(!gear->classes||!gear->unlocked.count(role.key)))continue;
        int score=classes[role.key]*3;
        for(auto idx:role.stats)score+=c.details.real[idx];
        if(score>best){best=score;info.specialty=role.label;ties=1;}
        else if(score==best)++ties;
    }
    if(ties>1)info.specialty="多职业";
    if(!ties)info.specialty="待核实";
    return info;
}
inline std::string coverage(int mask){
    std::string text;
    const char* names[]={"回复","控制","防护","远程","近战"};
    for(int i=0;i<5;++i)if(mask&(1<<i)){if(!text.empty())text+=" / ";text+=names[i];}
    return text.empty()?"没有识别出直接效果":text;
}
inline int coverageBonus(int mask){
    return ((mask&1)?5:0)+((mask&2)?4:0)+((mask&4)?3:0)+((mask&8)?3:0)+((mask&16)?2:0);
}
struct Formation {
    std::array<Id,4> ids{};
    int power=0,mask=0,size=0;
    bool valid=false;
    int emphasis=0;
    int score()const{return power+coverageBonus(mask)+matchupBonus(mask,emphasis);}
    bool betterThan(const Formation& b)const{
        if(!b.valid||size!=b.size)return !b.valid||size>b.size;
        if((mask^b.mask)&32)return mask&32;
        if(score()!=b.score())return score()>b.score();
        if(power!=b.power)return power>b.power;
        return ids<b.ids;
    }
};
// Exact selection under the displayed additive score and five capped coverage bonuses.
// The caller prefilters native eligibility and reservations and supplies fixed slots.
template<class RosterMap>
Formation selectTeam(const std::vector<const Cat*>& choices,const std::vector<Id>& fixed,const RosterMap& verdicts,
                     const std::map<Id,int>& homeTraits={},const std::set<Id>& excluded={},int emphasis=0){
    Formation start;start.emphasis=emphasis;
    if(fixed.size()>4)return start;
    start.valid=true;
    std::set<Id> seen;
    for(auto id:fixed){
        if(!seen.insert(id).second||!verdicts.count(id))return {};
        auto& v=verdicts.at(id);
        start.ids[start.size++]=id;start.power+=v.power;start.mask|=v.combat.mask;
    }
    if(!homeTraits.empty()){
        // At most four animals leave. Only stats with 1..4 eligible sources
        // and no other carrier at home contribute bits to the state.
        int required=0;
        for(auto& [id,traits]:homeTraits)required|=traits;
        std::map<int,Formation> states;
        auto remember=[](auto& table,int home,const Formation& f){
            auto& keep=table[(home<<9)|(f.size<<6)|f.mask];
            if(f.betterThan(keep))keep=f;
        };
        remember(states,0,start);
        for(auto c:choices){
            if(!seen.insert(c->id).second)continue;
            auto& v=verdicts.at(c->id);
            const int traits=homeTraits.count(c->id)?homeTraits.at(c->id):0;
            std::map<int,Formation> next;
            for(auto& [key,prev]:states){
                int stayed=key>>9;
                remember(next,stayed|traits,prev);
                if(prev.size>=4||v.reserve||excluded.count(c->id))continue;
                auto take=prev;take.ids[take.size++]=c->id;
                take.power+=v.power;take.mask|=v.combat.mask;
                remember(next,stayed,take);
            }
            states.swap(next);
        }
        Formation best;
        for(auto& [key,f]:states)if((key>>9)==required&&f.betterThan(best))best=f;
        return best;
    }
    Formation dp[5][64]{};
    dp[start.size][start.mask]=start;
    Formation best=start;
    for(auto c:choices){
        if(!seen.insert(c->id).second)continue;
        auto& v=verdicts.at(c->id);
        if(v.reserve||excluded.count(c->id))continue;
        for(int n=3;n>=start.size;--n)for(auto& prev:dp[n]){
            if(!prev.valid)continue;
            auto next=prev;next.ids[next.size++]=c->id;next.power+=v.power;next.mask|=v.combat.mask;
            auto& keep=dp[n+1][next.mask];
            if(next.betterThan(keep))keep=next;
            if(next.betterThan(best))best=next;
        }
    }
    return best;
}
}
