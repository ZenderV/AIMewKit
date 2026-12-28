#pragma once
#include "native_args.hpp"
#include "lab.hpp"

namespace mewkit::startup {
using Args=std::vector<std::string>;

// Stock 1.1.21239 at 9B91C6..9B9648 consumes all remaining tokens for
// an uncounted -modpaths group. Give our path its own bounded group.
// Leave every existing token in place relative to every other token.
inline Args registerPath(const Args& original,const std::string& folder,const std::string& base){
    if(original.empty()||folder.empty())return original;
    const auto wanted=roomcats::NormalizeModPath(folder,base);
    for(size_t i=1;i<original.size();){
        const auto& arg=original[i++];
        if(arg=="-savesuffix"||arg=="-inheritsave"){
            if(i<original.size())++i;
            continue;
        }
        if(arg!="-modpaths"||i==original.size())continue;
        auto end=original.size();
        const auto& first=original[i];
        if(!first.empty()&&first.find_first_not_of("0123456789")==std::string::npos){
            size_t count=0;
            for(char ch:first){
                count=count*10+(ch-'0');
                if(count>=original.size())break;
            }
            ++i;
            end=i+std::min(count,original.size()-i);
        }
        while(i<end)
            if(roomcats::NormalizeModPath(original[i++],base)==wanted)return original;
    }
    Args args;
    args.reserve(original.size()+3);
    args.insert(args.end(),{original.front(),"-modpaths","1",folder});
    args.insert(args.end(),original.begin()+1,original.end());
    return args;
}
}
