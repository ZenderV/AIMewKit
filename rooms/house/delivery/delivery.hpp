#pragma once
#include "assistant.hpp"
namespace mewkit {
constexpr int autoNpc=6; // policy selector only, never passed to the native API
inline const char* routingName(int code){return code==autoNpc?"按解锁进度匹配":npcName(code);}
struct RewardInfo {
    const char* title;
    bool maximum;
    int act,chapter,difficulty,age,price;
};
inline const RewardInfo* rewardInfo(const Task& task){
    static const std::map<std::string,RewardInfo> data={
#include "reward_info.inl"
    };
    auto it=data.find(task.key);
    return it==data.end()?nullptr:&it->second;
}
inline bool maxStage(const Task& task){
    auto info=rewardInfo(task);
    return info&&info->maximum;
}
inline bool permits(const Options& cfg,int npc,const Task& task){
    return npc>=0&&npc<6&&(cfg.recipients&(1<<npc))&&
        (!cfg.unlocksOnly||(rewardInfo(task)&&!maxStage(task)));
}
inline int routeRank(int npc,const World& w){
    auto& task=w.tasks.at(npc);
    if(maxStage(task))return 8;
    if(npc==3&&w.rooms.size()<5&&task.key.find("basement")==std::string::npos)return 0;
    if(npc==2&&(task.key=="tink_basestats"||task.key=="tink_inbreeding"||task.key=="tink_sexuality"))return 1;
    if(npc==1)return 2;
    if(npc==4||npc==5)return 3;
    return 4;
}
struct Offer {
    Id cat=0;
    int npc=-1;
    bool operator==(const Offer& b)const{return cat==b.cat&&npc==b.npc;}
};
#include "allocation.inl"
struct OfferRules {
    bool kittens=true,retired=true,veterans=true,adults=true;
    bool retiredSkills=false,eldersOnly=false,tightOnly=false,splitParts=false;
    bool accepts(const Cat& c,const Genes& g)const{
        if(eldersOnly&&g.aging!=2)return false;
        if(c.details.age<=1)return kittens;
        if(g.retired)return g.defended?veterans:retired;
        return adults;
    }
};
struct OfferAudit {
    std::string pause;
    // Eligible except for the seat threshold. These never enter the actionable
    // result, the assignment table, or the automatic controller.
    std::vector<Offer> preview;
    const Offer* previewFor(int npc,bool follow)const{
        if(follow)for(auto& o:preview)if(npc==autoNpc||npc==o.npc)return &o;
        return nullptr;
    }
    using Proof=std::map<std::string,std::array<Id,4>>;
    std::map<Id,Proof> split;
    std::array<std::map<Id,std::string>,6> excluded;
    Allocation allocation;
};
inline std::vector<Offer> offers(const RoomSnapshot&s,const Profiles& profiles,const World&w,
                               const Today& a,const Options& cfg,const std::set<std::string>& goals,
                               const OfferRules& rules={},OfferAudit* audit=nullptr,bool previewSpare=false){
    std::vector<Offer> out;
    bool enough=false;
    if(audit)*audit={};
    const char* pause=!s.in_house||!s.valid||s.suspended?"家园暂不可操作":
        pipeOccupant(s)?"投送管道仍有猫":
        !w.effects||!w.defenseKnown||!a.complete?"房间、守家或住户资料未读全":
        w.defense()?"今天守家":a.holdBox?"正在保留主组独立房，暂缓投送":a.waitingSkill?"等待指定技能有可用亲本，暂缓投送":
        cfg.skillFallback&&!a.breedingAlternate.empty()?"指定版本仍缺可配亲本，暂缓投送":
        !w.boss.empty()&&w.countdown==1&&(!a.tomorrow.due||!a.tomorrow.checked)?"等待明日守家试排":
        !a.pair.a||!a.pair.b?"尚无可保留的亲本组合":
        a.housed<=6?"在家活猫不超过 6 只，保留基础种群":nullptr;
    if(pause){if(audit)audit->pause=pause;return out;}
    if(rules.tightOnly){
        // A future layout is not evidence for an irreversible action. Count
        // only observed, isolated pairs and actual room members/effects.
        auto wait=[&](const char* why){if(audit)audit->pause=why;};
        if(!a.safe||a.relief||a.shifts||a.nursery.empty()||!a.hazards.empty()||!w.resources){
            wait("仅缺位投送，等待安全分房完成");return out;
        }
        std::map<std::string,int> occupied;
        for(auto& c:s.cats)if(home(c.location_key)){
            if(!a.cats.count(c.id)||a.cats.at(c.id).target!=c.location_key||!w.rooms.count(c.location_key)){
                wait("实际住户与分房计划不符");return out;
            }
            ++occupied[c.location_key];
        }
        auto isolated=[&](const Pair& pair,const std::string& room){
            auto x=findCat(s,pair.a),y=findCat(s,pair.b);
            return x&&y&&x!=y&&x->location_key==room&&y->location_key==room&&occupied[room]==2&&
                w.rooms.count(room)&&nurseryOK(w.rooms.at(room),a.cats.at(x->id).preserveDisease||a.cats.at(y->id).preserveDisease);
        };
        if(!isolated(a.pair,a.nursery)||(!a.secondary.empty()&&
           (a.secondary==a.nursery||!isolated(a.backup,a.secondary)))){
            wait("未确认双亲实际独立同房");return out;
        }
        int spare=0;
        for(auto& [key,cap]:w.rooms){
            if(occupied[key]!=cap.count||!std::isfinite(cap.sum.comfort)||
               (cap.count&&(!compatible(cap,false)||cap.net()<0))){
                wait("房间人数或安全余量尚未核对");return out;
            }
            if(key!=a.nursery&&key!=a.secondary)spare+=std::max(0,roomPlaces(cap,false)-cap.count);
        }
        int need=returnCount(s,w)+(a.secondary.empty()?2:4);
        if(spare>=need){
            if(!audit)return out;
            audit->pause="普通房够安置箱内成员和每对两只幼猫，暂停投送。现有 "+
                std::to_string(spare)+" 个空位，需 "+std::to_string(need)+" 个。";
            if(!previewSpare)return out;
            enough=true;
        }
    }
    std::map<std::string,std::vector<Id>> copies;
    CatIndex resident;
    std::array<int,7> supply{};
    for(auto& c:s.cats)if(home(c.location_key)&&profiles.count(c.id)){
        auto& g=profiles.at(c.id);
        if(g.complete&&eligible(c,g)&&c.id!=a.explorer&&w.rooms.count(c.location_key)&&
           w.rooms.at(c.location_key).sum.evolution==0&&std::find(a.team.begin(),a.team.end(),c.id)==a.team.end()){
            for(auto& key:g.keys)copies[key].push_back(c.id);
            if(!cfg.locked.count(c.id)&&knownOrigin(c)&&findRoom(s,c.location_key)){
                resident[c.id]=&c;
                for(int j=0;j<7;++j)supply[j]+=c.details.genetic[j]==7;
            }
        }
    }
    // Two relatives with the same skill, or two cats with only the same
    // available mate, do not constitute two distinct breeding options.
    std::map<Id,std::set<Id>> compatibleMates;
    auto stable=[&](Id id){
        auto& g=profiles.at(id);
        return g.seed&&g.seed!=UINT64_MAX&&g.aging!=2&&genetic7(*resident.at(id))==7&&
            std::find(a.guard.begin(),a.guard.end(),id)==a.guard.end()&&
            std::find(a.tomorrow.team.begin(),a.tomorrow.team.end(),id)==a.tomorrow.team.end()&&
            std::find(a.tomorrow.veterans.begin(),a.tomorrow.veterans.end(),id)==a.tomorrow.veterans.end();
    };
    auto twoBackups=[&](const std::vector<Id>& possible,Id donor,std::array<Id,4>* witness=nullptr){
        std::map<Id,std::set<Id>> candidates;
        for(Id id:possible)if(resident.count(id)&&(!witness||stable(id))){
            if(!compatibleMates.count(id)){
                auto& mates=compatibleMates[id];
                for(auto& [other,cat]:resident)
                    if(distinctSources(*resident.at(id),*cat)&&
                       matchesPair(*resident.at(id),profiles.at(id),*cat,profiles.at(other))&&
                       mateWeight(*resident.at(id),profiles.at(id),*cat,profiles.at(other))>0&&
                       mateWeight(*cat,profiles.at(other),*resident.at(id),profiles.at(id))>0)mates.insert(other);
            }
            auto& mates=compatibleMates.at(id);
            if(mates.size()<=mates.count(donor))continue;
            // At most two choices can collide with the other source or its partner.
            auto& options=candidates[id];
            for(auto mate:mates)if(mate!=donor&&(!witness||stable(mate))){
                options.insert(mate);
                if(options.size()==3)break;
            }
        }
        return candidates.size()>=2&&twoSources(candidates,resident,witness);
    };
    std::set<Id> split;
    auto excluded=[&](const Cat& c)->const char*{
        if(!home(c.location_key)||!c.active||c.record_only||!c.details.valid||
           !profiles.count(c.id)||!a.cats.count(c.id))return "不在家或资料不全";
        if(cfg.locked.count(c.id))return "手动锁定";
        if(!profiles.at(c.id).gains.empty())return "归来技能变化，今日保留";
        auto& v=a.cats.at(c.id);
        if(v.reserve)return v.role.empty()?"已有保留用途":v.role.c_str();
        if(!knownOrigin(c)||!c.parents.ids[0]||!c.parents.ids[1])return "双亲记录不全";
        if(!c.details.marker.empty()&&c.details.marker!="None")return "带有特殊标记";
        if(!w.aura.count(c.id)||!w.rooms.count(c.location_key))return "房间影响未读全";
        if(w.rooms.at(c.location_key).sum.evolution>0)return "处在突变房";
        auto& g=profiles.at(c.id);
        if(!g.complete||g.dead||g.banned)return "状态受限或资料不全";
        if(g.has("D/EternalYouth"))return "永久幼猫";
        if(g.has(cfg.focus))return "指定目标";
        if(!rules.accepts(c,g))return "未选该年龄或退休类别";
        if(genetic7(c)==7&&a.perfect<8)return "可育全 7 不足八只";
        for(int j=0;j<7;++j)if(c.details.genetic[j]==7&&supply[j]<2)return "安全留家的单项 7 不足两只";
        auto traits=[&](OfferAudit::Proof* proof)->const char*{
            for(auto& key:g.keys){
                if(goals.count(key))return "关注目标";
                if(rules.retiredSkills&&g.retired&&c.details.age>1&&g.skills.count(key)&&
                   key!="P/SKILLSHARE"&&!goals.count(key))continue;
                // Keep higher skill ranks, including both slots of a paired skill
                // setup on the same animal. Positive disorders can be mutations.
                bool trait=key.rfind("P/",0)==0||key.rfind("A/",0)==0||key.rfind("M/",0)==0||
                           (key.rfind("D/",0)==0&&!c.details.good.empty());
                if(!trait)continue;
                std::vector<Id> others;
                for(Id other:copies[key])if(other!=c.id){
                    const auto& replacement=profiles.at(other);
                    bool match=true;
                    if(key.rfind("M/",0)==0){
                        if(!proof)match=sameParts(g,replacement);
                        else {
                            auto bits=g.limb(key);
                            if(!partOf(key)||(key.rfind("M/legs/",0)==0&&(!bits||bits>3)))
                                return "变异或肢体位置未核实，不能拆分";
                            match=(replacement.limb(key)&bits)==bits;
                        }
                    }
                    if(g.skills.count(key))for(auto& [k,lv]:g.skills){
                        auto it=replacement.skills.find(k);
                        if(it==replacement.skills.end()||it->second<lv){match=false;break;}
                    }
                    if(match)others.push_back(other);
                }
                if(proof){
                    if(!twoBackups(others,c.id,&(*proof)[key]))return "分项缺少两组可配的非老年全 7 备份";
                    continue;
                }
                if(others.size()<2)return g.skills.count(key)?"同级技能组合备份不足两只":
                    key.rfind("M/",0)==0?"整套变异备份不足两只":"特征备份不足两只";
                if(!twoBackups(others,c.id))return "备份近亲或缺少两组可用配偶";
            }
            return nullptr;
        };
        OfferAudit::Proof proof;
        if(auto why=traits(nullptr)){
            if(!rules.splitParts||a.perfect<8||!a.safe||a.shifts||a.relief||!a.hazards.empty()||
               !a.backup.a||!a.backup.b||!g.gearKnown||!g.worn.empty()||
               (rules.retiredSkills&&g.retired))return why;
            if(auto failed=traits(&proof))return failed;
        }
        auto& e=w.aura.at(c.id);
        if(rules.tightOnly&&(c.location_key==a.nursery||c.location_key==a.secondary))
            return "移出不能增加普通房空位";
        if(e.comfort>0||e.stim>0||e.health>0||e.appeal>0||e.suppress!=0||e.risk<0||e.evolution!=0)return "影响房间或全屋属性";
        if(!departures(s,w,a,{c.id}).conflict.empty())return "移出后会影响留家猫的房间安全";
        if(a.tomorrow.checked){
            for(auto members:{&a.tomorrow.team,&a.tomorrow.veterans}){
                if(members==&a.tomorrow.veterans&&a.tomorrow.provisional.empty())break;
                std::set<Id> leaving(members->begin(),members->end());
                if(a.tomorrow.staged)leaving.insert(a.team.begin(),a.team.end());
                leaving.insert(c.id);
                if(!departures(s,w,a,leaving).conflict.empty())return "明日守家队离房后仍需这只猫维持房效";
            }
        }
        // A negative health effect can be essential after the room moves,
        // even if the disease carrier lives elsewhere right now.
        if(a.safe&&a.shifts&&e.health<0){
            if(!a.projected.count(v.target))return "分房后的目标房间未核实";
            auto& before=a.projected.at(v.target);
            auto after=before;after.adjust(e,-1);
            bool preserve=false;
            for(auto& [id,cat]:a.cats)if(id!=c.id&&!cat.dead&&cat.target==v.target&&cat.preserveDisease){
                preserve=true;break;
            }
            if(!safeAfter(before,after,preserve))return "分房后需要这只猫维持目标疾病的卫生范围";
        }
        if(!proof.empty()){
            split.insert(c.id);
            if(audit)audit->split.emplace(c.id,std::move(proof));
        }
        return nullptr;
    };
    for(auto& c:s.cats){
        if(!w.canGive.count(c.id))continue;
        auto reason=excluded(c);
        for(auto npc:w.canGive.at(c.id)){
            if(npc<0||npc>=6)continue;
            auto why=reason;
            if(!w.tasks[npc].ready())why="本段任务不可接收";
            else if(!permits(cfg,npc,w.tasks[npc]))why="不在本档允许范围";
            if(!why){
                auto& g=profiles.at(c.id);
                if(keepEquipment(g,npc))why="佩戴装备或装备未读全";
                else if((npc==3||npc==1)&&!g.retired)why="尚未退休";
                else if(npc==2&&c.details.age>1)why="超过幼猫年龄";
                else if(npc==4&&!g.injuries)why="没有伤势";
                else if(npc==5&&c.details.age<5)why="未满 5 岁";
            }
            if(why){if(audit)audit->excluded[npc][c.id]=why;}
            else out.push_back({c.id,npc});
        }
    }
    std::map<Id,int> alternatives;
    for(auto& o:out)++alternatives[o.cat];
    auto cost=[&](Offer o){
        auto& v=a.cats.at(o.cat);auto c=findCat(s,o.cat);
        auto& task=w.tasks[o.npc];
        return std::make_tuple(routeRank(o.npc,w),task.goal-task.points,o.npc,split.count(o.cat),
                               o.npc==2&&c->details.age==0,alternatives.at(o.cat),
                               profiles.at(o.cat).aging!=2,genetic7(*c),v.power,o.cat);
    };
    std::sort(out.begin(),out.end(),[&](auto x,auto y){return cost(x)<cost(y);});
    if(out.empty())return out;
    auto allocation=allocateOffers(out,w,a.housed-6);
    // Retain every legal option for the individual NPC view. When a cat
    // can go to several recipients, show its joint assignment first.
    std::stable_partition(out.begin(),out.end(),[&](auto o){return allocation.assignedTo(o);});
    if(enough){audit->preview=std::move(out);return {};}
    if(audit)audit->allocation=std::move(allocation);
    return out;
}
inline bool rewardTransition(int npc,const Task& prior,const Task& after){
    if(!prior.ready()||prior.points!=prior.goal-1||!after.valid||after.points!=0||after.reward)return false;
    static const std::map<std::string,std::pair<int,int>> thresholds{
#include "favor.inl"
    };
    static const std::set<std::pair<std::string,std::string>> edges{
#include "rewards.inl"
    };
    auto known=[&](const Task& task){
        auto it=thresholds.find(task.key);
        return it!=thresholds.end()&&it->second==std::make_pair(npc,task.goal);
    };
    return known(prior)&&known(after)&&edges.count({prior.key,after.key});
}
struct Receipt {
    Id owner=0;
    Id seed=0;
    int day=-1;
    Offer offer;
    Task task;
    std::set<Id> residents;
    std::string slot;
    bool sent=false;
    void capture(const RoomSnapshot&s,const World&w,Offer chosen,Id identity=0){
        seed=identity;
        owner=s.cat_database;day=s.game_day;offer=chosen;
        task=chosen.npc==8?Task{"discard",0,1,true,true,true,false}:w.tasks.at(chosen.npc);
        slot=w.slot;residents.clear();sent=false;
        for(auto& c:s.cats)residents.insert(c.id);
    }
    bool verified(const RoomSnapshot&s,const World&w)const{
        if(!sent||!s.in_house||s.suspended||!s.valid||s.game_day!=day||s.cat_database!=owner||
           !w.effects||w.slot!=slot||offer.npc<0||(offer.npc>=6&&offer.npc!=8))return false;
        if(offer.npc==8){
            if(!seed||task.key!="discard")return false;
        }else{
            const auto& now=w.tasks[offer.npc];
            const bool advanced=task.ready()&&now.valid&&now.key==task.key&&now.goal==task.goal&&now.points==task.points+1;
            if(!advanced&&!rewardTransition(offer.npc,task,now))return false;
        }
        std::set<Id> remaining;
        for(auto& c:s.cats){
            if(c.id==offer.cat)return false;
            if(!remaining.insert(c.id).second)return false;
        }
        auto expected=residents;
        return expected.erase(offer.cat)&&expected==remaining;
    }
};
}
