#pragma once
#include "assistant.hpp"
#include <filesystem>
#include <fstream>
#include <sstream>

namespace mewkit::origin {
struct Signature {
    std::array<int,7> stats{};
    std::map<std::string,int> skills;
    bool matches(const Cat& c,const Genes& g)const{
        for(int i=0;i<7;++i)if(c.details.genetic[i]!=stats[i])return false;
        return skills==g.skills;
    }
    bool read(std::istream& src){
        for(int& value:stats)if(!(src>>value)||value<1||value>7)return false;
        int n;if(!(src>>n)||n<0||n>6)return false;
        const std::string digits="0123456789abcdef";
        int passive=0;
        for(int i=0;i<n;++i){
            std::string encoded,key;int level;
            if(!(src>>encoded>>level)||encoded.size()%2||encoded.size()<6||encoded.size()>304)return false;
            for(size_t j=0;j<encoded.size();j+=2){
                auto a=digits.find(encoded[j]),b=digits.find(encoded[j+1]);
                if(a>=16||b>=16)return false;
                int code=int(a*16+b);if(code<32||code>126)return false;
                key+=char(code);
            }
            if(key.rfind("P/",0)==0){if(level<1||level>2)return false;++passive;}
            else if(key.rfind("A/",0)!=0||level!=1)return false;
            if(!skills.emplace(key,level).second)return false;
        }
        return passive<=2&&n-passive<=4;
    }
};
struct Trace {
    std::string note;
    std::map<Id,std::string> labels;
    std::map<Id,std::string> sources;
    std::string label(Id id)const{
        auto it=labels.find(id);return it==labels.end()?std::string():it->second;
    }
};
struct Card {
    Id id=0,seed=0;
    int day=0;
    std::string profile;
    Signature original,custom;
    bool invalid=false;
    static Card parse(const std::string& value,const std::string& slot){
        std::istringstream src(value);
        Card next,bad;bad.invalid=true;
        std::string version,end,extra;
        if(value.size()>4096||!(src>>version>>next.profile>>next.day>>next.id>>next.seed)||
           version!="MKORIGIN1"||next.profile!=slot||slot.empty()||next.day<3||!next.id||next.id>INT64_MAX||
           !next.seed||next.seed==UINT64_MAX||!next.original.read(src)||!next.custom.read(src)||
           !(src>>end)||end!="END"||(src>>extra)||
           (next.original.stats==next.custom.stats&&next.original.skills==next.custom.skills))return bad;
        return next;
    }
    Trace trace(const RoomSnapshot& s,const World& w,const Profiles& known)const{
        Trace result;
        if(invalid){result.note="来猫试验来源文件无效，未作标记";return result;}
        if(!id||profile!=w.slot||s.game_day<day||!s.valid||!s.in_house||s.suspended)return result;
        result.note="来猫试验   未能核对 #"+std::to_string(id)+" 的身份、遗传值和技能。暂不标记后代。";
        const Cat* source=nullptr;
        for(auto& cat:s.cats)if(cat.id==id){if(source)return result;source=&cat;}
        if(!source||!source->details.valid||!source->parents.valid||source->parents.ids[0]||source->parents.ids[1]||
           !known.count(id)||!known.at(id).complete||known.at(id).seed!=seed)return result;
        auto& g=known.at(id);
        bool edited=custom.matches(*source,g);
        if(!edited&&!original.matches(*source,g))return result;
        // The game assigns increasing IDs. Missing and inconsistent links are
        // not evidence of descent, including the same cat number on another save.
        std::map<Id,int> distance{{id,0}};
        for(auto& [child,parents]:w.family){
            auto a=parents[0],b=parents[1];
            if(child<=id||!a||!b||a==b||a>=child||b>=child)continue;
            int depth=INT_MAX;
            for(auto parent:parents)if(distance.count(parent))depth=std::min(depth,1+distance.at(parent));
            if(depth!=INT_MAX)distance[child]=depth;
        }
        std::string kind=edited?"定制来猫":"原始来猫";
        result.labels[id]=kind;
        for(auto& c:s.cats)if(c.id!=id&&distance.count(c.id)&&c.parents.valid&&w.family.at(c.id)==c.parents.ids&&
                known.count(c.id)&&known.at(c.id).complete&&!known.at(c.id).dead){
            result.labels[c.id]=kind+"后代   "+std::to_string(distance.at(c.id))+" 代";
        }
        result.note="来猫试验   #"+std::to_string(id)+" 与"+kind+"记录一致，名单内后代 "+
            std::to_string(result.labels.size()-1)+" 只。仅表示谱系关系。";
        return result;
    }
};
struct Book {
    std::vector<Card> cards;
    bool invalid=false;
    bool preparing=false;
    int start=0,minimum=0;
    bool trial()const{return invalid||preparing||!cards.empty();}
    static Book parse(const std::string& text,const std::string& slot){
        Book next,bad;bad.invalid=true;
        if(text.rfind("MKBATCH",0)==0){
            bad.preparing=next.preparing=true;
            if(text.size()>256)return bad;
            std::istringstream src(text);
            std::string version,profile,ticket,end,extra;
            if(!(src>>version>>profile>>next.start>>next.minimum>>ticket>>end)||version!="MKBATCH1"||
               profile!=slot||slot.empty()||next.start<3||next.start==INT_MAX||next.minimum<2||next.minimum>4||
               ticket.size()!=20||ticket.find_first_not_of("0123456789abcdef")!=std::string::npos||
               end!="END"||(src>>extra))return bad;
            return next;
        }
        if(text.size()>65536)return bad;
        if(text.rfind("MKORIGINS2 ",0)!=0){
            auto card=Card::parse(text,slot);
            if(card.invalid)return bad;
            next.cards.push_back(card);
            return next;
        }
        std::istringstream src(text);
        std::string key,extra,line;
        int count;
        if(!(src>>key>>count)||count<1||count>16||!std::getline(src,line)||line!="")return bad;
        for(int i=0;i<count;++i){
            std::string value;
            for(int j=0;j<4;++j){
                if(!std::getline(src,line))return bad;
                value+=line+"\n";
            }
            auto c=Card::parse(value,slot);
            if(c.invalid)return bad;
            for(auto& old:next.cards)if(c.day<=old.day||c.id<=old.id||c.seed==old.seed)return bad;
            next.cards.push_back(c);
        }
        if(!(src>>key)||key!="DONE"||(src>>extra))return bad;
        return next;
    }
    static Book load(const std::filesystem::path& dir,const std::string& slot){
        if(slot.empty())return {};
        auto path=dir/("origin-"+slot+".txt");
        std::error_code ec;
        if(!std::filesystem::exists(path,ec)&&!ec)return {};
        std::ifstream src(path,std::ios::binary);
        std::string buf(65537,'\0');src.read(buf.data(),buf.size());
        if(!src.eof()||src.bad()||src.gcount()>65536)return parse("",slot);
        buf.resize(size_t(src.gcount()));
        return parse(buf,slot);
    }
    Trace trace(const RoomSnapshot& s,const World& w,const Profiles& known)const{
        Trace result;
        if(invalid){result.note="来猫试验来源文件无效，未作标记";return result;}
        if(preparing){
            result.note="原生来猫数量试验   第 "+std::to_string(start+1)+" 天   预约至少 "+std::to_string(minimum)+" 只。";
            if(s.game_day==start)result.note+="请手动过夜。";
            else if(s.game_day==start+1)result.note+="保留屋外名单，退出后核对副本。";
            else result.note+="日期不符，请检查试验副本。";
            return result;
        }
        int checked=0,seen=0;
        for(auto& card:cards){
            auto line=card.trace(s,w,known);
            if(cards.size()==1)result.note=line.note;
            if(line.note.empty())continue;
            ++seen;
            if(line.labels.empty())continue;
            ++checked;
            auto id="#"+std::to_string(card.id);
            for(auto& [cat,label]:line.labels){
                auto& sources=result.sources[cat];
                auto& tag=result.labels[cat];
                if(!tag.empty()){tag+=" / ";sources+=", ";}
                tag+=label;
                if(cards.size()>1)tag+=" ("+id+")";
                sources+=id;
            }
        }
        if(cards.size()>1&&seen)result.note="来猫试验   已核对 "+std::to_string(checked)+
            " / "+std::to_string(seen)+" 只来猫，名单标记 "+std::to_string(result.labels.size())+
            " 只。未核对的血线不标记。仅表示谱系关系。";
        return result;
    }
};
}
