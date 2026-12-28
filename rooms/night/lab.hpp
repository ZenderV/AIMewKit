#pragma once
#include <windows.h>
#include <filesystem>
#include <string>
#include <atomic>

namespace mewkit::lab {
// A command line or a launcher marker can request a probe, never establish
// that an alternate directory exists or that Steam excludes it from sync.
inline bool requested(std::wstring cmd,bool marked){
    if(marked)return true;
    for(auto& ch:cmd)if(ch>=L'A'&&ch<=L'Z')ch+=L'a'-L'A';
    return cmd.find(L"_mewkitlab")!=std::wstring::npos;
}
inline bool diagnostic(){
    static const bool value=requested(GetCommandLineW(),GetEnvironmentVariableW(L"MEWKIT_LAB_PROBE",nullptr,0)>0);
    return value;
}
// Set only at native argument processing, before the first slot preview.
// Once an inconsistency is observed this process cannot resume automation.
inline std::atomic<bool> staged{false},fault{false},matched{false};
inline std::filesystem::path workspace;
inline std::string rootName,profile;
inline bool probe(){return diagnostic()&&(!staged.load()||fault.load());}
// After a night the controller may be empty. The workspace needs a fresh
// house snapshot before mkLabProbe can verify the reopened database and
// mkSlot can recover its profile. Polling alone never authorizes actions.
inline bool needsHousePoll(bool requestedByPanel){
    return requestedByPanel||(staged.load()&&!fault.load());
}
inline bool exact(const std::string& root,const std::string& file,const std::string& opened){
    return !root.empty()&&root==rootName&&file=="steamcampaign02.sav"&&opened==root+"saves/"+file;
}
inline std::filesystem::path uiFolder(const std::filesystem::path& normal){
    if(staged.load())return workspace/L"assistant";
    return normal;
}
inline const char* classify(const std::string& root){
    if(root.empty())return "unavailable";
    if(root.find("_MewKitLab")!=std::string::npos)return "suffix-present";
    auto end=root.find_last_not_of("/\\");
    if(end==std::string::npos)return "other";
    auto start=root.find_last_of("/\\",end)+1;
    if(end+1-start==17&&root.find_first_not_of("0123456789",start)>end)return "account-shaped";
    return "other";
}
inline std::filesystem::path storage(const std::filesystem::path& base,bool isolated){
    return isolated?base/L"MewKitLab":base;
}
}
