// Game-free regression tests of the actual stock and party selection headers.
#include <algorithm>
#include <cassert>
#include <iostream>
#include <tuple>
#include <vector>
#include "px_crew.hpp"

int main() {
    using namespace px_crew;
    assert(pure_stock::healthyFull(7, .10, true));
    assert(!pure_stock::healthyFull(7, .101, true));
    assert(!pure_stock::healthyFull(7, -1, true));
    assert(!pure_stock::healthyFull(6, .01, true));
    assert(!pure_stock::healthyFull(7, .01, false));
    auto safe = [](const auto&) { return true; };
    std::vector<Row> cats(9);
    for (auto& c : cats) {
        c.ready = c.full = c.healthy = c.fertile = c.adult = true;
        c.f = .05;
        c.mask = 127;
    }
    cats[0].parent = true;
    cats[1].carrier = true;
    cats[1].score = 105;
    for (int x = 1; x <= 4; ++x) {
        auto team = select(cats, 1, false, x, safe, false);
        assert(int(team.team.size()) == x);
        for (int i : team.team) assert(i != 0 && i != 1);
    }
    cats[2].carrier = cats[3].carrier = true;
    auto team = select(cats, 2, true, 3, safe, true);
    assert(team.stable && team.team.front() == 1 && team.after.sources == 2);
    assert(select(cats, 2, true, 3, [](const auto&){ return false; }, true).team.empty());
    std::cout << "Stock, kinship thresholds, succession and party tests passed\n";
}
