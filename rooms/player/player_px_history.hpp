#pragma once
#include "px2_candidate.hpp"

namespace mewkit::px {
// Per-save policy and last confirmed household. Never persist an action or pointer.
struct History {
    px2::Selection targets;
    bool active = false, explore = true;
    int firstFullTrip = -1;
    int returned = -1;
    nights::Frame prior;

    std::string key() const {
        return targets.identity() + " " + std::to_string(active) + " " + std::to_string(explore) + " " +
               std::to_string(firstFullTrip) + " " + std::to_string(returned);
    }
    std::string header() const {
        std::ostringstream out;
        out << "PXHOME2 " << targets.generation << " " << active << " " << explore << " " << firstFullTrip
            << " " << returned << " " << targets.goals.size();
        for (auto t : targets.goals) out << " " << t.slot << " " << t.id;
        out << " " << targets.inherited.size();
        for (auto m : targets.inherited) out << " " << m;
        out << " " << !prior.cats.empty() << "\n";
        if (!prior.cats.empty()) out << prior.text();
        return out.str();
    }
    bool read(std::istream& in, const std::string& slot) {
        std::string tag;
        int n;
        targets.slot = slot;
        if (!(in >> tag >> targets.generation >> active >> explore >> firstFullTrip >> returned >> n) ||
            tag != "PXHOME2" || returned < -1 || n < 0 || n > 10 || firstFullTrip < -1 ||
            (firstFullTrip >= 0 && n != 10))
            return false;
        targets.goals.resize(n);
        for (auto& t : targets.goals)
            if (!(in >> t.slot >> t.id)) return false;
        if (!px2::valid(targets.goals)) return false;
        int count;
        if (!(in >> count) || count < 0 || count >= (1 << n)) return false;
        for (int i = 0; i < count; ++i) {
            unsigned mask;
            if (!(in >> mask) || !mask || mask >= (1u << n) || !targets.inherited.insert(mask).second)
                return false;
        }
        bool frame;
        if (!(in >> frame) || (frame && (!prior.read(in) || !prior.residents()))) return false;
        return in.get() == '\n';
    }
    static std::string mark(px2::Target t) { return std::to_string(t.slot) + "/" + std::to_string(t.id); }
    void observe(const RoomSnapshot& s, const Profiles& g, nights::Frame frame, int lastDay) {
        const int day = s.game_day;
        if (lastDay >= 0 && day > lastDay + 1) targets.inherited.clear();
        bool continuous = prior.day >= 0 && prior.day + 1 >= day && prior.consistent(frame);
        int perfect = 0;
        for (auto& [id, row] : frame.cats) {
            auto& v = g.at(id);
            row.hits.clear();
            row.full = v.retired; // The private frame uses this bit for retirement.
            for (auto t : targets.goals)
                if (t.has(v)) row.hits.insert(mark(t));
            if (!continuous || !home(row.room)) continue;
            auto p = prior.cats.find(id);
            if (p != prior.cats.end() && row.full && !p->second.full) {
                returned = day;
                auto c = findCat(s, id);
                if (targets.goals.size() == 10 && c && genetic7(*c) == 7 && px2::acceptable(v) &&
                    px2::completeSides(v, targets.goals))
                    ++perfect;
            }
            if (prior.day + 1 != day || !row.young || id <= prior.cats.rbegin()->first ||
                !prior.together(row.parents) || row.parents[0] >= id || row.parents[1] >= id)
                continue;
            unsigned m = 0;
            for (unsigned j = 0; j < targets.goals.size(); ++j) {
                auto k = mark(targets.goals[j]);
                if (row.hits.count(k) && (prior.cats.at(row.parents[0]).hits.count(k) ||
                                          prior.cats.at(row.parents[1]).hits.count(k)))
                    m |= 1u << j;
            }
            for (unsigned subset = m; subset; subset = (subset - 1) & m) targets.inherited.insert(subset);
        }
        // The return replan uses the same morning policy. A newly witnessed
        // complete trip affects production only from the following morning.
        if (perfect == 3 && firstFullTrip < 0) firstFullTrip = day;
        prior = std::move(frame);
    }
};
} // namespace mewkit::px
