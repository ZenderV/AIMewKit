// Included inside mewkit after World, Options and Verdict. Eligibility and
// compatibility come from pairs(), so locked, lone or boxed cats do not count.
struct GoalLine {
    std::vector<Id> residents,young,boxed;
    std::map<Id,std::vector<Id>> shared;
    std::map<Id,std::set<Id>> partners;
    int elderly=0,full=0,topLevel=0;
    Id keptMate=0;
    bool separate=false;
    bool urgent()const{return !partners.empty()&&elderly==int(partners.size());}
    auto rank()const{
        return std::make_tuple(!urgent(),separate,partners.size(),!young.empty(),full>0);
    }
};
using GoalLines=std::map<std::string,GoalLine>;
using TargetSet=std::vector<std::string>;
using SharedTargets=std::map<TargetSet,GoalLine>;
inline bool hasSet(const Genes& g,const TargetSet& keys){
    return std::includes(g.keys.begin(),g.keys.end(),keys.begin(),keys.end());
}
// Only use combinations observed on an actual resident. A superset on a
// different cat can cover the set. A collection of partial carriers cannot.
inline SharedTargets surveyShared(const GoalLines& lines,const Profiles& profiles){
    SharedTargets groups;
    if(lines.size()<2)return groups;
    std::map<Id,TargetSet> observed;
    for(auto& [key,line]:lines)if(key!="P/SKILLSHARE"){
        for(Id id:line.residents)observed[id].push_back(key);
        for(Id id:line.boxed)observed[id].push_back(key);
    }
    for(auto& [id,keys]:observed)if(keys.size()>=2)groups.try_emplace(keys);
    for(auto& [keys,group]:groups){
        auto& first=lines.at(keys.front());
        for(Id id:first.boxed)if(hasSet(profiles.at(id),keys))group.boxed.push_back(id);
        for(Id id:first.residents)if(hasSet(profiles.at(id),keys)){
            group.residents.push_back(id);
            if(first.partners.count(id))group.partners[id]=first.partners.at(id);
            if(std::find(first.young.begin(),first.young.end(),id)!=first.young.end())group.young.push_back(id);
        }
    }
    return groups;
}
using CatIndex=std::map<Id,const Cat*>;
struct JointParts {
    int requested=0,overlap=0,full=0;
    std::vector<Id> carriers,young,viable;
};
inline JointParts jointParts(const GoalLines& lines,const Profiles& profiles,const CatIndex& index){
    JointParts result;
    std::set<int> groups;
    std::vector<std::string> keys;
    const GoalLine* first=nullptr;
    for(auto& [key,line]:lines)if(key.rfind("M/",0)==0){
        ++result.requested;
        if(auto p=partOf(key))result.overlap+=!groups.insert(p->group).second;
        keys.push_back(key);
        if(!first||first->residents.size()>line.residents.size())first=&line;
    }
    if(result.requested<2)return result;
    for(auto id:first->residents){
        auto& g=profiles.at(id);
        if(!std::all_of(keys.begin(),keys.end(),[&](const auto& k){return g.has(k);}))continue;
        result.carriers.push_back(id);
        if(index.at(id)->details.age<=1)result.young.push_back(id);
        if(first->partners.count(id)){
            result.viable.push_back(id);
            result.full+=genetic7(*index.at(id))==7;
        }
    }
    return result;
}
inline bool knownOrigin(const Cat& c){
    auto x=c.parents.ids[0],y=c.parents.ids[1];
    return c.parents.valid&&((!x&&!y)||(x&&y&&x!=y&&x!=c.id&&y!=c.id));
}
inline bool distinctSources(const Cat& a,const Cat& b){
    return a.id!=b.id&&knownOrigin(a)&&knownOrigin(b)&&!closeKin(a,b);
}
// Seek two current sources that can each mate with a different third party.
// Direct family IDs can refute independence, never prove distant ancestry.
template<class OptionsList>
inline bool twoSources(const std::map<Id,OptionsList>& partners,const CatIndex& index,
                       std::array<Id,4>* witness=nullptr){
    for(auto i=partners.begin();i!=partners.end();++i){
        auto j=i;
        while(++j!=partners.end()){
            if(!distinctSources(*index.at(i->first),*index.at(j->first)))continue;
            for(auto x:i->second)if(x!=j->first)
                for(auto y:j->second)if(y!=i->first&&x!=y){
                    if(witness)*witness={i->first,x,j->first,y};
                    return true;
                }
        }
    }
    return false;
}
inline GoalLines surveyGoals(const RoomSnapshot& s,const World& w,const Profiles& profiles,
                            const CatIndex& index,const std::set<std::string>& goals,
                            const std::vector<Pair>& candidates){
    GoalLines lines;
    if(goals.empty())return lines;
    std::map<Id,std::vector<GoalLine*>> tracked;
    for(auto& key:goals)lines.emplace(key,GoalLine{});
    for(auto& c:s.cats){
        auto it=profiles.find(c.id);
        if(it==profiles.end()||it->second.dead||!it->second.complete||!c.details.valid||!c.active||c.record_only)continue;
        auto& g=it->second;
        for(auto& key:g.keys){
            auto p=lines.find(key);if(p==lines.end())continue;
            auto& line=p->second;
            if(!w.box.empty()&&c.location_key==w.box){line.boxed.push_back(c.id);continue;}
            if(!home(c.location_key))continue;
            line.residents.push_back(c.id);
            if(c.details.age<=1){
                line.young.push_back(c.id);
                if(c.parents.valid)for(auto parent:c.parents.ids){
                    auto it=profiles.find(parent);
                    if(parent&&index.count(parent)&&it!=profiles.end()&&it->second.complete&&
                       !it->second.dead&&it->second.has(key))line.shared[c.id].push_back(parent);
                }
            }
            if(g.skills.count(key))line.topLevel=std::max(line.topLevel,g.skills.at(key));
            if(key!="P/SKILLSHARE")tracked[c.id].push_back(&line);
        }
    }
    for(auto& p:candidates){
        if(tracked.count(p.a))for(auto line:tracked.at(p.a))line->partners[p.a].insert(p.b);
        if(tracked.count(p.b))for(auto line:tracked.at(p.b))line->partners[p.b].insert(p.a);
    }
    for(auto& [key,line]:lines){
        for(auto& [id,mates]:line.partners){
            line.elderly+=profiles.at(id).aging==2;
            line.full+=genetic7(*index.at(id))==7;
        }
        line.separate=twoSources(line.partners,index);
    }
    return lines;
}
inline std::vector<std::string> orderedGoals(const GoalLines& lines,int day,bool stable){
    std::vector<std::string> order;
    for(auto& [key,g]:lines)if(!g.partners.empty()&&(stable||g.urgent()))order.push_back(key);
    std::stable_sort(order.begin(),order.end(),[&](const auto& x,const auto& y){
        return lines.at(x).rank()<lines.at(y).rank();
    });
    // Give equally scarce goals turns without depending on frame count or RNG.
    for(size_t i=0;i<order.size();){
        size_t j=i+1;
        while(j<order.size()&&lines.at(order[i]).rank()==lines.at(order[j]).rank())++j;
        std::rotate(order.begin()+i,order.begin()+i+(std::max(0,day)%(j-i)),order.begin()+j);
        i=j;
    }
    return order;
}
// Each previously viable target must retain a whole pair. A graduate
// can be a source for one line and the only mate for another.
template<class Lines>
inline bool keepsPairs(const Lines& lines,const Formation& team,std::set<Id>* conflict=nullptr){
    auto stays=[&](Id id){
        return std::find(team.ids.begin(),team.ids.begin()+team.size,id)==team.ids.begin()+team.size;
    };
    for(auto& [key,line]:lines){
        if(line.partners.empty())continue;
        bool viable=false;
        for(auto& [source,options]:line.partners)if(stays(source)&&std::any_of(options.begin(),options.end(),stays)){
            viable=true;break;
        }
        if(!viable){
            if(conflict)for(auto& [source,options]:line.partners){
                if(!stays(source))conflict->insert(source);
                else conflict->insert(options.begin(),options.end());
            }
            return false;
        }
    }
    return true;
}
template<class Lines>
inline void retainPartners(Lines& lines,const std::vector<Id>& team,std::map<Id,Verdict>& cats,
                           const CatIndex& index,const Profiles& profiles,const char* role="目标唯一配偶"){
    for(auto& [key,line]:lines){
        auto& pairs=line.partners;
        for(auto it=pairs.begin();it!=pairs.end();){
            if(std::find(team.begin(),team.end(),it->first)!=team.end())it->second.clear();
            for(auto id:team)it->second.erase(id);
            if(it->second.empty()){
                it=pairs.erase(it);
            }else ++it;
        }
        line.separate=twoSources(pairs,index);
        line.elderly=line.full=0;
        for(auto& [id,options]:pairs){
            line.elderly+=profiles.at(id).aging==2;
            line.full+=genetic7(*index.at(id))==7;
        }
        std::set<Id> mates;
        for(auto& [source,options]:pairs)mates.insert(options.begin(),options.end());
        if(mates.size()!=1)continue;
        auto id=*mates.begin();auto& v=cats.at(id);
        line.keptMate=id;
        if(!v.reserve){v.reserve=true;v.role=role;}
    }
}
