#include "pf_input.hpp"
#include "pf_targets.hpp"
#include "pf_whole.hpp"

extern "C" __declspec(dllexport) const char* aimewkit_puref(const char* packet) noexcept {
    using namespace puref;
    static thread_local string response;
    try {
        Home home=parse(packet);
        Problem p=targets(home);
        auto supply=relaxed(home);
        auto usageOf=[](double score,double limit){return limit?min(1.,score/limit):1.;};
        double before=p.score(p.now), upper=optimize(home,p,supply).first;
        double usage=usageOf(before,upper);
        require(before<=upper+1e-7,"invalid furniture bound");
        auto below=[&](const Problem& goal) {
            double score=goal.score(goal.now);
            return score+eps<.90 && usageOf(score,optimize(home,goal,supply).first)+eps<.90;
        };
        bool global=max(before,usage)+eps<.90;
        if(home.lab>=0) {
            // Independent review, shared floors and inventory. Only the joint
            // objective may choose a layout or authorize any actual moves.
            int i=home.key(home.lab,E);
            Problem regular=p,lab=p;
            regular.order.erase(std::find(regular.order.begin(),regular.order.end(),i));
            lab.order={i};
            lab.total=p.basic[i]+p.need[i];
            regular.total-=lab.total;
            global=below(lab)||below(regular);
        }
        Result result=plan(home,p,global,upper);
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out<<std::setprecision(17)<<result.mode<<" "<<before<<" "<<upper<<" "<<usage<<"\n";
        for(double v:p.now) out<<v<<" ";
        out<<"\n";
        for(double v:p.need) out<<v<<" ";
        out<<"\n";
        out<<result.after<<"\n";
        if(result.status.empty()) out<<"-\n";
        else out<<result.status<<" "<<result.attempts<<" "<<result.localScore<<" "<<result.wholeScore
                <<" "<<result.used<<" "<<result.localOps<<" "<<result.wholeOps<<"\n";
        for(auto m:result.moves) {
            const auto& room=home.rooms[m.room];
            out<<room.name<<" "<<home.catalog[m.id].name<<" ";
            if(m.store()) out<<m.index;
            else out<<m.at%room.stride()<<" "<<m.at/room.stride();
            out<<"\n";
        }
        response=out.str();
    } catch(const std::exception& error) {
        response=string("error ")+error.what();
    } catch(...) {response="error native furniture failure";}
    return response.c_str();
}
