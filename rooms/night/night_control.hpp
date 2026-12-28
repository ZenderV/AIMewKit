#pragma once
#include "auto_night.hpp"
#include "replace_file.hpp"
#include <sstream>

// One staged run, one local client. The render thread is the sole consumer.
// A client can shorten a batch, but never extend autoplay.txt or restart it.
namespace mewkit::overnight {
struct Control {
    std::string session,reason="ok";
    int until=-1,ack=0;
    ULONGLONG poll=0,publish=0,start=0;
    bool init(std::istream& f,Run& r,const std::string& profile,ULONGLONG now){
        std::string tag,key,id,mode,end,extra;
        int day;
        if(!lab::staged||lab::fault||!lab::matched||r.step!=Step::House||
           !(f>>tag>>key>>id>>day>>mode>>end)||tag!="MKT1"||key.size()!=32||
           key.find_first_not_of("0123456789abcdef")!=std::string::npos||
           profile!=id||r.day!=day||(mode!="auto"&&mode!="step")||end!="END"||
           (f>>extra)||!f.eof())return false;
        session=key;start=now;r.held=mode=="step";r.turbo=true;
        return true;
    }
    void boundary(Run& r){
        if(until==r.day&&r.step==Step::House&&r.day.load()!=r.last.load()){
            until=-1;r.held=true;
        }
    }
    bool command(std::istream& f,Run& r,ULONGLONG now){
        std::string key,verb,end,extra;
        int seq,n;
        if(session.empty()||!r.active()||!(f>>key>>seq>>verb>>n>>end)||
           key!=session||seq!=ack+1||end!="END"||(f>>extra)||!f.eof())return false;
        if(verb=="stop"&&!n){r.step=Step::Stopped;reason="client-stop";}
        else if(verb=="pause"&&!n&&!r.held){until=r.day+1;}
        else if((verb=="go"||verb=="step")&&r.held&&r.step==Step::House&&
                lab::matched&&!lab::fault&&((verb=="go"&&!n)||(verb=="step"&&n>=1&&n<=365&&
                (r.untilSeven()||r.day+n<=r.last)))){
            until=n?r.day+n:-1;r.since=now;r.held=false;
        }else return false;
        ack=seq;publish=0;return true;
    }
    bool tick(Run& r,const std::filesystem::path& dir,ULONGLONG now){
        if(session.empty())return true;
        if(now>=poll&&r.active()){
            poll=now+80;
            std::ifstream input(dir/"turbo.cmd");
            if(input)command(input,r,now);
        }
        if(now<publish&&!r.finished())return true;
        if(publish==~ULONGLONG(0))return true;
        const char* states[]={"off","house","request","events","complete","stopped"};
        auto phase=r.step.load();
        const bool terminal=phase==Step::Stopped||phase==Step::Complete;
        if(phase==Step::Stopped&&reason=="ok")reason="native-stop";
        const char* state=terminal?states[int(phase)]:r.held?"paused":
            r.rewardNpc>=0?"reward":states[int(phase)];
        auto tmp=dir/"turbo.part";
        std::ofstream out(tmp,std::ios::trunc);
        out<<session<<" "<<ack<<" "<<state<<" "<<r.day<<" "<<r.last<<" "<<r.events<<" "
           <<r.rewardNpc<<" "<<r.speech<<" "<<now-start<<" "<<(terminal||r.held?reason:blockName(r.block.load()))<<" "<<until<<"\n";
        out.close();
        if(!out||!storage::replaceClosed(tmp,dir/"turbo.state"))return false;
        publish=terminal?~ULONGLONG(0):now+250;
        return true;
    }
};
inline Control control;
}
