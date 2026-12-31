#pragma once
#include <functional>
#if !defined(MK_BETA_PURE) || !defined(MK_PLAYER) || defined(MK_PURE_PRODUCTION)
#error The accepted 1.2.1 planner requires the Pure player rules without production experiments
#endif

namespace mewkit::px {
inline constexpr char twin[]="M/head/759";
enum class Stage { Opening, Transition, Established };

// Observations belong to a home. Planning (including guest previews) never advances them.
struct Progress {
    bool qualified=false, established=false;
    Stage stage()const{
        return established?Stage::Established:qualified?Stage::Transition:Stage::Opening;
    }
};

struct Audit {
    std::array<int,12> counts{};
    std::vector<Id> guarded;
    Id risk=0, saved=0, displaced=0;
};

// One context per call, including the optional retry for the last young carrier.
struct Portfolio {
    std::map<Id,unsigned> mask;
    std::map<Id,double> stock;
    std::map<Id,int> fighter;
    std::map<Id,bool> fragile,explore;
    std::set<Id> essential;
    unsigned all=0;
    bool advanced=false; // Four or more selected groups
};
struct Context {
    Stage stage;
    bool inherited, agingSource;
    Id reserved=0;
    Audit audit;
    const Portfolio* multi=nullptr;
    const std::set<Id>* members=nullptr;
    std::function<double(Id,Id,double,double,double)> bonus;
};
}
