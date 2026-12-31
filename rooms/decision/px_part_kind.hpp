#pragma once
namespace mewkit::pf {
inline int kind(int slot,int id){
    static const char* names[]={"texture","body","head","tail","legs","legs","legs","legs",
                                "eyes","eyes","eyebrows","eyebrows","ears","ears","mouth"};
    auto name=std::string("M/")+names[slot]+"/"+std::to_string(id);
    Genes g;g.keys.insert(name);
    return birthDefects(g,true)?-1:partOf(name)?1:0;
}
}
