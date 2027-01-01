#include "pf_input.hpp"
#include "pf_targets.hpp"
#include "pf_whole.hpp"

extern "C" __declspec(dllexport) const char* aimewkit_puref(const char* packet) noexcept {
    using namespace puref;
    static thread_local string response;
    try {
        Home home=parse(packet);
        Problem p=targets(home);
        double before=p.score(p.now), upper=optimize(home,p,relaxed(home)).first;
        double usage=upper?min(1.,before/upper):1.;
        require(before<=upper+1e-7,"invalid furniture bound");
        bool global=max(before,usage)+eps<.90;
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
