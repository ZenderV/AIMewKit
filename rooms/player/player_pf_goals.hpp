#pragma once
#include "player_pf_lab.hpp"

namespace mewkit::pf {
struct Demand {
    std::string input;
    std::map<std::string, int> vacancies;
};

inline Demand demand(const RoomSnapshot& s, const Profiles& g, const World& w, const Today& plan,
                     const px::PlayerStudy& study, const Job& job, const std::set<Id>& delivered,
                     const Rows& owned = {}) {
    auto& history = study.record.history;
    if (!history.active) return {packet(s, g, w, plan, job, stageFor(s, w, study), delivered), {}};
    const auto& sel = history.targets;
    Demand d;
    std::set<Id> sources;
    for (auto& c : s.cats)
        if (home(c.location_key) && plan.pureKeep.count(c.id) && !px::unreadable(c, g)) {
            auto& v = g.at(c.id);
            if (px2::hits(v, sel.goals)) sources.insert(c.id);
            for (int j = 0; j < 10; ++j) {
                int k = px2::indices[j];
                if (kind(k, v.pfParts[k]) || ((j >= 4 && j <= 8) && kind(k + 1, v.pfParts[k + 1]))) continue;
                ++d.vacancies[plan.cats.at(c.id).target];
                break;
            }
        }
    // Nobody has left until a real receipt arrives. The capacity check after
    // optimization uses the full projection, including pending donations.
    auto sleepers = s;
    auto fixed = plan;
    sleepers.cats.erase(
        std::remove_if(sleepers.cats.begin(), sleepers.cats.end(),
                       [&](const Cat& c) {
                           if (!home(c.location_key) || plan.pureKeep.count(c.id)) return false;
                           fixed.projected.at(plan.cats.at(c.id).target).adjust(w.aura.at(c.id), -1);
                           --fixed.housed;
                           return true;
                       }),
        sleepers.cats.end());
    check(fixed.housed > 0, "empty overnight roster");
    d.input = packet(sleepers, g, w, fixed, job, sources.empty() ? "stable" : "single", delivered, &sources);
    auto pairs = px::plannedPairs(plan);
    std::ostringstream annotations;
    annotations << " " << w.rooms.size();
    for (auto& [key, room] : w.rooms) {
        bool transfer = false, sole = false;
        if (pairs.count(key)) {
            auto [i, j] = pairs.at(key);
            auto& a = g.at(i);
            auto& b = g.at(j);
            for (auto t : sel.goals) {
                int n = 0;
                for (auto id : sources) n += t.has(g.at(id));
                int start = px2::indices[t.slot];
                for (int k = start; k <= start + int(t.paired()); ++k) {
                    int x = a.pfParts[k], y = b.pfParts[k];
                    if ((x == t.id) == (y == t.id)) continue;
                    transfer |= kind(k, x == t.id ? y : x) == 0;
                    sole |= n == 1;
                }
            }
        }
        annotations << " " << key.substr(5) << " " << transfer << " " << sole;
    }
    d.input.replace(0, 3, "PF3");
    d.input += annotations.str() + "\n";
    if (history.explore) includeLab(d.input, s, w, plan, job, d.vacancies, owned);
    return d;
}
} // namespace mewkit::pf
