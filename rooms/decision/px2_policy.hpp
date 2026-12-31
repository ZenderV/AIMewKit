#pragma once
#include "px2_candidate.hpp"

namespace mewkit::px2 {
// Frozen explore policy. The four ten-target bonuses apply until the first
// observed full trip, then only with two disjoint compatible young routes.
inline bool boostProduction(const RoomSnapshot& s, const Profiles& g, const World& w, bool ten,
                            bool completed) {
    if (!ten) return false;
    if (!completed) return true;
    Rows rows;
    for (auto& c : s.cats)
        if (home(c.location_key)) {
            const auto& v = g.at(c.id);
            if (!v.aging && genetic7(c) == 7 && acceptable(v) && c.details.inbreeding >= 0 &&
                c.details.inbreeding <= .10)
                rows[c.id] = {&c, &v};
        }
    Kinship kin{w.family};
    std::vector<Link> links;
    for (auto& [i, a] : rows)
        for (auto& [j, b] : rows)
            if (i < j && compatible(a, b)) {
                double f = kin.estimate(i, j);
                if (f >= 0 && f <= .10) links.emplace_back(i, j);
            }
    return routes(links) >= 2;
}
inline std::string explorationRoom(const World& w) {
    for (auto& [name, r] : w.rooms)
        if (r.sum.evolution > 0 && r.sum.risk <= 0 && r.sum.health >= 0) return name;
    return {};
}
inline void protectSources(const RoomSnapshot& s, const Profiles& g, const Goals& goals, Options& cfg) {
    for (auto t : goals) {
        IDs any, young;
        for (auto& c : s.cats)
            if (home(c.location_key)) {
                const auto& v = g.at(c.id);
                if (!t.has(v)) continue;
                any.insert(c.id);
                if (!v.aging && !v.banned && v.fertility > 0) young.insert(c.id);
            }
        if (any.size() == 1) cfg.locked.insert(*any.begin());
        if (young.size() == 1) cfg.locked.insert(*young.begin());
    }
}
inline bool preserves(const RoomSnapshot& s, const Profiles& g, const Goals& goals, const IDs& stay,
                      bool advanced) {
    for (auto t : goals) {
        int total = 0, left = 0, young = 0, kept = 0;
        for (auto& c : s.cats)
            if (home(c.location_key)) {
                const auto& v = g.at(c.id);
                if (!t.has(v)) continue;
                ++total;
                left += stay.count(c.id);
                if (!v.aging && !v.banned && v.fertility > 0) {
                    ++young;
                    kept += stay.count(c.id);
                }
            }
        if (total && !left) return false;
        if (kept < (advanced && young <= 3 ? std::min(2, young) : std::min(1, young))) return false;
    }
    return true;
}
} // namespace mewkit::px2
