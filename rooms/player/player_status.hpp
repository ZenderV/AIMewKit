#pragma once
#include "player_workflow.hpp"

namespace mewkit::workflow {
inline std::string timeoutText(Timeout why){
    return why==Timeout::Solver?"家具规划超时，已停止。请重新点击一键布置。":"等待游戏确认超时，请核对家园后重试。";
}
inline const char* label(Stage stage){
    switch(stage){
        case Stage::Read:return "读取家园";
        case Stage::Clean:return "清理便便";
        case Stage::Remains:return "处理遗体";
        case Stage::Guests:return "接纳新猫";
        case Stage::Breed:return "核对繁育方案";
        case Stage::Plan:return "规划家具";
        case Stage::Furniture:return "摆放家具";
        case Stage::Rooms:return "调整房间";
        case Stage::Surplus:return "核对富余猫";
        case Stage::Select:return "核对出征队伍";
        case Stage::Box:return "放入出征箱";
    }
    return "核对家园";
}
inline std::string target(const px::PlayerStudy& study){
    const auto& r=study.record;
    auto& h=r.history;
    if(!h.targets.slot.empty()){
        auto n=h.targets.goals.size();
        return std::string(h.active?(h.explore?"持续探索":"后期稳定期"):r.pair>=0?"等待扩房":"全 7 开荒")+
            " · 全 7"+(n?" + "+std::to_string(n)+" 项变异":"");
    }
    return std::string(r.pair>=0?"已进入稳定期":r.first>=0?"寻找合格配对":"开荒")+
        (r.twins?(study.facts.carriers?" · 全 7 + 双头":" · 等待双头供体"):" · 全 7");
}

// Expedition quality excludes harmful parts and defects. Relatedness is a
// breeding criterion, not a penalty on a fighter's displayed attributes.
inline std::string teamQuality(const RoomSnapshot& s,const Profiles& genes,const Today& a,
                               const px2::Goals* goals=nullptr){
    if(goals){
        int full=0,exact=0;
        for(auto id:a.team){
            auto c=findCat(s,id);
            if(!c||!genes.count(id)||!genes.at(id).complete)return {};
            if(genetic7(*c)!=7||!px2::acceptable(genes.at(id)))continue;
            ++full;exact+=px2::completeSides(genes.at(id),*goals);
        }
        return "高质量全 7 "+std::to_string(full)+" 只"+
            (goals->empty()?"":" · 其中全中目标 "+std::to_string(exact)+" 只");
    }
    int twins=0,plain=0;
    for(auto id:a.team){
        auto c=findCat(s,id);
        if(!c||!c->details.valid||!genes.count(id)||!genes.at(id).complete)return {};
        const auto& v=genes.at(id);
        if(genetic7(*c)!=7||birthDefects(v)||v.slots)continue;
        bool harmful=false;
        for(const auto& key:v.keys)if(key!=px::twin)if(auto part=partOf(key))
            harmful|=std::accumulate(part->delta.begin(),part->delta.end(),0)<0;
        if(!harmful)(v.has(px::twin)?twins:plain)++;
    }
    std::string text;
    auto count=[&](int n,const char* name){
        if(!n)return;
        if(!text.empty())text+=" · ";
        text+=std::string(name)+" "+std::to_string(n)+" 只";
    };
    count(twins,"高质量全 7 双头");count(plain,twins?"其他高质量全 7":"高质量全 7");
    count(int(a.team.size())-twins-plain,"其余队员");
    return text;
}
inline std::string steps(const std::string& name,std::size_t done,std::size_t total,const char* unit){
    return name+" · "+std::to_string(done)+" / "+std::to_string(total)+" "+unit;
}
template<class Click>
std::string status(const Click& r,bool pending,bool inspecting,bool confirmGive){
    const auto& f=r.flow;
    if(!r.mode)return r.result;
    if(r.starting)return r.result.empty()?"正在读取家园":r.result;
    if(r.inspectPending)return "正在打开待投送猫咪的面板";
    if(r.waiting){
        if(r.inspectId&&!inspecting)return "请重新选中待投送的猫，或点否取消";
        if(f.outing)return "等待确认，尚未入箱";
        return r.discard?"等待确认，尚未丢弃活猫":"等待确认，尚未投送";
    }
    if(pending)return "正在核对投送 · 已投送 "+std::to_string(r.given)+" 只。如有游戏对话，请先完成。";
    if(f.missingSince||r.liveWait)return "正在核对猫咪和房间资料";
    if(f.stage==Stage::Furniture&&r.pf.ready){
        const auto& plan=r.pf.plan;
        if(plan.mode=="repair")return "警告 · 家具妨碍繁育，正在收起"+f.blockers;
        if(r.initialize&&plan.mode!="storage")
            return steps(r.pf.lifting()?"收起原有家具":"全屋重摆家具",r.pf.cursor,plan.steps.size(),"步");
        return steps(plan.mode=="storage"?"摆放储藏柜":plan.mode=="withdraw"?"收回探索家具":
                     plan.mode=="new"?"摆放新增家具":plan.whole?"全屋重排家具":"调整家具",
                     r.pf.cursor,plan.steps.size(),"步");
    }
    if(f.stage==Stage::Surplus){
        return std::string(confirmGive?"核对富余猫 · 投送前逐只询问":"核对富余猫 · 已关闭投送确认")+
            " · 已投送 "+std::to_string(r.given)+" 只";
    }
    std::string text=std::string("正在")+label(f.stage);
    if(f.total&&(f.stage==Stage::Guests||f.stage==Stage::Rooms||f.stage==Stage::Box))
        return steps(text,f.done,f.total,"只");
    if(!f.goal.empty()&&(f.stage==Stage::Breed||f.stage==Stage::Select))text+=" · "+f.goal;
    return text;
}

template<class Click>
std::string summary(const Click& r,const std::string& msg){
    const auto& f=r.flow;
    std::string text=msg;
    if(!f.complete&&f.stage!=Stage::Read){
        if(f.stage==Stage::Furniture&&r.pf.ready)
            text+="\n"+steps("家具已确认",r.pf.cursor,r.pf.plan.steps.size(),"步");
        else text+="\n操作阶段 · "+std::string(label(f.stage));
    }
    std::string counts;
    auto add=[&](std::size_t n,const char* name,const char* unit){
        if(!n)return;
        if(!counts.empty())counts+=" · ";
        counts+=std::string(name)+" "+std::to_string(n)+" "+unit;
    };
    add(f.waste,"清便","处");add(r.cleared,"处理遗体","只");add(f.admitted,"新猫入屋","只");
    add(r.moved.size(),"调整家具","件");add(f.shifted,"调房","次");
    add(r.given,"投送","只");add(r.discarded,"丢弃活猫","只");add(f.boxed,"已入箱","只");
    if(!counts.empty())text+="\n"+counts;
    if(!f.deliveryNote.empty())text+="\n"+f.deliveryNote;
    if(f.complete&&f.outing&&!f.quality.empty())text+="\n"+f.quality;
    if(r.unplaced>0&&!f.outing)text+="\n房外仍有 "+std::to_string(r.unplaced)+" 只，请手动核对";
    if(!f.blockers.empty())text+=std::string("\n提醒 · ")+(f.repaired?"已收起影响繁育的":"请核对影响繁育的")+f.blockers;
    if(!f.notice.empty())text+="\n家具提醒 · "+f.notice;
    return text;
}
} // namespace mewkit::workflow
