#pragma once
#include "same_day.hpp"

namespace mewkit {
// Independent of action dates. Older builds can read the settings unchanged.
struct HouseDate {
    std::string slot;
    std::filesystem::path file;
    int observed=-1,latest=-1;
    bool failed=false;
    bool paused()const{return failed||observed<latest;}
    std::string row(int day)const{return "MKDAY1 "+slot+" "+std::to_string(day)+"\n";}
    void bind(const std::filesystem::path& dir,const std::string& key,int lastAction){
        *this={};
        if(!same_day::valid(key)||dir.empty())return;
        slot=key;latest=lastAction;
        file=dir/("day-"+key+".txt");
        std::error_code ec;
        if(!std::filesystem::exists(file,ec)){failed=bool(ec);return;}
        auto raw=same_day::read(file);
        std::istringstream in(raw);
        std::string tag,name;int day;
        if(!(in>>tag>>name>>day)||day<0||day>100000000||raw!=row(day)){failed=true;return;}
        latest=std::max(latest,day);
        recorded=day;
    }
    bool record(int day){
        if(slot.empty()||day<0||day>100000000||!same_day::write(file,row(day))){
            failed=true;return false;
        }
        failed=false;observed=latest=recorded=day;return true;
    }
    void observe(int day){
        if(slot.empty())return;
        observed=day;
        if(day<0||day>100000000)failed=true;
        if(!paused()&&recorded!=day)record(day);
    }
private:
    int recorded=-1;
};
}
