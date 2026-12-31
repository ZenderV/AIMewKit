// Inside propose(). Only observed cats contribute. Existing single-goal score remains a control.
px::Portfolio portfolio;
const Mask all = (1u << goals.size()) - 1;
const bool advanced = goals.size() >= 4;
portfolio.advanced = advanced;
int supply[10] = {}, adults[10] = {};
int ceiling = 0;
for (auto& [i, r] : rows) ceiling = std::max(ceiling, int(count(r.mark)));
Mask scarce = 0;
for (auto& [i, r] : rows) {
    for (unsigned j = 0; j < goals.size(); ++j)
        if (r.mark & (1u << j)) {
            ++supply[j];
            adults[j] += eligible(*r.cat, *r.genes);
        }
}
for (unsigned j = 0; j < goals.size(); ++j)
    if (supply[j] && supply[j] <= 2) scarce |= 1u << j;
auto merit = [&](Id i) {
    auto& r = rows.at(i);
    unsigned n = count(r.mark);
    double value = 0;
    if (advanced) {
        double f = r.cat->details.inbreeding;
        double strength = genetic7(*r.cat);
        value = 28 * n + 1.6 * n * n + 22 * strength + 55 * (strength == 7) + 80 * r.clean;
        value += (f <= .1 ? 95. : 0.) + (f <= .05 ? 65. : 0.) - 240 * std::max(0., f - .1);
        if (r.cat->details.age < 2) value += 75;
        if (r.genes->slots || birthDefects(*r.genes, true)) value -= 130;
        if (n == 0) value *= .25;
        if (r.genes->aging) value *= .64;
        for (unsigned j = 0; j < goals.size(); ++j)
            if (r.mark & (1u << j)) value += (supply[j] <= 2 ? 115 : 40. / supply[j]) * (r.young ? 1. : .5);
    }
    return value;
};
for (auto& [i, r] : rows) {
    portfolio.mask[i] = r.mark;
    portfolio.stock[i] = merit(i);
    portfolio.fighter[i] =
        advanced && r.mark == all && genetic7(*r.cat) == 7 && !r.genes->slots && !birthDefects(*r.genes, true)
            ? 1000
            : 0;
    {
        if (!acceptable(*r.genes)) {
            portfolio.stock[i] -= 115;
            portfolio.fighter[i] = 0;
        }
        if (!completeSides(*r.genes, goals)) portfolio.fighter[i] = 0;
    }
    portfolio.fragile[i] = bool(r.mark & scarce);
    if ((r.mark & scarce) && advanced)
        for (unsigned j = 0; j < goals.size(); ++j)
            if ((r.mark & (1u << j)) && supply[j] == 1) portfolio.essential.insert(i);
    int empty = 0;
    for (int j = 0; j < 10; ++j) {
        bool free = true;
        for (int k = indices[j]; k <= indices[j] + int(j >= 4 && j <= 8); ++k)
            free &= pf::kind(k, r.genes->pfParts[k]) == 0;
        empty += free;
    }
    portfolio.explore[i] = empty && !portfolio.fragile[i] && !cfg.locked.count(i) && !r.genes->retired;
}
{
    // Avoid spending the last full-seven breeders. Protect a small core
    // even when all current full-sevens have elevated F.
    std::vector<std::pair<double, Id>> core;
    for (auto& [i, r] : rows)
        if (r.young && genetic7(*r.cat) == 7) {
            double best = 0;
            for (auto [a, b] : links)
                if (a == i || b == i) {
                    auto& other = rows.at(a == i ? b : a);
                    best = std::max(best, 20 * fullChance(*r.cat, *other.cat, 20.) + count(other.mark));
                }
            core.emplace_back(3 * count(r.mark) + best + 8 * r.clean - r.cat->details.age * .3, i);
        }
    std::sort(core.rbegin(), core.rend());
    if (core.size() <= 6)
        for (int k = 0; k < std::min(3, int(core.size())); ++k) portfolio.essential.insert(core[k].second);
}
{
    // Secure two high-coverage adults to carry the next litter, before
    // spending the surplus on an expedition.
    std::vector<std::pair<double, Id>> anchors;
    for (auto& [i, r] : rows)
        if (r.young && r.mark == all && genetic7(*r.cat) == 7 && r.cat->details.age >= 2)
            anchors.emplace_back(100 * r.clean + 20 * acceptable(*r.genes) - r.cat->details.age, i);
    std::sort(anchors.rbegin(), anchors.rend());
    if (production) {
        // Reserve the two compatible routes below instead of extra anchors.
        for (auto& [i, r] : rows)
            if (r.young && genetic7(*r.cat) == 7 && count(r.mark) + 1 >= goals.size())
                portfolio.stock[i] += 100;
    } else if (anchors.size() <= 5)
        for (int j = 0; j < std::min(2, int(anchors.size())); ++j)
            portfolio.essential.insert(anchors[j].second);
}
std::map<Link, double> routeBonus;
// One-step look-ahead. A partial cross may have a valuable future mate
// even when that cross alone cannot supply the player's ten targets.
if (cfg.tenTargets && out.available == all) {
    std::map<Id, double> support;
    for (auto [i, j] : links) {
        auto& a = rows.at(i);
        auto& b = rows.at(j);
        if (!a.young || !b.young) continue;
        double q = fullChance(*a.cat, *b.cat, 15.);
        if (q <= 0) continue;
        double f = kin.estimate(i, j);
        double rate = std::min(2., a.genes->fertility * b.genes->fertility) *
                      std::min(1., 1.2 * mateWeight(*a.cat, *a.genes, *b.cat, *b.genes)) *
                      std::min(1., 1.2 * mateWeight(*b.cat, *b.genes, *a.cat, *a.genes));
        if (rate <= 0) continue;
        double ch[10] = {};
        for (unsigned t = 0; t < 10; ++t) ch[t] = inheritance(goals[t], *a.genes, *b.genes, f, 15.);
        double top = 0;
        for (auto& [k, r] : rows) {
            if (i == k || j == k || !r.young || (a.mark | b.mark | r.mark) != all || genetic7(*r.cat) != 7 ||
                !acceptable(*r.genes))
                continue;
            double x = kin.estimate(i, k), y = kin.estimate(j, k);
            if (x < 0 || y < 0 || x + y > .20) continue;
            // Conditional two-generation score. Average the two parental
            // contributions for the second generation, with no assumed sex.
            double future = q * rate;
            for (unsigned t = 0; t < 10; ++t) {
                double present = inheritance(goals[t], *r.genes, *r.genes, 0., 0.);
                future *= .5 * (present + ch[t]);
            }
            if (future <= 0) continue;
            double value = std::sqrt(future);
            support[k] = std::max(support[k], value);
            top = std::max(top, value);
        }
        if (top > 0) {
            routeBonus[{i, j}] += 1550 * top;
            routeBonus[{j, i}] += 1550 * top;
        }
    }
    for (auto [id, v] : support) portfolio.stock[id] += 400 * v;
}

if (advanced) {
    // Keep the two independent matings that best combine complementary
    // parts with strong underlying attributes. Links already check kinship.
    IDs reserved;
    for (int pass = 0; pass < 2; ++pass) {
        double top = 0;
        Id x = 0, y = 0;
        for (auto [i, j] : links) {
            if (reserved.count(i) || reserved.count(j)) continue;
            auto& a = rows.at(i);
            auto& b = rows.at(j);
            if ((a.mark | b.mark) != all || !a.young || !b.young) continue;
            double grade = fullChance(*a.cat, *b.cat, 20.);
            if (!grade) continue;
            double value = grade * std::pow(.58, goals.size() - count(a.mark & b.mark));
            if (value > top) {
                top = value;
                x = i;
                y = j;
            }
        }
        if (top < .02) break;
        reserved.insert(x);
        reserved.insert(y);
    }
    portfolio.essential.insert(reserved.begin(), reserved.end());
}
{
    // Never spend both young routes in a single plan. When more exist,
    // verify the final crew and cull together before accepting the plan.
    for (unsigned j = 0; j < goals.size(); ++j) {
        std::vector<std::pair<double, Id>> successors;
        for (auto& [i, r] : rows)
            if ((r.mark & (1u << j)) && r.young)
                successors.emplace_back(merit(i) + 50 * (r.cat->details.age <= 12), i);
        if (successors.size() <= 3) {
            std::sort(successors.rbegin(), successors.rend());
            for (size_t k = 0; k < std::min(size_t(2), successors.size()); ++k)
                portfolio.essential.insert(successors[k].second);
        }
    }
}
if (advanced) {
    // Keep the best one or two juveniles only if they cannot be replaced
    // by an equal or better adult. Their value is rechecked every morning.
    int strong = 0;
    std::vector<Id> young;
    for (auto& [i, r] : rows)
        if (count(r.mark) >= unsigned(std::max(1, ceiling - 1)) && genetic7(*r.cat) == 7) {
            if (r.cat->details.age < 2)
                young.push_back(i);
            else if (r.young)
                ++strong;
        }
    std::stable_sort(young.begin(), young.end(), [&](Id a, Id b) { return merit(a) > merit(b); });
    for (Id i : young)
        if (strong++ < 3) portfolio.essential.insert(i);
}
if (advanced) {
    // Reserve the most useful new bridge to the older high-coverage cats.
    std::vector<std::pair<double, Id>> candidates;
    for (auto& [i, r] : rows)
        if (r.mark && r.cat->details.age < 2 && r.young) {
            double fit = 0;
            for (auto& [j, v] : rows)
                if (v.mark && i != j && eligible(*v.cat, *v.genes)) {
                    double f = kin.estimate(i, j);
                    if (f < 0 || f > .10) continue;
                    auto adult = *r.cat;
                    adult.details.age = 2;
                    if (!matchesPair(adult, *r.genes, *v.cat, *v.genes)) continue;
                    double grade = fullChance(adult, *v.cat, 15.);
                    fit = std::max(fit, 12 * double(count(v.mark | r.mark)) + 75 * grade + 40 * (f < .06));
                }
            if (fit > 0) candidates.push_back({merit(i) + fit, i});
        }
    std::sort(candidates.rbegin(), candidates.rend());
    for (int k = 0; k < std::min(int(candidates.size()), 2); ++k)
        portfolio.essential.insert(candidates[k].second);
}
if (advanced) {
    // Preserve low-relatedness pathways only while they remain scarce.
    std::vector<std::pair<double, Id>> roots;
    int finished = 0;
    for (auto& [i, r] : rows) finished += r.mark == all && r.clean;
    for (auto& [i, r] : rows) {
        unsigned m = count(r.mark);
        if (m + 1 >= goals.size() && r.clean && r.young && finished <= 4 && (!finished || m == goals.size()))
            roots.emplace_back(100 * m - r.cat->details.age, i);
        if (m >= 4 && r.young && r.cat->details.inbreeding <= .06) portfolio.stock[i] += 70;
    }
    std::sort(roots.rbegin(), roots.rend());
    for (unsigned j = 0; j < std::min(3u, unsigned(roots.size())); ++j)
        portfolio.essential.insert(roots[j].second);
}
if (advanced) {
    // Reserve the best compatible route, including both sides of the pair.
    std::pair<Id, Id> chosen{};
    double best = 0;
    for (auto [i, j] : links) {
        auto& a = rows.at(i);
        auto& b = rows.at(j);
        if (!a.clean || !b.clean || a.mark != all || b.mark != all) continue;
        double score = 100. + a.young + b.young - kin.estimate(i, j);
        if (score > best) {
            best = score;
            chosen = {i, j};
        }
    }
    if (best) {
        portfolio.essential.insert(chosen.first);
        portfolio.essential.insert(chosen.second);
    }
}
if (production) {
    for (auto& [i, r] : rows)
        if (r.young) {
            int n = count(r.mark);
            if (portfolio.fighter.at(i)) portfolio.stock[i] += 260;
            if (n >= 9 && genetic7(*r.cat) == 7) portfolio.stock[i] += 100;
        }
}
portfolio.all = out.available;
// Consider a rare underrepresented group, the best observed block and its complement.
std::vector<unsigned> order;
for (unsigned j = 0; j < goals.size(); ++j)
    if (supply[j]) order.push_back(j);
std::stable_sort(order.begin(), order.end(), [&](unsigned x, unsigned y) {
    return std::tie(supply[x], adults[x]) < std::tie(supply[y], adults[y]);
});
if (goals.size() > 3) {
    if (!order.empty()) add(1u << order.front());
    add(out.available);
    Mask peak = 0;
    double best = -1;
    for (auto& [i, r] : rows)
        if (r.mark) {
            double x = 10 * count(r.mark) + r.clean + r.young;
            if (x > best) {
                best = x;
                peak = r.mark;
            }
        }
    add(peak);
    if (peak != out.available) add(out.available & ~peak);
    if (!order.empty()) add(1u << order.back());
    if (filters.size() > 3) filters.resize(3);
}
