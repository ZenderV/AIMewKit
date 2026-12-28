namespace {
// The journal stores IDs and observed values only. It never infers that a skill
// was inherited solely because the same ID occurs on a parent and a kitten.
struct MKJournal {
    std::string slot;
    bool failed=false;
    std::vector<std::string> entries;
    std::set<std::string> recent,observed;
    int day=-1;
    struct Previous {
        std::set<std::string> traits;
        std::map<std::string,int> skills;
        std::array<mewkit::Id,2> parents{};
        bool retired=false,defended=false;
        int injuries=0,day=-1,aging=0;
    };
    std::map<mewkit::Id,Previous> residents;
    int latestDay=-1;
    void ingest(const std::string& line){
        if(line.empty()||line.size()>600)return;
        entries.push_back(line);recent.insert(line);
        if(entries.size()>512){
            recent.erase(entries.front());entries.erase(entries.begin());
        }
    }
    std::filesystem::path path()const{return MKSettings().parent_path()/("diary-"+slot+".txt");}
    void bind(){
        if(slot==slotName)return;
        *this={};slot=slotName;
        if(slot.empty()||!mkPersistent())return;
        std::ifstream file(path(),std::ios::binary);
        if(!file)return;
        file.seekg(0,std::ios::end);
        const auto len=file.tellg();
        if(len>std::streampos(192*1024))file.seekg(-192*1024,std::ios::end);else file.seekg(0);
        std::string line;
        if(len>std::streampos(192*1024))std::getline(file,line);
        while(std::getline(file,line))ingest(line);
    }
    void add(int when,const std::string& label){
        if(mkDate.paused())return;
        bind();
        if(slot.empty()||when<0||failed)return;
        auto line=std::to_string(when)+"    "+label;
        if(recent.count(line)||line.size()>600||line.find_first_of("\r\n")!=std::string::npos)return;
        if(day!=when){observed.clear();day=when;}
        if(!observed.insert(line).second)return;
        if(mkPersistent()){
            std::ofstream file(path(),std::ios::binary|std::ios::app);
            file<<line<<"\n";file.close();
            if(!file){failed=true;return;}
        }
        ingest(line);
    }
    void observe(const roomcats::RoomSnapshot& s,const mewkit::Profiles& known,const mewkit::Watch& watch){
        bind();
        if(!s.valid||!s.in_house||s.suspended||slot.empty()||!s.cat_database||s.cat_database!=profileDb||failed)return;
        if(day!=s.game_day){observed.clear();day=s.game_day;}
        if(latestDay>s.game_day)residents.clear();
        latestDay=s.game_day;
        for(auto it=residents.begin();it!=residents.end();)
            if(day-it->second.day>60)it=residents.erase(it);else ++it;
        for(auto& c:s.cats){
            auto i=known.find(c.id);
            if(i==known.end()||!i->second.complete||!c.details.valid)continue;
            auto id="#"+std::to_string(c.id);
            auto& g=i->second;
            if(g.dead){
                if(residents.erase(c.id))add(day,"确认死亡 "+id);
                continue;
            }
            if(c.parents.valid){
                auto& old=residents[c.id];
                if(old.day>=0&&old.parents==c.parents.ids){
                    if(!old.retired&&g.retired)add(day,"新增退休记录 "+id);
                    if(!old.defended&&g.defended)add(day,"新增守家履历 "+id);
                    if(old.aging!=2&&g.aging==2)add(day,"进入老年 "+id);
                    if(g.injuries!=old.injuries)
                        add(day,"伤势变化 "+id+"   "+std::to_string(old.injuries)+" → "+std::to_string(g.injuries));
                    for(auto& key:g.keys){
                        bool skill=g.skills.count(key);
                        if(!old.traits.count(key))add(day,"新观察到 "+id+"   "+key+"   "+MKTitle(key));
                        else if(skill&&old.skills.count(key)&&g.skills.at(key)!=old.skills.at(key))
                            add(day,"技能等级变化 "+id+"   "+key+"   "+std::to_string(old.skills.at(key))+" → "+std::to_string(g.skills.at(key)));
                        else if(old.day!=day&&watch.goals.count(key))
                            add(day,"复查仍有 "+id+"   "+key+"   上次第 "+std::to_string(old.day)+" 天");
                    }
                    for(auto& key:old.traits)if(!g.has(key))
                        add(day,"本次未见 "+id+"   "+key+"   "+MKTitle(key));
                }
                old={g.keys,g.skills,c.parents.ids,g.retired,g.defended,g.injuries,day,g.aging};
            }
            if(c.details.age>=0&&c.details.age<=1&&c.parents.valid&&c.parents.ids[0]&&c.parents.ids[1]){
                std::string values;
                for(int v:c.details.genetic)values+=std::to_string(v)+" ";
                std::string child="幼猫 "+id+"   双亲 #"+std::to_string(c.parents.ids[0])+" / #"+std::to_string(c.parents.ids[1])+"   遗传 "+values;
                add(day,child);
                for(auto& key:g.keys){
                    auto label="幼猫 "+id+"   "+key;
                    if(key.rfind("P/",0)==0&&g.skills.count(key))label+="   等级 "+std::to_string(g.skills.at(key));
                    add(day,label);
                }
            }
            if(s.pipe&&c.location==s.pipe)add(day,"投送管道中 "+id+"   留意过夜进食");
            else if(c.location_key.empty())add(day,"房外或未分配 "+id);
            for(auto& key:watch.goals)if(i->second.has(key))
                add(day,"目标 "+id+"   "+key);
        }
    }
} mkJournal;
}
