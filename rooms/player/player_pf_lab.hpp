#pragma once
#include "player_pf_packet.hpp"
#include "pf_input.hpp"
#include "pf_grid.hpp"

namespace mewkit::pf {
// Return a sequence of new drawer placements. No object already on the grid
// may move here. Only the existing pureF pass may rearrange ordinary objects.
struct LabPlan {
    std::string room;
    int evolution = 0;
    double score = 0;
    puref::Moves moves;
};
inline LabPlan arrangeLab(const puref::Home& h, const std::string& preferred, int target,
                          const std::vector<int>& available) {
    using namespace puref;
    LabPlan best;
    if (h.count() < 3 || available.size() != h.rooms.size() || target <= 0) return best;
    Grid grid(h);
    vector<int> items;
    auto effect = [&](int id) { return decor::catalog().at(h.catalog.at(id).name).value; };
    for (int i = 0; i < int(h.catalog.size()); ++i)
        if (h.stock[i] > 0) {
            const auto& name = h.catalog[i].name;
            if (name.find("special_") == 0 || !decor::catalog().count(name)) continue;
            auto e = effect(i);
            if (e.evolution <= 0 || e.health < 0 || e.risk > 0 || e.suppress != 0) continue;
            items.push_back(i);
        }
    for (int r = 0; r < h.count(); ++r) {
        auto& room = h.rooms[r];
        if (room.invalid == 1 || (!preferred.empty() && preferred != room.name) || available[r] <= 0) continue;
        Scene scene;
        if (!scene.load(grid, r, room.pieces)) continue;
        auto& board = grid.boards[r];
        LabPlan plan;
        plan.room = room.name;
        double appeal = 0, comfort = room.value[C], stim = 0;
        for (const auto& p : room.pieces) plan.evolution += int(effect(p.id).evolution);
        if (plan.evolution >= target) continue;
        int old = plan.evolution;
        auto stock = h.stock;
        while (plan.evolution < target && plan.moves.size() < 12) {
            int pick = -1, pos = -1;
            double top = -1;
            for (int i : items)
                if (stock[i]) {
                    auto e = effect(i);
                    if (comfort + e.comfort < std::max(2, room.count - 3) || appeal + e.appeal < -6) continue;
                    auto& pattern = grid.pattern(r, i);
                    int at = board.first(scene.surface.candidates(pattern));
                    if (at < 0) continue;
                    double merit = (e.evolution * 10 + e.appeal * 1.4 + e.comfort + e.stim * .5) /
                                   std::sqrt(double(std::max(1, pattern.size)));
                    if (merit > top) {
                        top = merit;
                        pick = i;
                        pos = at;
                    }
                }
            if (pick < 0) break;
            scene.surface.add(grid.pattern(r, pick), pos);
            auto e = effect(pick);
            --stock[pick];
            comfort += e.comfort;
            appeal += e.appeal;
            stim += e.stim;
            plan.evolution += int(e.evolution);
            plan.moves.push_back({r, pick, pos, -1});
        }
        if (plan.moves.empty()) continue;
        auto broader = [](int e) { return std::clamp(.025 * e - .25, 0., 1.) * std::min(e, 100); };
        plan.score =
            (plan.evolution - old + .5 * (broader(plan.evolution) - broader(old))) * std::min(4, available[r]) +
            .4 * appeal + .1 * stim + .1 * comfort - .3 * (room.rank >= 0);
        if (plan.score > best.score) best = plan;
    }
    return best;
}
} // namespace mewkit::pf
