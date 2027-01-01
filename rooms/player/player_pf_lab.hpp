#pragma once
#include "player_pf_packet.hpp"
#include "pf_input.hpp"
#include "pf_grid.hpp"

namespace mewkit::pf {
inline bool explorationItem(const std::string& key) {
    if (key.rfind("special_", 0) == 0 && key != "special_evolutionidol") return false;
    auto it = decor::catalog().find(key);
    if (it == decor::catalog().end()) return false;
    const auto& e = it->second.value;
    return e.evolution > 0 && e.risk <= 0 && e.suppress == 0;
}

// Annotate the same request as the ordinary room goals. The ledger pins
// manual copies even when an identical item is available in the drawer.
inline void includeLab(std::string& input, const RoomSnapshot& s, const World& w, const Today& plan, const Job& job,
                       const std::map<std::string, int>& vacancies, const Rows& owned) {
    if (w.rooms.size() < 3) return;
    auto lab = px2::explorationRoom(w);
    if (lab.empty()) {
        int best = 0;
        for (auto& [key, count] : vacancies) {
            auto& sum = plan.projected.at(key).sum;
            if (count > best && sum.risk <= 0 && sum.health >= 0) {
                lab = key;
                best = count;
            }
        }
    }
    if (lab.empty()) return;
    auto& sum = plan.projected.at(lab).sum;
    if (sum.risk > 0 || sum.health < 0) return;
    auto room = lab.substr(5);
    std::set<std::string> keys;
    std::vector<int> movable;
    int index = 0;
    bool stock = false;
    for (auto& i : job.items) {
        if (!(i.flags & 2) && explorationItem(i.key)) {
            if (i.room.empty()) stock = true;
            if (i.room.empty() || i.room == room) keys.insert(i.key);
            if (i.room == room && owned.count(i.id) && equal(i, owned.at(i.id))) movable.push_back(index);
        }
        if (i.room == room) ++index;
    }
    if (!stock || sum.evolution >= 50) return;
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << room;
    for (auto& loc : s.locations)
        if (home(loc.key)) out << " " << plan.projected.at(loc.key).count;
    out << " " << sum.evolution << " " << keys.size();
    for (auto& key : keys) out << " " << key << " " << decor::catalog().at(key).value.evolution;
    out << " " << movable.size();
    for (auto n : movable) out << " " << n;
    input.replace(0, 3, "PF4");
    input += out.str() + "\n";
}
} // namespace mewkit::pf
