#pragma once
#include <windows.h>
#include <array>
#include <filesystem>
#include <string>
#include <cstdint>
#include <cstring>

namespace mewkit::campaign {
inline bool knownSlot(const std::string& s){
    return s=="steamcampaign01"||s=="steamcampaign02"||s=="steamcampaign03";
}
// The v19 portrait record begins with version and the generated cat's seed.
// The rest can change as the portrait acquires mutations. Never use the
// global random stream or a live DB address as a permanent identity.
inline std::string key(const std::string& slot,const void* data,int size){
    if(!data||size!=12||!knownSlot(slot))return {};
    const auto bytes=static_cast<const unsigned char*>(data);
    std::uint32_t version=0;std::uint64_t seed=0;
    std::memcpy(&version,bytes,4);std::memcpy(&seed,bytes+4,8);
    if(version!=19||!seed||seed==UINT64_MAX)return {};
    const char hex[]="0123456789abcdef";
    auto result=slot+"-";
    for(int i=4;i<12;++i){result+=hex[bytes[i]>>4];result+=hex[bytes[i]&15];}
    return result;
}
template<class T> inline T number(const unsigned char* ptr){
    T v;std::memcpy(&v,ptr,sizeof(v));return v;
}
// PC v19 LZ4 blocks start with a length and a literal run containing
// version and seed. Check every run's bounds without expanding cat data.
inline bool sameCat(const void* blob,int n,std::uint64_t seed){
    if(!blob||n<18||n>70000||!seed||seed==UINT64_MAX)return false;
    auto data=static_cast<const unsigned char*>(blob);
    auto size=number<std::uint32_t>(data);
    if(size<700||size>65536)return false;
    int pos=4,written=0;
    auto length=[&](int len){
        if(len!=15)return len;
        while(pos<n){
            auto v=data[pos++];len+=v;
            if(v!=255)return len;
        }
        return -1;
    };
    while(pos<n){
        auto token=data[pos++];
        int literals=length(token>>4);
        if(literals<0||literals>n-pos||literals>int(size)-written)return false;
        if(!written&&(literals<12||number<std::uint32_t>(data+pos)!=19||
           number<std::uint64_t>(data+pos+4)!=seed))return false;
        pos+=literals;written+=literals;
        if(pos==n)return written==size;
        if(n-pos<2)return false;
        auto back=number<std::uint16_t>(data+pos);pos+=2;
        if(!back||back>written)return false;
        int match=length(token&15);
        if(match<0||match+4>int(size)-written)return false;
        written+=4+match;
    }
    return false;
}
#ifdef MK_PLAYER
// Use the same source in the initial lookup and the fresh, single-statement
// roster proof. A malformed or duplicate portrait must never select another id.
inline const char* playerIdentitySql(){
    return "SELECT 0,CASE WHEN length(CAST(data AS BLOB))<700 THEN 2 ELSE 0 END,"
           "CASE WHEN length(CAST(data AS BLOB)) BETWEEN 700 AND 65536 THEN substr(CAST(data AS BLOB),1,12) "
           "WHEN length(CAST(data AS BLOB))<700 THEN CAST(data AS BLOB) END "
           "FROM files WHERE key='save_file_cat' AND length(CAST(data AS BLOB))>0 "
           "UNION ALL SELECT 0,1,CASE WHEN typeof(data)='blob' AND length(data)<=70000 THEN data END "
           "FROM cats WHERE key=1 AND NOT EXISTS (SELECT 1 FROM files WHERE key='save_file_cat' "
           "AND length(CAST(data AS BLOB))>0) ";
}
inline std::string identityKey(const std::string& slot,int source,const void* blob,int size){
    if(source==0)return key(slot,blob,size);
    if((source!=1&&source!=2)||!blob||size<18||size>70000)return {};
    auto data=static_cast<const unsigned char*>(blob);
    int pos=5;
    if((data[4]>>4)==15){
        while(pos<size&&data[pos++]==255){}
    }
    if(size-pos<12||!sameCat(blob,size,number<std::uint64_t>(data+pos+4)))return {};
    return key(slot,data+pos,12);
}
#endif
struct Morning {
    std::int64_t day=-1,latest=-1,mercy=-1;
    bool matches(int today,std::uint64_t id)const{
        return today>=3&&today==day&&latest>0&&std::uint64_t(latest)==id&&mercy==0;
    }
};
#ifdef MK_PLAYER
inline std::string saveName(const std::string& raw){
    auto pos=raw.find_last_of("\\/");
    auto name=raw.substr(pos==std::string::npos?0:pos+1);
    for(auto& c:name)if(c>='A'&&c<='Z')c+=32;
    if(name.size()!=19||name.substr(15)!=".sav"||!knownSlot(name.substr(0,15)))return {};
    return name;
}
// Prefer the file the game has already opened. Do not search other accounts
// or guess a campaign from modification times.
inline std::filesystem::path savePath(const std::string& name,const std::string& opened,const std::string& root){
    namespace fs=std::filesystem;
    if(name.size()!=19||name.substr(15)!=".sav"||!knownSlot(name.substr(0,15)))return {};
    auto decode=[](const std::string& raw)->fs::path{
        if(raw.empty()||raw.find('\0')!=std::string::npos)return {};
        for(UINT cp:{UINT(CP_UTF8),UINT(CP_ACP)}){
            int n=MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,raw.data(),int(raw.size()),nullptr,0);
            if(!n)continue;
            std::wstring path(n,0);
            if(MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,raw.data(),int(raw.size()),path.data(),n)==n)return fs::path(path);
        }
        return {};
    };
    auto actual=decode(opened).lexically_normal();
    if(!opened.empty()&&(actual.empty()||saveName(opened)!=name))return {};
    if(actual.is_absolute())return actual.parent_path()/name;
    auto dir=decode(root).lexically_normal();
    if(!dir.is_absolute())return {};
    while(!dir.has_filename()&&dir!=dir.root_path())dir=dir.parent_path();
    auto savedir=_wcsicmp(dir.filename().c_str(),L"saves")==0?dir:dir/L"saves";
    if(actual.has_parent_path()){
        if(actual.has_root_name()||actual.has_root_directory())return {};
        auto rel=actual.parent_path();
        for(const auto& part:rel)if(part==L"..")return {};
        if(_wcsicmp(rel.begin()->c_str(),L"saves")==0)rel=rel.lexically_relative(*rel.begin());
        savedir/=rel;
    }
    return (savedir/name).lexically_normal();
}
#endif
struct Reader {
    mutable std::string issue;
#ifdef MK_PLAYER
    mutable bool founder=false;
#endif
    struct Db;struct Statement;
    // Resolve only the system DLL. No new game-side dependency or access
    // to the engine's connection. Resolve at first valid house snapshot.
    HMODULE module=LoadLibraryExW(L"winsqlite3.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    template<typename T> T proc(const char* name){
        return module?reinterpret_cast<T>(GetProcAddress(module,name)):nullptr;
    }
    using Open=int(*)(const char*,Db**,int,const char*);
    using Close=int(*)(Db*);
    using Prepare=int(*)(Db*,const char*,int,Statement**,const char**);
    using Step=int(*)(Statement*);
    using Column=const void*(*)(Statement*,int);
    using Bytes=int(*)(Statement*,int);
    using Readonly=int(*)(Db*,const char*);
    using Integer=std::int64_t(*)(Statement*,int);
    Integer integer=proc<Integer>("sqlite3_column_int64");
    Bytes type=proc<Bytes>("sqlite3_column_type");
    Open open=proc<Open>("sqlite3_open_v2");
    Close close=proc<Close>("sqlite3_close");
    Prepare prepare=proc<Prepare>("sqlite3_prepare_v2");
    Step step=proc<Step>("sqlite3_step"),finish=proc<Step>("sqlite3_finalize");
    Column column=proc<Column>("sqlite3_column_blob");
    Bytes bytes=proc<Bytes>("sqlite3_column_bytes");
    Readonly readonly=proc<Readonly>("sqlite3_db_readonly");
#ifdef MK_PLAYER
    using Busy=int(*)(Db*,int);
    Busy busy=proc<Busy>("sqlite3_busy_timeout");
#endif
    Morning morning(Db* db)const{
        if(!integer||!type)return {};
        Statement *q=nullptr;
        Morning result;
        const char* sql="SELECT max(CASE key WHEN 'current_day' THEN data END),"
          "(SELECT max(key) FROM cats),max(CASE key WHEN 'generated_mercy_strays_today' THEN data END) "
          "FROM properties WHERE key IN ('current_day','generated_mercy_strays_today','house_night','on_adventure') "
          "HAVING count(*)=4 AND count(DISTINCT key)=4 AND count(CASE WHEN typeof(data)='integer' THEN 1 END)=4 "
          "AND max(CASE WHEN key IN ('house_night','on_adventure') THEN abs(data) END)=0";
        if(prepare(db,sql,-1,&q,nullptr)==0&&q&&step(q)==100&&type(q,0)==1&&type(q,1)==1&&type(q,2)==1)
            result={integer(q,0),integer(q,1),integer(q,2)};
        if(q)finish(q);
        return result;
    }
    bool available(const std::filesystem::path& file,const std::string& slot,bool allowEmptyJournal=false)const{
        issue="sqlite-unavailable";
        if(!open||!close||!prepare||!step||!finish||!column||!bytes||!readonly||!knownSlot(slot))return {};
        issue="path-invalid";
        if(!file.is_absolute()||file.filename().u8string()!=slot+".sav")return {};
        std::error_code ec;
        issue="file-missing-or-denied";
        if(!std::filesystem::is_regular_file(file,ec)||ec)return {};
        for(auto suffix:{L"-wal",L"-shm",L"-journal"}){
            auto side=file;side+=suffix;
            issue="sqlite-sidefile";
            if(std::filesystem::exists(side,ec)){
                // SQLite may retain a zero-length rollback file after commit.
                // Only identity reads can accept this. Never ignore a WAL.
                if(allowEmptyJournal&&std::wcscmp(suffix,L"-journal")==0&&
                   std::filesystem::is_regular_file(side,ec)&&!ec&&std::filesystem::file_size(side,ec)==0&&!ec)continue;
                return false;
            }
            if(ec)return false;
        }
        issue="";
        return true;
    }
    std::string read(const std::filesystem::path& file,const std::string& slot,Morning* visitor=nullptr,bool allowEmptyJournal=false)const{
        if(visitor)*visitor={};
#ifdef MK_PLAYER
        founder=false;
#endif
        if(!available(file,slot,allowEmptyJournal))return {};
        issue="sqlite-open";
        Db* db=nullptr;
        std::string result;
        if(open(file.u8string().c_str(),&db,1,nullptr)==0&&db&&readonly(db,"main")==1){
            issue="portrait-missing";
            Statement* query=nullptr;
#ifdef MK_PLAYER
            if(allowEmptyJournal&&integer){
                if(busy)busy(db,15);
                auto rc=prepare(db,playerIdentitySql(),-1,&query,nullptr);
                if(rc||!query)issue="identity-prepare-"+std::to_string(rc);
                else if((rc=step(query))==100){
                    int source=int(integer(query,1));
                    founder=source==1;
                    issue=founder?"founder-format":"portrait-format";
                    result=identityKey(slot,source,column(query,2),bytes(query,2));
                    rc=step(query);
                    if(rc!=101){issue="identity-extra-"+std::to_string(rc);result.clear();}
                }else issue=rc==101?"identity-absent":"identity-step-"+std::to_string(rc);
            }else
#endif
            {
            const char* sql="SELECT substr(data,1,12) FROM files WHERE key='save_file_cat' "
                            "AND typeof(data)='blob' AND length(data) BETWEEN 700 AND 65536 LIMIT 2";
            if(prepare(db,sql,-1,&query,nullptr)==0&&query&&step(query)==100){
                issue="portrait-format";
                auto ptr=column(query,0);
                result=key(slot,ptr,bytes(query,0));
                if(step(query)!=101)result.clear();
            }
            }
            if(query)finish(query);
            if(visitor&&!result.empty())*visitor=morning(db);
        }
        if(db)close(db);
        if(!result.empty())issue="";
        return result;
    }
};
struct Cache {
    std::string slot,profile;
    Morning arrival;
    std::uintptr_t db=0;
    int day=-1;
    unsigned menu=0;
    std::uint64_t retry=0;
    template<class Fetch> std::string resolve(std::string base,std::uintptr_t owner,int today,unsigned generation,
                                               std::uint64_t now,Fetch fetch){
        if(!knownSlot(base)||!owner||today<0){*this={};return {};}
        if(slot!=base||db!=owner||day!=today||menu!=generation){
            *this={};slot=base;db=owner;day=today;menu=generation;
        }
        if(profile.empty()&&now>=retry){
            retry=now+1000;
            profile=fetch();
            if(profile.size()!=base.size()+17||profile.rfind(base+"-",0)!=0||
               profile.find_first_not_of("0123456789abcdef",base.size()+1)!=std::string::npos)profile.clear();
        }
        return profile;
    }
};
}
