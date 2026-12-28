inline const std::map<std::string,std::string>& activeUpgrades(){
    static const std::map<std::string,std::string> table={
#include "active_upgrades.inl"
    };
    return table;
}
inline const char* upgradedActive(const std::string& key){
    static const auto reverse=[](){
        std::map<std::string,std::string> out;
        for(auto& [plus,base]:activeUpgrades())out.emplace(base,plus);
        return out;
    }();
    auto it=reverse.find(key);
    return it==reverse.end()?nullptr:it->second.c_str();
}
inline bool complementarySkills(const std::string& a,const std::string& b){
    return a.size()>2&&b.size()>2&&a!="P/SKILLSHARE"&&b!="P/SKILLSHARE"&&
        ((a.rfind("A/",0)==0&&b.rfind("P/",0)==0)||(a.rfind("P/",0)==0&&b.rfind("A/",0)==0));
}
inline bool graduateGoal(const Options& cfg,const std::set<std::string>& goals){
    auto& key=cfg.focus;
    if(!goals.count(key)||key=="P/SKILLSHARE"||key.size()<3||
       (key.rfind("A/",0)!=0&&key.rfind("P/",0)!=0))return false;
    return cfg.mateSkill.empty()||(goals.count(cfg.mateSkill)&&complementarySkills(key,cfg.mateSkill));
}
inline std::string alternateFor(const Options& cfg){
    const auto& active=cfg.focus.rfind("A/",0)==0?cfg.focus:cfg.mateSkill;
    if(active.rfind("A/",0)!=0)return {};
    if(auto plus=upgradedActive(active))return plus;
    auto i=activeUpgrades().find(active);
    return i==activeUpgrades().end()?std::string():i->second;
}
inline bool canAlternate(const Options& cfg,const std::set<std::string>& goals){
    return !cfg.alternateActive.empty()&&graduateGoal(cfg,goals)&&goals.count(cfg.alternateActive)&&
        cfg.alternateActive==alternateFor(cfg);
}
inline double perfectChance(const Pair&p,double stimulation){
    if(p.cover!=7)return 0.;
    const double b=stimulation/100.;
    return std::pow((1.+std::max(b,0.))/(2.+std::abs(b)),7-p.fixed);
}
inline int skillPriority(const Genes&g,const std::string& key){
    if(!g.has(key)||(key.rfind("P/",0)&&key.rfind("A/",0)))return 0;
    int n=0;
    for(auto& [skill,level]:g.skills)if(!skill.empty()&&skill[0]==key[0]&&skill!="P/SKILLSHARE")++n;
    auto share=g.skills.find("P/SKILLSHARE");
    bool passes=key[0]=='P'&&key!="P/SKILLSHARE"&&share!=g.skills.end()&&share->second==2;
    return (passes?8:0)+std::max(0,5-n);
}
inline int genetic7(const Cat& c){return int(std::count(c.details.genetic.begin(),c.details.genetic.end(),7));}
inline int strength(const Cat&c,const Genes&g){
    const auto& stats=c.details.real;
    return std::accumulate(stats.begin(),stats.end(),0)+stats[2]+stats[4]+int(g.skills.size())*2-g.injuries*2+extraProtection(g);
}
struct Verdict {
    std::string role,target;
    CombatData combat;
    int power=0,npc=-1;
    bool reserve=false,dead=false,preserveDisease=false;
};
#include "lines.inl"
// Each combination is a set observed on one parent, or the explicitly
// requested skill pair jointly covered by both parents. Never infer extra
// combinations by taking arbitrary subsets across the two skill pools.
using BirthSets=std::map<TargetSet,int>; // bit 0/1 = which parent held all, zero = split
inline BirthSets birthSets(const RecentFamily::Sources& sources,const std::set<std::string>& goals,
                           const std::string& focus,const std::string& mate){
    BirthSets out;
    for(int i=0;i<2;++i){
        TargetSet selected;
        for(auto& k:sources[i])if(k!="P/SKILLSHARE"&&goals.count(k))selected.push_back(k);
        if(selected.size()>1)out[selected]|=1<<i;
    }
    if(complementarySkills(focus,mate)&&goals.count(focus)&&goals.count(mate)&&
       (sources[0].count(focus)||sources[1].count(focus))&&(sources[0].count(mate)||sources[1].count(mate))){
        TargetSet keys={focus,mate};std::sort(keys.begin(),keys.end());
        auto& owners=out[keys];
        for(int i=0;i<2;++i)if(sources[i].count(focus)&&sources[i].count(mate))owners|=1<<i;
    }
    return out;
}
inline int sevenMask(const Cat& c){
    int mask=0;
    for(int i=0;i<7;++i)if(c.details.genetic[i]==7)mask|=1<<i;
    return mask;
}
// A 7 is immediately usable only if at least one compatible pair carries
// it. Retain an exact existence test for up to four seats, one explorer
// and one NPC recipient. Each unordered pair occurs once in pairs().
struct SevenPairs {
    static constexpr int maxAway=6;
    using Edge=std::pair<Id,Id>;
    std::array<std::vector<Edge>,7> edges;
    int mask=0;
    void build(const std::vector<Pair>& pairs,const CatIndex& index){
        *this={};
        std::array<std::map<Id,int>,7> degree;
        for(auto& p:pairs){
            int bits=sevenMask(*index.at(p.a))|sevenMask(*index.at(p.b));
            for(int j=0;j<7;++j)if(bits&(1<<j)){
                auto& list=edges[j];auto& n=degree[j];
                // A surviving endpoint with seven distinct mates must
                // still have one. Six absent cats can cover at most 42
                // retained edges when every degree is at most seven.
                if(list.size()>maxAway*(maxAway+1)||n[p.a]>maxAway||n[p.b]>maxAway)continue;
                list.emplace_back(p.a,p.b);++n[p.a];++n[p.b];mask|=1<<j;
            }
        }
    }
    bool keeps(const Formation& team,std::set<Id>* conflict=nullptr)const{
        auto away=[&](Id id){return std::find(team.ids.begin(),team.ids.begin()+team.size,id)!=team.ids.begin()+team.size;};
        for(auto& list:edges){
            if(list.empty())continue;
            if(std::any_of(list.begin(),list.end(),[&](auto p){return !away(p.first)&&!away(p.second);}))continue;
            if(conflict)for(auto [a,b]:list){
                if(away(a))conflict->insert(a);
                if(away(b))conflict->insert(b);
            }
            return false;
        }
        return true;
    }
    // Intersection of surviving pairs. Losing any common endpoint kills
    // every remaining route for this stat, even if another carrier stays.
    std::map<Id,int> critical(const std::vector<Id>& team,Id explorer=0)const{
        std::map<Id,int> result;
        auto away=[&](Id id){return id==explorer||std::find(team.begin(),team.end(),id)!=team.end();};
        for(int j=0;j<7;++j){
            Id x=0,y=0;
            for(auto [a,b]:edges[j]){
                if(away(a)||away(b))continue;
                if(!x&&!y){x=a;y=b;continue;}
                if(x!=a&&x!=b)x=0;
                if(y!=a&&y!=b)y=0;
                if(!x&&!y)break;
            }
            if(x)result[x]|=1<<j;
            if(y)result[y]|=1<<j;
        }
        return result;
    }
};
