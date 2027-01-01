#pragma once
#include "px2_targets.hpp"
#include "px_eligibility.hpp"

namespace mewkit::px2 {
using IDs = std::set<Id>;
struct Result {
    px::Decision decision{};
    Mask available = 0, focus = 0;
    int proposals = 0, retries = 0;
    bool valid = false, held = false;
};
inline bool youngDonor(const Genes& v) {
    return !v.aging && !v.banned && v.fertility > 0 && !v.has("D/EternalYouth");
}
struct Row {
    const Cat* cat = nullptr;
    const Genes* genes = nullptr;
    Mask mark = 0;
    bool clean = false, young = false;
};
using Rows = std::map<Id, Row>;
using Rank = std::tuple<int, int, double, int, int>;
using Link = std::pair<Id, Id>;

inline Mask coverage(const Rows& rows, const IDs& ids) {
    Mask have = 0;
    for (auto i : ids)
        if (rows.count(i)) have |= rows.at(i).mark;
    return have;
}
inline IDs remaining(const Today& p) {
    IDs stay = p.pureKeep;
    for (Id i : p.team) stay.erase(i);
    return stay;
}
inline int routes(const std::vector<Link>& links) {
    if (links.empty()) return 0;
    for (auto [i, j] : links)
        for (auto [x, y] : links)
            if (i != x && i != y && j != x && j != y) return 2;
    return 1;
}
inline bool compatible(const Row& x, const Row& y) {
    auto& a = *x.cat;
    auto& b = *y.cat;
    auto& u = *x.genes;
    auto& v = *y.genes;
    return eligible(a, u) && eligible(b, v) && matchesPair(a, u, b, v) && mateWeight(a, u, b, v) > 0 &&
           mateWeight(b, v, a, u) > 0;
}
inline double fullChance(const Cat& a, const Cat& b, double stim) {
    double value = 1;
    for (int k = 0; k < 7; k++) {
        int x = a.details.genetic[k], y = b.details.genetic[k];
        if (x != 7 && y != 7) return 0;
        if (x != y) value *= (1 + std::max(0., .01 * stim)) / (2 + std::abs(.01 * stim));
    }
    return value;
}
inline Rank rank(const Today& p, const Rows& rows, const Goals& goals, Mask active,
                 const std::vector<Link>& links, Kinship& kin, Mask urgent) {
    auto stay = remaining(p);
    Mask all = (1u << goals.size()) - 1;
    int depleted = 0, high = 0;
    double value = 0;
    IDs stock;
    for (Id i : stay)
        if (rows.at(i).clean && rows.at(i).mark == all) stock.insert(i);
    std::vector<Link> complete;
    for (auto [i, j] : links)
        if (stock.count(i) && stock.count(j)) complete.push_back({i, j});
    int ready = routes(complete);
    if (ready == 2)
        value += .75;
    else if (ready) {
        bool robust = true;
        for (Id i : {complete.front().first, complete.front().second}) {
            bool alt = false;
            for (auto [a, b] : complete) alt |= i != a && i != b;
            robust &= alt;
        }
        if (robust) value += .5;
    }
    for (auto id : p.team) {
        const auto& r = rows.at(id);
        high += r.clean;
    }
    double flow[10] = {}, bridge = 0, cross = 0;
    std::map<Mask, double> partial;
    struct Future {
        Id a, b;
        double q;
    };
    std::vector<Future> future;
    auto score = [&](const std::string& room, const Pair& pair) {
        if (!pair.a || !pair.b || !p.projected.count(room)) return;
        Id i = pair.a, j = pair.b;
        const auto& x = rows.at(i);
        const auto& y = rows.at(j);
        auto& cap = p.projected.at(room);
        double f = kin.estimate(i, j), stim = cap.sum.stim;
        if (f < 0 || cap.sum.suppress > .99 || !pair.measured()) return;
        double rate = pair.attempts(cap.net()) * pair.litter;
        if (rate <= 0) return;
        double quality = f <= .10 ? fullChance(*x.cat, *y.cat, stim) : 0;
        double odds[10] = {}, combined = 1;
        Mask possible = 0;
        for (unsigned k = 0; k < goals.size(); ++k) {
            double q = inheritance(goals[k], *x.genes, *y.genes, f, stim);
            flow[k] += q * (1 - .2 / 11) * rate;
            odds[k] = q;
            combined *= q;
            if (q > 0) possible |= 1u << k;
        }
        combined *= 1 - .2 * goals.size() / 11;
        value += 2 * combined * rate * (.2 + .8 * quality);
        if (f > .10) return;
        IDs support;
        for (Id k : stay)
            if (i != k && j != k && rows.at(k).young) {
                double a = kin.estimate(i, k), b = kin.estimate(j, k);
                if (a >= 0 && b >= 0 && a + b <= .20) support.insert(k);
            }
        if (combined > 0) {
            double q = std::min(1., rate * combined * quality);
            for (Id k : support)
                if (stock.count(k)) bridge = std::max(bridge, q);
            for (auto v : future) {
                double a = kin.estimate(i, v.a), b = kin.estimate(i, v.b), c = kin.estimate(j, v.a),
                       d = kin.estimate(j, v.b);
                if (std::min({a, b, c, d}) >= 0 && a + b + c + d <= .40) cross = std::max(cross, q * v.q);
            }
            future.push_back({i, j, q});
        }
        auto merge = [&](Mask m) {
            if (m == all || count(m) < 2) return;
            double q = 1 - .2 * count(m) / 11, backing = 0;
            for (unsigned k = 0; k < goals.size(); ++k)
                if (m & (1u << k)) q *= odds[k];
            for (Id k : support)
                if (rows.at(k).mark & (active & ~m)) backing = std::max(backing, rows.at(k).clean ? 1. : .5);
            partial[m] += rate * std::max(0., q - combined) * (.2 + .8 * quality) * backing;
        };
        if (goals.size() <= 3) {
            for (Mask m = 1; m < all; ++m)
                if ((possible & m) == m) merge(m);
        } else
            merge(possible);
    };
    score(p.nursery, p.pair);
    score(p.secondary, p.backup);
    for (const auto& kv : p.additionalPairs) score(kv.first, kv.second);
    double best = 0;
    for (auto [m, v] : partial) best = std::max(best, v);
    value += .8 * best + .8 * bridge + 1.2 * cross;
    for (unsigned k = 0; k < goals.size(); ++k) {
        Mask b = 1u << k;
        int a = 0, h = 0;
        for (auto& [id, r] : rows)
            if (r.young && (r.mark & b)) {
                ++a;
                h += stay.count(id);
            }
        depleted += a && !h;
        std::vector<Link> usable;
        for (auto [i, j] : links)
            if (stay.count(i) && stay.count(j) && ((rows.at(i).mark | rows.at(j).mark) & b))
                usable.push_back({i, j});
        value += .25 * std::min(2, h) + .4 * routes(usable) + flow[k] / std::max(1, a);
        if (urgent & b) value += 6 * std::min(1., flow[k]);
    }
    return {-depleted, ready > 0, std::round(value * 1e8) / 1e8, high, int(p.team.size())};
}

inline bool acceptable(const Genes& v) {
    if (v.slots || birthDefects(v, true)) return false;
    for (unsigned slot = 0; slot < 10; ++slot) {
        Target t{int(slot), 0};
        for (int j = indices[slot]; j <= indices[slot] + int(t.paired()); ++j) {
            t.id = v.pfParts[j];
            if (slot == 2 && t.id == 759) continue;
            auto p = partOf(t.key());
            if (p && std::accumulate(p->delta.begin(), p->delta.end(), 0) < 0) return false;
        }
    }
    return true;
}
inline bool completeSides(const Genes& v, const Goals& targets) {
    for (auto t : targets) {
        int j = indices[t.slot];
        if (v.pfParts[j] != t.id || (t.paired() && v.pfParts[j + 1] != t.id)) return false;
    }
    return true;
}
inline Result propose(const RoomSnapshot& s, const Profiles& genes, const World& w, Options cfg,
                      const Goals& goals, const std::set<Mask>& inherited, px::Progress progress,
                      bool production) {
    Result out;
    if (!valid(goals) || !s.valid || !s.in_house || s.suspended || cfg.pureParty < 1 || cfg.pureParty > 4 ||
        !w.effects || !w.resources || !w.defenseKnown || w.defense() || !w.outside.empty() || w.visitorId)
        return out;
    if (cfg.minRoster < 0 || cfg.minRoster > 64 || cfg.pureExtra < 0 || cfg.pureExtra > 4 || s.game_day < 0 ||
        w.rooms.empty() || pipeOccupant(s))
        return out;
    for (auto m : inherited)
        if (!m || m >= (1u << goals.size())) return out;
    cfg.autoAdmit = false;
    cfg.focus.clear();
    Rows rows;
    Kinship kin{w.family};
    for (const auto& cat : s.cats)
        if (home(cat.location_key)) {
            if (!genes.count(cat.id) || !cat.details.valid || !cat.id || rows.count(cat.id) ||
                !w.family.count(cat.id) || !w.aura.count(cat.id) || !w.rooms.count(cat.location_key))
                return {};
            auto& v = genes.at(cat.id);
            if (!v.complete || v.dead || !v.gearKnown || v.aging < 0 || v.aging > 2 || !cat.active ||
                cat.record_only || !v.seed || v.seed == UINT64_MAX || !cat.component || !cat.location ||
                cat.details.age < 0 || !cat.parents.valid || w.family.at(cat.id) != cat.parents.ids)
                return {};
            // Retirement only prevents another departure.
            Mask m = hits(v, goals);
            out.available |= m;
            rows[cat.id] = {&cat, &v, m,
                            genetic7(cat) == 7 && cat.details.inbreeding >= 0 &&
                                cat.details.inbreeding <= .10 && !v.slots && !birthDefects(v, true) &&
                                acceptable(v),
                            youngDonor(v)};
        }
    if (rows.empty()) return {};
    std::map<std::string, int> residents;
    for (auto& [i, r] : rows) ++residents[r.cat->location_key];
    for (auto& [k, r] : w.rooms)
        if (r.count != residents[k]) return {};
    // One safety path for tracked and untracked plans, including days after extinction.
    std::vector<Link> links;
    for (auto& [i, a] : rows)
        for (auto& [j, b] : rows)
            if (i < j && compatible(a, b)) {
                double f = kin.estimate(i, j);
                if (f >= 0 && f <= .10) links.push_back({i, j});
            }
    std::vector<std::pair<Mask, IDs>> filters;
    std::set<std::pair<IDs, bool>> seen;
    auto add = [&](Mask m) {
        if (!m || filters.size() >= 32) return;
        IDs ids;
        for (auto& [i, r] : rows)
            if ((r.mark & m) == m) ids.insert(i);
        if (!ids.empty() && seen.insert({ids, inherited.count(m) != 0}).second) filters.emplace_back(m, ids);
    };
    if (!out.available) filters.emplace_back(0, IDs{});
#include "px2_portfolio.inl"
    if (goals.size() <= 3) {
        for (unsigned k = 0; k < goals.size(); ++k) add(1u << k);

        for (auto& [i, r] : rows)
            if (count(r.mark) > 2) add(r.mark);
        for (unsigned i = 0; i < goals.size(); ++i)
            for (unsigned j = i + 1; j < goals.size(); ++j) add((1u << i) | (1u << j));
        add(out.available);
    }
    Mask urgent = 0;
    for (unsigned k = 0; k < goals.size(); ++k) {
        int n = 0;
        Id last = 0;
        for (auto& [i, r] : rows)
            if (r.mark & (1u << k)) {
                ++n;
                last = i;
            }
        if (n == 1 && eligible(*rows.at(last).cat, *rows.at(last).genes)) urgent |= 1u << k;
    }
    std::function<double(Id, Id, double, double, double)> bonus;
    {
        // Compute only from observable adults. No survival or random outcomes.
        bonus = [&](Id i, Id j, double f, double rate, double stim) {
            if (f < 0 || rate <= 0) return 0.;
            const auto& a = rows.at(i);
            const auto& b = rows.at(j);
#include "px2_scoring.inl"
            double relief = 0;
            if (urgent & (a.mark | b.mark))
                for (unsigned k = 0; k < goals.size(); ++k)
                    if ((urgent & (a.mark | b.mark)) & (1u << k)) {
                        bool old = (a.mark & (1u << k) ? a : b).genes->aging;
                        relief += (old ? 190 : 100) *
                                  std::min(1., rate * inheritance(goals[k], *a.genes, *b.genes, f, stim)) *
                                  (f <= .10 ? 1. : .6);
                    }
            if (f > .10) return relief;
            double quality = fullChance(*a.cat, *b.cat, stim);
            double joint = 1 - .2 * count(out.available) / 11;
            for (unsigned k = 0; k < goals.size(); ++k)
                if (out.available & (1u << k)) joint *= inheritance(goals[k], *a.genes, *b.genes, f, stim);
            double score = 0;
            score += rate * quality * (18 + 66 * joint);
            score += std::max(0., .10 - f) * 360 + 20 * (a.clean && b.clean);
            return score + relief;
        };
    }
    Rank best{};
    auto attempt = [&](Options options) {
        for (const auto& [m, ids] : filters) {
            unsigned first = 0;
            while (m && !(m & (1u << first))) ++first;
            options.focus = m ? goals[first].key() : "";
            World world = w;
            world.transmittedParts.erase(options.focus);
            if (inherited.count(m)) world.transmittedParts.insert(options.focus);
            auto d = px::calculate(s, genes, std::move(world), options, {}, progress, m ? &ids : nullptr,
                                   m ? bonus : nullptr, &portfolio);
            ++out.proposals;
            auto& p = d.plan;
            if (!p.pure || !p.complete || p.incoming || p.remains || !p.purePreview ||
                (!p.safe && (cfg.trip == Options::Trip::Suggest || out.valid)) ||
                coverage(rows, p.pureKeep) != out.available)
                continue;
            bool ok = true;
            for (Id i : options.locked)
                if (rows.count(i) && !p.pureKeep.count(i)) ok = false;
            if (!ok) continue;
            IDs team;
            for (Id i : p.team)
                if (!p.pureKeep.count(i) || options.locked.count(i) || !team.insert(i).second ||
                    !px::canDepart(s, genes, w, options, p, i))
                    ok = false;
            // minRoster fills seats in the shared layout. The player host
            // checks it before each gift and asks before boarding below the floor.
            bool hold = !ok || coverage(rows, remaining(p)) != out.available;
            {
                auto left = remaining(p);
                bool protect = true;
                for (unsigned j = 0; j < goals.size(); ++j) {
                    int total = 0, kept = 0, stay = 0;
                    for (auto& [id, row] : rows)
                        if (row.young && (row.mark & (1u << j))) {
                            ++total;
                            kept += p.pureKeep.count(id);
                            stay += left.count(id);
                        }
                    int reserve = total > 3 ? 1 : std::min(2, total);
                    if (kept < reserve) protect = false;
                    if (stay < reserve) hold = true;
                }
                if (!protect) continue;
            }
            if (hold) {
                p.team.clear();
                p.pureFighters.clear();
                p.squad = {};
            }

            // Keep safe partial crews for the player's optional parent loans.
            hold |= int(p.team.size()) != cfg.pureParty;
            // Overflow permits surplus handling only. Any safe layout wins over it.
            Rank r = p.safe ? rank(p, rows, goals, out.available, links, kin, urgent) : Rank{};
            if (production && !hold && p.team.size() == 3 &&
                std::all_of(p.team.begin(), p.team.end(), [&](Id i) { return portfolio.fighter.at(i) > 0; }))
                std::get<2>(r) += 100.;
            if (!out.valid || !out.decision.plan.safe || r > best) {
                out.valid = true;
                best = r;
                out.held = hold;
                out.focus = m;
                out.decision = std::move(d);
            }
        }
    };
    attempt(cfg);
    if (!out.valid && out.available) {
        // Protect a complete cover, one lock per still-uncovered target at most.
        Mask missing = out.available;
        while (missing) {
            Id pick = 0;
            std::tuple<unsigned, bool, bool, Id> top{};
            for (auto& [i, r] : rows)
                if (r.mark & missing) {
                    auto value = std::make_tuple(count(r.mark & missing), r.young, r.clean, ~i);
                    if (!pick || value > top) {
                        top = value;
                        pick = i;
                    }
                }
            if (!pick) return out;
            cfg.locked.insert(pick);
            missing &= ~rows.at(pick).mark;
        }
        ++out.retries;
        attempt(cfg);
    }
    return out;
}
} // namespace mewkit::px2
