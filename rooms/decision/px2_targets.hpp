#pragma once
#include "px_part_kind.hpp"
#include <sstream>
#include <stdexcept>

namespace mewkit::px2 {
using Mask = unsigned;
constexpr int indices[] = {0, 1, 2, 3, 4, 6, 8, 10, 12, 14};
constexpr const char* categories[] = {"texture", "body", "head",     "tail", "legs",
                                      "legs",    "eyes", "eyebrows", "ears", "mouth"};
struct Target {
    int slot = 0, id = 0;
    bool paired() const { return slot >= 4 && slot <= 8; }
    std::string key() const {
        if (slot < 0 || slot >= 10) return {};
        return std::string("M/") + categories[slot] + "/" + std::to_string(id);
    }
    bool valid() const { return slot >= 0 && slot < 10 && partOf(key()) && pf::kind(indices[slot], id) == 1; }
    bool has(const Genes& g) const {
        int j = indices[slot];
        return g.pfParts[j] == id || (paired() && g.pfParts[j + 1] == id);
    }
    bool operator==(const Target& y) const { return slot == y.slot && id == y.id; }
};
using Goals = std::vector<Target>;
inline bool valid(const Goals& goals) {
    std::set<int> slots;
    for (auto t : goals)
        if (!t.valid() || !slots.insert(t.slot).second) return false;
    return true;
}
inline Mask hits(const Genes& g, const Goals& goals) {
    Mask m = 0;
    for (unsigned j = 0; j < goals.size(); ++j)
        if (goals[j].has(g)) m |= 1u << j;
    return m;
}
inline unsigned count(Mask v) {
    unsigned n = 0;
    for (; v; v &= v - 1) ++n;
    return n;
}
inline std::string signature(const Goals& goals) {
    std::ostringstream out;
    for (auto t : goals) out << " " << t.slot << "/" << t.id;
    return out.str();
}
struct Selection {
    std::string slot;
    unsigned long long generation = 0;
    Goals goals;
    std::set<Mask> inherited;
    bool replace(const std::string& homeKey, const Goals& next, const std::vector<Target>& seen) {
        if (homeKey.empty() || slot != homeKey || !valid(next)) return false;
        if (goals == next) return true;
        for (auto t : next)
            if (std::find(goals.begin(), goals.end(), t) == goals.end() &&
                std::find(seen.begin(), seen.end(), t) == seen.end())
                return false;
        std::set<Mask> stay;
        for (auto m : inherited) {
            Mask r = 0;
            for (unsigned j = 0; j < goals.size(); ++j)
                if (m & (1u << j)) {
                    auto p = std::find(next.begin(), next.end(), goals[j]);
                    if (p != next.end()) r |= 1u << std::distance(next.begin(), p);
                }
            if (r) stay.insert(r);
        }
        goals = next;
        inherited = std::move(stay);
        ++generation;
        return true;
    }
    std::string identity() const {
        std::ostringstream out;
        out << slot.size() << " " << slot << " " << generation << signature(goals) << " H";
        for (Mask m : inherited) out << " " << m;
        return out.str();
    }
};
inline std::map<std::pair<int, int>, std::set<Id>> inventory(const RoomSnapshot& s, const Profiles& genes) {
    std::map<std::pair<int, int>, std::set<Id>> byPart;
    for (const auto& c : s.cats)
        if (home(c.location_key)) {
            // Display only confirmed living carriers. Writes revalidate the entire roster.
            auto it = genes.find(c.id);
            if (it == genes.end() || !it->second.complete || it->second.dead) continue;
            const auto& v = it->second;
            for (int j = 0; j < 10; ++j) {
                Target t{j, 0};
                for (int k = 0; k <= int(t.paired()); ++k) {
                    t.id = v.pfParts[indices[j] + k];
                    if (t.valid()) byPart[{j, t.id}].insert(c.id);
                }
            }
        }
    return byPart;
}
// For one selected group. A later common skip event covers at most one group.
inline double inheritance(Target t, const Genes& a, const Genes& b, double f, double stim) {
    double sum = 0;
    for (int k = indices[t.slot]; k <= indices[t.slot] + int(t.paired()); ++k) {
        int x = a.pfParts[k], y = b.pfParts[k];
        auto bias = [&](int id) {
            int kind = pf::kind(k, id);
            return kind > 0 ? .01 * stim : kind < 0 ? 2 * f - .01 * stim : 0.;
        };
        double u = bias(x), v = bias(y);
        double p = (1 + std::max(0., u) + std::max(0., -v)) / (2 + std::abs(u) + std::abs(v));
        sum += (x == t.id) * p + (y == t.id) * (1 - p);
    }
    return sum / (1 + int(t.paired()));
}
} // namespace mewkit::px2
