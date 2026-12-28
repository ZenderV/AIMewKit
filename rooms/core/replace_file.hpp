#pragma once
#include <windows.h>
#include <filesystem>

namespace mewkit::storage {
// Only retry publication of an already closed file. Never repeat the
// underlying game action or truncate the last confirmed file on failure.
template<class Publish,class Wait>
inline bool publishWithRetry(Publish publish,Wait wait){
    for(unsigned attempt=0;;++attempt){
        const DWORD error=publish();
        if(error==ERROR_SUCCESS)return true;
        if(attempt==2||(error!=ERROR_ACCESS_DENIED&&error!=ERROR_SHARING_VIOLATION&&
                        error!=ERROR_LOCK_VIOLATION)){
            SetLastError(error);
            return false;
        }
        wait(3u*(attempt+1));
    }
}
inline bool replaceClosed(const std::filesystem::path& temp,const std::filesystem::path& dest){
    return publishWithRetry([&]()->DWORD{
        if(MoveFileExW(temp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            return ERROR_SUCCESS;
        const auto error=GetLastError();
        return error?error:ERROR_GEN_FAILURE;
    },[](DWORD ms){Sleep(ms);});
}
}
