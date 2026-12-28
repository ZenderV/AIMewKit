#pragma once
#include "same_day.hpp"
#include <iomanip>

namespace mewkit::nights {
using Parents=std::array<Id,2>;
struct Row {
    Id seed=0;
    Parents parents{};
    std::string room;
    bool young=false,full=false;
    std::set<std::string> hits;
};
struct Frame {
    int day=-1,food=0,houses=0;
    bool trial=false;
    Parents main{},backup{};
    std::map<Id,Row> cats;
    std::string text()const{
        std::ostringstream o;
        o<<day<<' '<<food<<' '<<houses<<' '<<trial<<' '<<main[0]<<' '<<main[1]<<' '<<backup[0]<<' '<<backup[1]<<' '<<cats.size()<<'\n';
        for(auto& [id,c]:cats){
            o<<id<<' '<<c.seed<<' '<<c.parents[0]<<' '<<c.parents[1]<<' '<<c.room<<' '<<c.young<<' '<<c.full<<' '<<c.hits.size();
            for(auto& k:c.hits)o<<' '<<std::quoted(k);
            o<<'\n';
        }
        return o.str();
    }
    bool read(std::istream& in){
        size_t n;
        if(!(in>>day>>food>>houses>>trial>>main[0]>>main[1]>>backup[0]>>backup[1]>>n)||
           day<0||day>100000000||food<0||houses<1||houses>12||!n||n>512)return false;
        while(n--){
            Id id;Row c;size_t count;
            if(!(in>>id>>c.seed>>c.parents[0]>>c.parents[1]>>c.room>>c.young>>c.full>>count)||
                !id||!c.seed||c.seed==UINT64_MAX||cats.count(id)||count>100||
                (c.room!="-"&&!home(c.room)))return false;
            while(count--){
                std::string k;
                if(!(in>>std::quoted(k))||k.size()<3||k.size()>190||k.find_first_of("\n\r")!=std::string::npos||!c.hits.insert(k).second)return false;
            }
            cats.emplace(id,std::move(c));
        }
        return true;
    }
    int residents()const{
        int n=0;for(auto& [id,c]:cats)n+=home(c.room);return n;
    }
    bool together(const Parents& p)const{
        return p[0]&&p[0]!=p[1]&&cats.count(p[0])&&cats.count(p[1])&&
            home(cats.at(p[0]).room)&&cats.at(p[0]).room==cats.at(p[1]).room;
    }
    bool consistent(const Frame& other)const{
        bool witness=false;
        for(auto& [id,c]:cats)if(other.cats.count(id)){
            auto& d=other.cats.at(id);
            if(c.seed!=d.seed||c.parents!=d.parents)return false;
            if(home(c.room)&&home(d.room))witness=true;
        }
        return witness;
    }
};
inline Frame snapshot(const RoomSnapshot& s,const Profiles& data,const World& w,const Today& plan,
                      const std::set<std::string>& goals,bool trial){
    Frame f;
    if(!s.valid||!s.in_house||s.suspended||!plan.complete||!w.effects||!w.resources||w.food<0||
        w.rooms.empty()||s.game_day<0||s.cats.size()>512)return {};
    f.day=s.game_day;f.food=w.food;f.houses=int(w.rooms.size());f.trial=trial;
    f.main={plan.pair.a,plan.pair.b};f.backup={plan.backup.a,plan.backup.b};
    for(auto& c:s.cats){
        auto it=data.find(c.id);
        if(it==data.end()||!it->second.complete)return {};
        auto& g=it->second;
        if(g.dead)continue;
        if(!c.id||!c.details.valid||!c.parents.valid||!g.seed||g.seed==UINT64_MAX||f.cats.count(c.id))return {};
        auto& r=f.cats[c.id];
        r.seed=g.seed;r.parents=c.parents.ids;r.room=home(c.location_key)?c.location_key:"-";
        r.young=c.details.age>=0&&c.details.age<=1;r.full=genetic7(c)==7;
        for(auto& k:g.keys)if(goals.count(k))r.hits.insert(k);
    }
    if(!f.residents()||f.residents()!=plan.housed)return {};
    return f;
}
struct Result {
    int day=0,born=0,full=0,shared=0,primary=0,secondary=0,unknown=0,held=0;
    bool trial=false,rechecked=false;
    std::string children;
};
inline bool same(const Parents& p,const Parents& q){
    return p==q||(p[0]==q[1]&&p[1]==q[0]);
}
inline Result compare(const Frame& a,const Frame& b,const Frame* next=nullptr){
    Result r;
    if(b.day!=a.day+1||!a.consistent(b))return r;
    r.day=b.day;r.trial=a.trial||b.trial;
    r.rechecked=next&&next->day==b.day+1&&a.trial==b.trial&&b.trial==next->trial&&b.consistent(*next);
    for(auto& [id,c]:b.cats){
        if(!c.young||!home(c.room)||a.cats.count(id))continue;
        auto p=c.parents;
        if(!p[0]||!p[1]||p[0]>=id||p[1]>=id||p[0]==p[1]||!a.cats.count(p[0])||!a.cats.count(p[1])){
            ++r.unknown;continue;
        }
        ++r.born;r.full+=c.full;
        r.primary+=same(a.main,p);r.secondary+=same(a.backup,p);
        bool matched=false,held=false;
        for(auto& k:c.hits)if(a.cats.at(p[0]).hits.count(k)||a.cats.at(p[1]).hits.count(k)){
            matched=true;
            if(r.rechecked&&next->cats.count(id)&&home(next->cats.at(id).room)&&next->cats.at(id).hits.count(k))held=true;
        }
        r.shared+=matched;r.held+=held;
        if(!r.children.empty())r.children+="   ";
        r.children+="#"+std::to_string(id)+(c.full?" 全7":"")+(held?" 同项·次日仍有":matched?" 同项":"");
    }
    return r;
}
// First complete stable sample is the morning observation. The last stable
// sample is the next baseline, including manual moves or a later donation.
struct Day {Frame first,last;};
enum class FollowUp { Pending, Gap, Absent, Checked };
struct SetObservation {
    int day=0,owners=0;
    Id child=0;
    Parents parents{};
    bool trial=false,full=false;
    TargetSet keys,first,held;
    FollowUp follow=FollowUp::Pending;
    bool complete()const{return !keys.empty()&&keys==first;}
    bool retained()const{return complete()&&follow==FollowUp::Checked&&keys==held;}
};
// One row per kitten and observed set. The following day may confirm only
// keys already present on that same kitten in the first stable sample.
inline std::vector<SetObservation> setHistory(const std::vector<Day>& days,const std::set<std::string>& goals,
                                              const Options& cfg){
    std::vector<SetObservation> result;
    if(goals.size()<2)return result;
    for(size_t j=1;j<days.size();++j){
        auto& a=days[j-1].last;auto& b=days[j].first;
        if(a.day+1!=b.day||a.trial!=b.trial||!a.consistent(b))continue;
        auto next=j+1<days.size()?&days[j+1].first:nullptr;
        bool linked=next&&next->day==b.day+1&&next->trial==b.trial&&days[j].last.trial==b.trial&&
            b.consistent(days[j].last)&&b.consistent(*next);
        for(auto& [id,c]:b.cats){
            auto p=c.parents;
            if(!c.young||!home(c.room)||a.cats.count(id)||p[0]>=id||p[1]>=id||!a.together(p))continue;
            RecentFamily::Sources sources={a.cats.at(p[0]).hits,a.cats.at(p[1]).hits};
            auto groups=birthSets(sources,goals,cfg.focus,cfg.mateSkill);
            for(auto& [keys,owners]:groups){
                SetObservation item;
                item.child=id;item.day=b.day;item.parents=p;item.keys=keys;
                item.full=c.full;item.trial=b.trial;item.owners=owners;
                for(auto& k:keys)if(c.hits.count(k))item.first.push_back(k);
                if(!next)item.follow=FollowUp::Pending;
                else if(!linked)item.follow=FollowUp::Gap;
                else if(!next->cats.count(id)||!home(next->cats.at(id).room))item.follow=FollowUp::Absent;
                else{
                    item.follow=FollowUp::Checked;
                    for(auto& k:item.first)if(next->cats.at(id).hits.count(k))item.held.push_back(k);
                }
                result.push_back(std::move(item));
            }
        }
    }
    return result;
}
struct Lineage {
    int day=0;
    Id ancestor=0,parent=0,child=0;
    bool trial=false,full=false;
    std::string key;
};
// Require both births, both following mornings, co-housing on each
// preceding night and uninterrupted identity of the middle generation.
inline std::vector<Lineage> lineages(const std::vector<Day>& days){
    std::vector<Lineage> result;
    std::map<Id,size_t> births;
    for(size_t j=1;j+1<days.size();++j){
        auto& a=days[j-1].last;auto& b=days[j].first;auto& next=days[j+1].first;
        if(a.trial!=b.trial||b.trial!=next.trial||!compare(a,b,&next).rechecked)continue;
        for(auto& [id,c]:b.cats){
            if(!c.young||!home(c.room)||a.cats.count(id)||c.hits.empty()||
               c.parents[0]>=id||c.parents[1]>=id||!a.together(c.parents)||!next.cats.count(id))continue;
            auto present=[&](const Frame& f,Id who,const Row& ref,const std::string& k){
                auto it=f.cats.find(who);
                if(it==f.cats.end()||f.trial!=b.trial)return false;
                auto& row=it->second;
                return row.seed==ref.seed&&row.parents==ref.parents&&home(row.room)&&row.hits.count(k)>0;
            };
            births[id]=j;
            for(auto p:c.parents)if(births.count(p)){
                size_t start=births.at(p);
                if(start+1>=j)continue;
                auto& parent=a.cats.at(p);auto& prior=days[start-1].last;
                if(!prior.together(parent.parents))continue;
                for(auto& key:c.hits){
                    if(!present(next,id,c,key))continue;
                    bool ok=true;
                    for(size_t i=start;i<j&&ok;++i)
                        ok=days[i].first.day==b.day-int(j-i)&&present(days[i].first,p,parent,key)&&
                           present(days[i].last,p,parent,key);
                    if(!ok)continue;
                    for(auto ancestor:parent.parents)if(prior.cats.at(ancestor).hits.count(key))
                        result.push_back({b.day,ancestor,p,id,b.trial,c.full&&next.cats.at(id).full,key});
                }
            }
        }
    }
    return result;
}
struct Book {
    std::string slot,candidate,saved;
    std::vector<Day> days;
    bool failed=false,committed=false;
    unsigned long long since=0;
    void resetCandidate(){candidate.clear();since=0;committed=false;}
#ifdef MK_BETA_PURE
    // Keep the first observed pair of full-seven residents in the same
    // bounded journal. Ordinary night comparisons already reject gaps.
    static bool milestone(const Frame& f){
        int n=0;
        for(const auto& [id,c]:f.cats)if(c.full&&home(c.room)&&++n==2)return true;
        return false;
    }
    void restorePure(World& w,const Profiles& known,int day,bool trial)const{
        w.crossed=false;w.priorFull.clear();w.transmittedParts.clear();
        if(failed||slot!=w.slot||days.empty()||days.back().last.day>day)return;
        for(auto& d:days)for(auto f:{&d.first,&d.last}){
            if(f->trial!=trial)continue;
            int n=0;
            for(auto& [id,row]:f->cats)if(row.full&&home(row.room)){
                auto it=known.find(id);
                if(it!=known.end()&&it->second.seed!=row.seed)continue;
                auto parents=w.family.find(id);
                if(parents!=w.family.end()&&parents->second!=row.parents)continue;
                w.priorFull.insert(id);++n;
            }
            w.crossed|=n>=2;
        }
        // A target in two current relatives alone is insufficient. Require a
        // matching newborn and a co-housed parent on consecutive observations.
        // A journal gap, rollback, slot change or identity mismatch fails closed.
        if(days.back().last.day!=day)return;
        for(size_t j=days.size()-1;j>0;--j){
            auto& a=days[j-1].last;auto& b=days[j].first;
            if(a.trial!=trial||b.trial!=trial||a.day+1!=b.day||!a.consistent(b))break;
            auto valid=[&](const Frame& f,Id id){
                auto& row=f.cats.at(id);
                return row.seed&&row.seed!=UINT64_MAX&&(!known.count(id)||known.at(id).seed==row.seed)&&
                       (!w.family.count(id)||w.family.at(id)==row.parents);
            };
            for(auto& [id,kid]:b.cats){
                auto p=kid.parents;
                if(!kid.young||!home(kid.room)||a.cats.count(id)||!a.together(p)||p[0]>=id||p[1]>=id||
                   !valid(b,id)||!valid(a,p[0])||!valid(a,p[1]))continue;
                for(auto& key:kid.hits)if(key.rfind("M/",0)==0&&
                    (a.cats.at(p[0]).hits.count(key)||a.cats.at(p[1]).hits.count(key)))
                    w.transmittedParts.insert(key);
            }
        }
    }
#endif
    // Retain only an actual, still co-housed main pair. A matching
    // newborn must have kept the same target through the following morning.
    RecentFamily recentFamily(const RoomSnapshot& s,const Profiles& known,bool trial)const{
        if(failed||days.size()<3||days.back().last.day!=s.game_day||!s.valid||s.suspended||!s.in_house)return {};
        RecentFamily result;
        auto& last=days[days.size()-2].last;
        auto p=last.main;std::sort(p.begin(),p.end());
        if(!last.together(p))return {};
        result.parents=p;
        std::string currentRoom;
        for(auto id:p){
            auto cat=findCat(s,id);auto g=known.find(id);
            auto& prev=last.cats.at(id);
            if(!cat||!cat->parents.valid||cat->parents.ids!=prev.parents||!home(cat->location_key)||
               (!currentRoom.empty()&&cat->location_key!=currentRoom)||
               g==known.end()||!g->second.complete||g->second.dead||g->second.seed!=prev.seed)return {};
            currentRoom=cat->location_key;
        }
        std::set<Id> counted;
        for(size_t j=days.size()-1;j>0&&days.size()-j<=5;--j){
            auto& a=days[j-1].last;auto& b=days[j].first;
            auto check=compare(a,b);
            if(!check.day||a.trial!=trial||b.trial!=trial||check.unknown||a.food<a.residents()||
               !same(a.main,p)||!a.together(p))break;
            auto& room=a.cats.at(p[0]).room;
            if(std::count_if(a.cats.begin(),a.cats.end(),[&](auto& it){return it.second.room==room;})!=2)break;
            for(auto id:p)if(a.cats.at(id).seed!=known.at(id).seed||!b.cats.count(id)||
                b.cats.at(id).seed!=known.at(id).seed)return result;
            if(j+1==days.size())continue;
            auto& next=days[j+1].first;
            if(next.day!=b.day+1||next.trial!=trial||days[j].last.trial!=trial||
               !b.consistent(days[j].last)||!b.consistent(next))break;
            for(auto& [id,c]:b.cats){
                if(!c.young||!c.full||!home(c.room)||a.cats.count(id)||!same(c.parents,p)||
                   !next.cats.count(id)||!counted.insert(id).second)continue;
                auto& child=next.cats.at(id);
                if(!home(child.room)||!child.full||child.seed!=c.seed||child.parents!=c.parents)continue;
                for(auto& k:c.hits)if(k!="P/SKILLSHARE"&&child.hits.count(k)&&
                   (a.cats.at(p[0]).hits.count(k)||a.cats.at(p[1]).hits.count(k))){
                    ++result.held[k];result.offspring[k][id]=c.seed;
                    if(!result.before.count(id))result.before[id]={a.cats.at(c.parents[0]).hits,a.cats.at(c.parents[1]).hits};
                }
            }
        }
        return result;
    }
    // Look only at confirmed consecutive nights. Keep a completed run in
    // the five-night window so a newly tried pair has time to breed.
    // Only actual litters count. Several siblings born together count once.
    std::map<Parents,int> litters(const RoomSnapshot& s,const Profiles& known,bool trial)const{
        std::map<Parents,int> result;
        if(failed||!s.valid||s.suspended||!s.in_house||days.empty()||days.back().last.day!=s.game_day)return {};
        for(size_t j=days.size()-1;j&&days.size()-j<=6;--j){
            auto& a=days[j-1].last;auto& b=days[j].first;
            auto checked=compare(a,b);
            if(!checked.day||checked.unknown||a.trial!=trial||b.trial!=trial||!b.consistent(days[j].last))break;
            std::set<Parents> births;
            for(auto& [id,c]:b.cats)if(c.young&&home(c.room)&&!a.cats.count(id)&&a.together(c.parents)){
                auto p=c.parents;std::sort(p.begin(),p.end());
                bool valid=true;
                for(auto i:p){
                    auto cat=findCat(s,i);auto& old=a.cats.at(i);
                    if(!cat||!cat->parents.valid||cat->parents.ids!=old.parents||!home(cat->location_key)||
                       !known.count(i)||!known.at(i).complete||known.at(i).dead||known.at(i).seed!=old.seed||
                       !old.seed||!b.cats.count(i)||b.cats.at(i).seed!=old.seed)valid=false;
                }
                if(valid)births.insert(p);
            }
            for(auto p:births)++result[p];
        }
        return result;
    }
    std::map<Parents,int> dryPairs(const RoomSnapshot& s,const Profiles& known,bool trial)const{
        std::map<Parents,int> counts;
        if(failed||days.size()<4||days.back().last.day!=s.game_day||!s.valid||s.suspended||!s.in_house)return {};
        std::map<Parents,int> runs;
        std::set<Parents> successful;
        for(size_t j=days.size()-1;j>0&&days.size()-j<=5;--j){
            auto& a=days[j-1].last;auto& b=days[j].first;
            auto r=compare(a,b);
            if(!r.day||a.trial!=trial||b.trial!=trial||r.unknown||a.food<a.residents())break;
            for(auto& [id,c]:b.cats)if(c.young&&home(c.room)&&!a.cats.count(id)){
                auto p=c.parents;std::sort(p.begin(),p.end());successful.insert(p);
            }
            std::map<Parents,int> next;
            for(auto p:{a.main,a.backup}){
                std::sort(p.begin(),p.end());
                if(!a.together(p)||successful.count(p))continue;
                int occupants=0;
                for(auto& [id,c]:a.cats)occupants+=c.room==a.cats.at(p[0]).room;
                if(occupants!=2)continue;
                bool match=true;
                for(auto id:p){
                    auto g=known.find(id);
                    auto cat=findCat(s,id);
                    auto& old=a.cats.at(id);
                    if(!cat||!cat->parents.valid||cat->parents.ids!=old.parents||!home(cat->location_key)||
                       g==known.end()||!g->second.complete||g->second.dead||g->second.seed!=old.seed||
                       !b.cats.count(id)||b.cats.at(id).seed!=old.seed)match=false;
                }
                if(!match)continue;
                int n=next[p]=runs[p]+1;
                if(n>=3)counts[p]=std::max(counts[p],n);
            }
            runs.swap(next);
        }
        return counts;
    }
    std::string data()const{
        std::ostringstream out;
        out<<"MKN1 "<<slot<<' '<<days.size()<<'\n';
        for(auto& d:days){
            auto a=d.first.text(),b=d.last.text();
            out<<a<<(a==b?0:1)<<'\n';
            if(a!=b)out<<b;
        }
        return out.str()+"END\n";
    }
    bool read(const std::string& raw){
        std::istringstream in(raw);
        std::string tag,name;size_t n;
        if(!(in>>tag>>name>>n)||tag!="MKN1"||name!=slot||n>31)return false;
        std::vector<Day> temp;
        while(n--){
            Day d;bool two;
            if(!d.first.read(in)||!(in>>two)||(!temp.empty()&&temp.back().last.day>=d.first.day))return false;
            if(!two)d.last=d.first;
            else if(!d.last.read(in)||d.last.day!=d.first.day)return false;
            temp.push_back(std::move(d));
        }
        if(!(in>>tag)||tag!="END"||(in>>tag)||!in.eof())return false;
        days.swap(temp);return true;
    }
    void bind(const std::filesystem::path& dir,const std::string& key){
        if(slot==key)return;
        *this={};slot=key;
        if(!same_day::valid(slot)||dir.empty())return;
        auto file=dir/("nights-"+slot+".txt");
        std::error_code ec;
        if(std::filesystem::exists(file,ec)){
            saved=same_day::read(file);failed=!read(saved);
        }else failed=bool(ec);
    }
    bool observe(const std::filesystem::path& dir,const Frame& f,unsigned long long now){
        if(failed||!same_day::valid(slot)||f.day<0){resetCandidate();return false;}
        auto raw=f.text();
        if(raw!=candidate){candidate=raw;since=now;committed=false;return false;}
        if(now<since+700||committed)return false;
        committed=true;
        if(!days.empty()&&days.back().last.text()==raw)return false;
        // Never splice future outcomes onto a replay of an earlier day.
        if(!days.empty()&&days.back().last.day>f.day)
            while(!days.empty()&&days.back().last.day>=f.day)days.pop_back();
        if(!days.empty()&&days.back().last.day==f.day){
            if(!days.back().last.consistent(f)||!days.back().first.consistent(f))days.clear();
            else days.back().last=f;
        }
        if(days.empty()||days.back().last.day!=f.day)days.push_back({f,f});
#ifdef MK_BETA_PURE
        while(days.size()>1){
            const auto& oldest=days.front();
            const size_t i=(oldest.first.trial==f.trial&&milestone(oldest.first))||
                           (oldest.last.trial==f.trial&&milestone(oldest.last))?1:0;
            if(days.size()<=31&&days[i].first.day>=f.day-30)break;
            days.erase(days.begin()+i);
        }
#else
        while(days.size()>31||days.front().first.day<f.day-30)days.erase(days.begin());
#endif
        auto text=data();
        while(text.size()>1024*1024&&days.size()>1){days.erase(days.begin());text=data();}
        if(!dir.empty()&&!same_day::write(dir/("nights-"+slot+".txt"),text)){failed=true;return false;}
        saved=std::move(text);return true;
    }
};
}
