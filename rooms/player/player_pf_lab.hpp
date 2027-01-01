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

// Plan one evolution item with its health support. Re-read the room after
// each package so further placements use the actual receipts and totals.
inline puref::Moves arrangeLab(const puref::Home& h, const std::string& preferred, int target,
                              const std::vector<int>& available) {
    using namespace puref;
    Moves best;
    if (h.count() < 3 || available.size() != h.rooms.size() || target <= 0) return best;
    Grid grid(h);
    vector<int> items, helpers;
    double appeal = 0, top = 0;
    for (const auto& room : h.rooms) appeal += room.value[A];
    const double appealFloor = min(-6., appeal);
    for (int i = 0; i < int(h.catalog.size()); ++i) {
        if (!h.stock[i]) continue;
        const auto& item = h.catalog[i];
        if (explorationItem(item.name)) items.push_back(i);
        else if (item.mobile() && item.value[H] > 0) helpers.push_back(i);
    }
    std::stable_sort(helpers.begin(), helpers.end(), [&](int a, int b) {
        const auto& x = h.catalog[a];
        const auto& y = h.catalog[b];
        return x.value[H] * y.body.size() > y.value[H] * x.body.size();
    });
    auto effect = [&](int id) { return decor::catalog().at(h.catalog[id].name).value; };
    for (int r = 0; r < h.count(); ++r) {
        const auto& room = h.rooms[r];
        if (room.invalid == 1 || (!preferred.empty() && preferred != room.name) || available[r] <= 0) continue;
        int old = 0;
        for (auto p : room.pieces) old += int(effect(p.id).evolution);
        if (old >= target) continue;
        Scene scene;
        if (!scene.load(grid, r, room.pieces)) continue;
        for (int id : items) {
            Moves moves;
            auto surface = scene.surface;
            auto e = effect(id);
            double health = room.value[H] + e.health;
            double comfort = room.value[C] + e.comfort, attraction = appeal + e.appeal;
            int area = 0;
            auto place = [&](int i) {
                const auto& pattern = grid.pattern(r, i);
                int at = grid.boards[r].first(surface.candidates(pattern));
                if (at < 0) return false;
                surface.add(pattern, at);
                moves.push_back({r, i, at});
                area += pattern.size;
                return true;
            };
            double required = min(room.value[C], double(max(2, room.count - 3)));
            for (int i : helpers) {
                if (health >= 0) break;
                auto v = h.catalog[i].value;
                for (int n = 0; n < h.stock[i] && health < 0; ++n) {
                    if (comfort + v[C] < required || attraction + v[A] < appealFloor || !place(i)) break;
                    health += v[H];
                    comfort += v[C];
                    attraction += v[A];
                }
            }
            if (health < 0 || comfort < required || attraction < appealFloor || !place(id)) continue;
            double merit = (e.evolution * 10 + e.appeal * 1.4 + e.comfort + e.stim * .5) /
                           std::sqrt(double(max(1, area)));
            merit *= min(4, available[r]);
            if (merit > top) {
                best = std::move(moves);
                top = merit;
            }
        }
    }
    return best;
}
} // namespace mewkit::pf
