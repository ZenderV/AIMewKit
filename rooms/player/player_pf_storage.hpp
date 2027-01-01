#pragma once
#include "player_pf_exploration.hpp"

namespace mewkit::pf {
inline bool storedBox(const Item& i) {
    return i.key == "special_foodbox" && i.room.empty() && !(i.flags & 2);
}

// Try every free site before lifting anything. Only clear the footprint of
// the box and its dependents. Existing boxes and mechanisms stay in place.
inline Replay placeStorage(const Demand& demand, const Job& job, const RoomSnapshot& s,
                           const World& w, const px::LivePlan& locked) {
    auto box = std::find_if(job.items.begin(), job.items.end(), storedBox);
    if (box == job.items.end() || !box->record || box->grid) return {};
    auto h = puref::parse(demand.input.c_str());
    auto before = index(job);
    puref::Grid grid(h);
    int id = 0;
    while (id < int(h.catalog.size()) && h.catalog[id].name != box->key) ++id;
    check(id < int(h.catalog.size()), "missing storage definition");
    Replay fallback;
    for (bool clear : {false, true}) for (int r = 0; r < h.count(); ++r) {
        const auto& room = h.rooms[r];
        puref::Scene scene;
        if (room.invalid == 1 || !scene.load(grid, r, room.pieces)) continue;
        std::vector<Id> ids;
        for (auto& i : job.items) if (i.room == room.name) ids.push_back(i.id);
        check(ids.size() == room.pieces.size(), "storage room changed");
        const auto& board = grid.boards[r];
        const auto& shape = grid.pattern(r, id);
        auto surface = scene.surface;
        if (clear) surface.free = board.empty.free;
        auto sites = surface.candidates(shape);
        for (int at = board.first(sites); at >= 0; at = board.first(sites)) {
            sites.reset(at);
            std::set<int> lift;
            for (int offset : shape.solid) {
                int n = scene.owner[at + offset];
                if (n < 0) continue;
                lift.insert(n);
                lift.insert(scene.above[n].begin(), scene.above[n].end());
            }
            if (clear && lift.empty()) continue;
            auto movable = [&](int n) {
                return !(before.at(ids[n]).flags & 2) && h.movable(room.pieces[n]) &&
                       !h.catalog[room.pieces[n].id].value[puref::E];
            };
            if (!std::all_of(lift.begin(), lift.end(), movable)) continue;
            std::vector<puref::Piece> fixed;
            std::vector<int> restore;
            std::map<int, std::vector<Id>> copies;
            for (int i = 0; i < int(ids.size()); ++i) {
                auto p = room.pieces[i];
                if (!lift.count(i)) fixed.push_back(p);
                else {
                    restore.push_back(p.id);
                    copies[p.id].push_back(ids[i]);
                }
            }
            fixed.push_back({id, at});
            puref::Scene withBox;
            if (!withBox.load(grid, r, fixed)) continue;
            // A cabinet must not pin an exploration shelf in place on withdrawal.
            bool pinned = false;
            for (int i = 0; i < int(fixed.size()) - 1; ++i)
                if (withBox.above[i].count(int(fixed.size()) - 1) && explorationItem(h.catalog[fixed[i].id].name))
                    pinned = true;
            if (pinned) continue;
            Replay plan;
            plan.mode = "storage";
            plan.finalRows = before;
            for (int n : scene.removalOrder(lift)) plan.steps.push_back({ids[n], {}});
            auto add = [&](Id record, int pos) {
                auto& def = definition(before.at(record).key);
                plan.steps.push_back({record, room.name, pos % room.stride() - def.left,
                                      pos / room.stride() - def.bottom});
            };
            add(box->id, at);
            puref::Moves moves;
            bool fits = restore.empty() || puref::packRoom(grid, r, fixed, restore, moves);
            if (!fits) {
                // The overnight projection can differ from the live roster.
                double health = room.value[puref::H];
                for (int i : restore) health -= h.catalog[i].value[puref::H];
                if (health < std::min(0., room.value[puref::H])) continue;
            }
            for (auto m : moves) {
                auto& pool = copies.at(m.id);
                add(pool.back(), m.at);
                pool.pop_back();
            }
            for (auto& step : plan.steps) apply(plan.finalRows.at(step.id), step);
            if (!safeAfter(before, plan.finalRows, s, w, locked)) continue;
            if (fits) return plan;
            if (fallback.steps.empty() || plan.steps.size() < fallback.steps.size()) fallback = std::move(plan);
        }
    }
    return fallback;
}
} // namespace mewkit::pf
