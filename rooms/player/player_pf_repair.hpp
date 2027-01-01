#pragma once
#include "player_pf_exploration.hpp"

namespace mewkit::pf {
// Only an explicit arrangement may lift blockers. Never treat an invalid
// breeding decision as permission to move residents or give away cats.
inline bool blocker(const Item& i, const World& w, const px::History& history) {
    if (i.room.empty()) return false;
    const auto& model = decor::catalog().at(i.key);
    if (model.food || i.key == "poop") return false;
    const auto& e = model.value;
    const auto& room = w.rooms.at("room:" + i.room);
    const auto& sum = room.sum;
    return (e.risk > 0 && sum.risk > 0) || (e.health < 0 && sum.health < 0) ||
           (e.comfort < 0 && room.net() < 0) || (e.suppress > 0 && sum.suppress > 0) ||
           (e.evolution > 0 && !history.active && sum.evolution > 0);
}

inline Replay repair(const RoomSnapshot& s, const Profiles& genes, const World& w,
                     const px::PlayerStudy& study, const Options& cfg, const Job& job,
                     std::string& warning) {
    Rows selected;
    for (const auto& item : job.items)
        if (blocker(item, w, study.record.history)) selected.emplace(item.id, item);
    if (selected.empty()) return {};

    // Try the affected pieces together, then put back anything unnecessary.
    // Simulations never authorize the subsequent live cat moves.
    auto viable = [&](const Rows& remove, px::LivePlan& view, Today& plan) {
        auto test = w;
        for (const auto& [id, item] : remove)
            test.rooms.at("room:" + item.room).sum.add(decor::Piece{"",item.key,bool(item.flags & 2)}.stats(), -1);
        return view.update(study, s, genes, test, cfg, study.menu, false, false, plan) ==
                   px::LiveStatus::Ready && plan.pure && plan.safe;
    };
    px::LivePlan view;
    Today plan;
    if (!viable(selected, view, plan)) return {};
    for (auto it = selected.begin(); selected.size() > 1 && it != selected.end();) {
        auto node = selected.extract(it++);
        if (!viable(selected, view, plan)) selected.insert(std::move(node));
    }
    if (!viable(selected, view, plan)) return {};
    Demand geometry;
    geometry.input = packet(s, genes, w, plan, job, stageFor(s, w, study), {});
    auto replay = liftItems(geometry, job, selected);
    check(safeAfter(index(job), replay.finalRows, s, w, view), "unsafe repair");
    replay.mode = "repair";
    warning.clear();
    for (const auto& [id, item] : selected) {
        if (!warning.empty()) warning += "、";
        warning += decor::catalog().at(item.key).title;
    }
    return replay;
}
} // namespace mewkit::pf
