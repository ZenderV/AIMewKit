#pragma once
#include "player_pf_goals.hpp"
#include "player_pf_replay.hpp"
#include "pf_pack.hpp"

namespace mewkit::pf {
inline bool ordinaryEvolution(const Item& i) {
    return !(i.flags & 2) && explorationItem(i.key);
}

// The record contains only verified placements. A manual edit relinquishes
// ownership. Never infer it from an item's name or a room's total evolution.
struct Exploration {
    Ledger owned;
    Id generation = 0;
    int reviewed = -1;
    bool enabled = false;
    std::string encode() const {
        return "PXLAB1 " + std::to_string(generation) + " " + std::to_string(reviewed) + " " +
               std::to_string(enabled) + "\n" + owned.encode();
    }
    void load(const std::filesystem::path& path, const Ledger& now) {
        if (std::filesystem::exists(path)) {
            auto raw = same_day::read(path);
            std::istringstream in(raw);
            std::string tag;
            check(bool(in >> tag >> generation >> reviewed >> enabled) && tag == "PXLAB1",
                  "invalid exploration");
            owned = Ledger::decode(raw.substr(raw.find('\n') + 1), now.slot);
            check(reviewed >= -1 && reviewed <= owned.day && encode() == raw, "invalid review");
            if (owned.day > now.day) *this = {};
        }
        for (auto it = owned.rows.begin(); it != owned.rows.end();) {
            auto p = now.rows.find(it->first);
            if (p == now.rows.end() || !equal(p->second, it->second) || p->second.room.empty() ||
                !ordinaryEvolution(p->second))
                it = owned.rows.erase(it);
            else
                ++it;
        }
        owned.slot = now.slot;
        owned.rooms = now.rooms;
        owned.stage = now.stage;
        owned.day = now.day;
    }
    bool due(const px::History& h) const {
        if (enabled != h.explore) return true;
        if (!h.explore) return !owned.rows.empty();
        // The research openings start on day 11. Review on days 11, 21, ...
        // or the first arrangement after a missed review.
        return reviewed < 0 || (owned.day - 1) / 10 > (reviewed - 1) / 10;
    }
    void save(const std::filesystem::path& path) const {
        check(same_day::write(path, encode()), "cannot save exploration");
    }
};

// Lift dependents first. Repack only ordinary movable dependents in the same
// room, keeping every unrelated piece and the exact identity of each copy.
inline Replay liftItems(const Demand& demand, const Job& job, const Rows& owned) {
    Replay result;
    if (owned.empty()) return result;
    auto home = puref::parse(demand.input.c_str());
    puref::Grid grid(home);
    result.finalRows = index(job);
    for (int r = 0; r < home.count(); ++r) {
        auto& room = home.rooms[r];
        std::vector<Id> ids;
        std::set<int> lift;
        for (auto& i : job.items)
            if (i.room == room.name) {
                if (owned.count(i.id)) {
                    check(equal(i, owned.at(i.id)) && !(i.flags & 2), "item changed");
                    lift.insert(int(ids.size()));
                }
                ids.push_back(i.id);
            }
        if (lift.empty()) continue;
        puref::Scene scene;
        check(ids.size() == room.pieces.size() && scene.load(grid, r, room.pieces), "unknown supports");
        auto all = lift;
        for (int n : lift) all.insert(scene.above[n].begin(), scene.above[n].end());
        std::vector<puref::Piece> fixed;
        std::vector<int> movable;
        std::map<int, std::vector<Id>> copies;
        for (int i = 0; i < int(ids.size()); ++i) {
            auto piece = room.pieces[i];
            if (!all.count(i)) {
                fixed.push_back(piece);
                continue;
            }
            if (lift.count(i)) continue;
            check(!(result.finalRows.at(ids[i]).flags & 2) && home.catalog.at(piece.id).mobile(),
                  "fixed object on exploration furniture");
            copies[piece.id].push_back(ids[i]);
            movable.push_back(piece.id);
        }
        puref::Moves restore;
        if (!movable.empty())
            check(puref::packRoom(grid, r, fixed, movable, restore), "cannot restore dependents");
        for (int n : scene.removalOrder(all)) result.steps.push_back({ids[n], {}});
        for (auto move : restore) {
            auto& pool = copies.at(move.id);
            auto& def = definition(home.catalog.at(move.id).name);
            result.steps.push_back({pool.back(), room.name, move.at % room.stride() - def.left,
                                    move.at / room.stride() - def.bottom});
            pool.pop_back();
        }
    }
    for (auto& step : result.steps) apply(result.finalRows.at(step.id), step);
    for (auto& [id, i] : owned) check(result.finalRows.at(id).room.empty(), "missing withdrawal");
    result.mode = "withdraw";
    return result;
}

inline Replay withdraw(const Demand& demand, const Job& job, const Rows& owned) {
    for (const auto& [id, item] : owned) check(ordinaryEvolution(item), "ownership changed");
    return liftItems(demand, job, owned);
}
} // namespace mewkit::pf
