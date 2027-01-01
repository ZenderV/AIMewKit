void exploration(RoomSnapshot s, Profiles g, World w, Today a) {
    auto slot = "steamcampaign01-" + std::string(16, 'd');
    w.slot = slot;
    auto lab = a.nursery;
    CatLocation l;
    l.key = "room:Floor1_Small";
    l.kind = LocationKind::Room;
    l.component = 4;
    s.locations.push_back(l);
    w.rooms[l.key] = {};
    w.rooms.at(lab).sum.comfort = 6;
    a.pureKeep = {1, 2};
    a.projected = w.rooms;
    px::PlayerStudy study;
    auto& history = study.record.history;
    history.active = true;
    history.targets.slot = slot;
    history.targets.goals = {{2, 759}};
    f::Job job;
    job.items = {item(1, "set_monster_chair"), item(2, "special_evolutionidol"), item(3, "special_fightidol")};
    job.items[0].flags = 2;
    click(s, g, w, a, job, study, slot);
    f::Job sample;
    sample.items = {item(5, "set_sewer_sink")};
    auto solve = [](const pf::Demand& d, const f::Job& job) {
        return pf::preflight(d.input, solver(d.input.c_str()), job, {});
    };
    auto labPlan = [&] {
        a.projected = w.rooms;
        auto d = pf::demand(s, g, w, a, study, sample, {});
        auto result = solve(d, sample);
        px::LivePlan locked;
        locked.fixed = a;
        if (!result.steps.empty()) CHECK(pf::safeAfter(pf::index(sample), result.finalRows, s, w, locked));
        return result;
    };
    // A main room keeps its reserved health tier under joint scoring.
    w.rooms.at(lab).sum.health = 5;
    CHECK(labPlan().steps.empty());
    w.rooms.at(lab).sum.health = 12;
    CHECK(labPlan().steps.size() == 1);
    w.rooms.at(lab).sum.health = 0;
    CHECK(labPlan().steps.empty());
    sample.items.push_back(item(6, "special_healthidol"));
    auto pair = labPlan();
    CHECK(pair.steps.size() == 2 && pair.steps.front().id == 6 && pair.steps.back().id == 5);
    CHECK(!pf::ordinaryEvolution(sample.items[1]) && pf::ordinaryEvolution(sample.items[0]));
    auto combined = sample;
    combined.items[0].id = 2;
    auto other = study;
    auto secondSlot = "steamcampaign01-" + std::string(16, 'b');
    other.record.history.targets.slot = secondSlot;
    auto house = w;
    house.slot = secondSlot;
    click(s, g, house, a, combined, other, secondSlot);
    sample.items[1].flags = 2;
    CHECK(labPlan().steps.empty());
    sample.items.clear();
    for (auto key : {"special_healthidol", "special_comfortidol", "special_stimulationidol", "special_appealidol",
                     "special_suppressoridol", "special_fightidol", "special_foodbox", "special_evolutionidol"})
        sample.items.push_back(item(10 + sample.items.size(), key));
    auto parsed = puref::parse(pf::packet(s, g, w, a, sample, "stable", {}).c_str());
    CHECK(std::count_if(parsed.catalog.begin(), parsed.catalog.end(), [](auto& i) { return i.mobile(); }) == 4);
    for (auto& i : parsed.catalog)
        CHECK(i.mobile() == (*std::max_element(i.value.begin(), i.value.end()) == 5 && i.name != "special_suppressoridol"));
    CHECK(!pf::ordinaryEvolution(sample.items[4]) && !pf::ordinaryEvolution(sample.items[5]));
    auto demand = pf::demand(s, g, w, a, study, job, {});
    auto home = puref::parse(demand.input.c_str());
    CHECK(home.carriers == 1 && home.rooms.front().transfer && home.rooms.front().sole);
    rejects([&] { puref::parse((demand.input + " junk").c_str()); });
    auto place = solve(demand, job);
    CHECK(place.steps.size() == 1 && place.steps[0].id == 2 && place.steps[0].room == lab.substr(5));
    auto& chair = job.items.at(1);
    pf::apply(chair, place.steps[0]);
    chair.grid = 1;
    chair.actor = 7;
    w.rooms.at(lab).sum.add(decor::catalog().at(chair.key).value);
    w.rooms.at(lab).tenRoom = -1;
    a.projected = w.rooms;
    auto next = pf::demand(s, g, w, a, study, job, {});
    CHECK(solve(next, job).steps.empty());
    CHECK(std::string(solver(next.input.c_str())).find("error") != 0);
    {
        // Hold ordinary utility at 100%. A shortfall in this room can still
        // open the drawer, but exactly 90% must leave old stock untouched.
        auto house = w;
        auto fixed = a;
        auto copies = job;
        copies.items.push_back(item(4, chair.key));
        copies.items.push_back(item(5, chair.key));
        auto& z = house.rooms.at(lab).sum;
        z.comfort = z.health = z.stim = z.appeal = 100;
        auto request = [&](int evolution, const pf::Rows& owned = {}) {
            z.evolution = evolution;
            fixed.projected = house.rooms;
            return pf::demand(s, g, house, fixed, study, copies, {}, owned);
        };
        auto low = request(44);
        auto state = puref::parse(low.input.c_str());
        CHECK(state.lab >= 0 && state.rooms[state.lab].pieces.front().pinned);
        auto automatic = puref::parse(request(44, {{2, chair}}).input.c_str());
        CHECK(!automatic.rooms[automatic.lab].pieces.front().pinned);
        auto refill = solve(low, copies);
        CHECK(refill.before > .90 && refill.mode == "global" && !refill.steps.empty());
        CHECK(pf::equal(refill.finalRows.at(2), chair));
        for (auto& step : refill.steps) CHECK(step.room == lab.substr(5));
        auto enough = solve(request(45), copies);
        CHECK(enough.mode == "new" && enough.steps.empty());
        auto off = study;
        off.record.history.explore = false;
        auto idle = pf::demand(s, g, house, fixed, off, copies, {});
        CHECK(puref::parse(idle.input.c_str()).lab < 0 && solve(idle, copies).steps.empty());
    }
    auto path = std::filesystem::current_path() / "explore-test.txt";
    pf::Ledger now{slot, "single", 11, 3, pf::index(job)};
    pf::Exploration ledger;
    ledger.load(path, now);
    CHECK(ledger.due(history));
    ledger.owned.rows.emplace(2, chair);
    ledger.enabled = true;
    ledger.reviewed = 11;
    ledger.save(path);
    pf::Exploration reload;
    reload.load(path, now);
    CHECK(!reload.due(history));
    reload.owned.day = 20;
    CHECK(!reload.due(history));
    reload.owned.day = 21;
    CHECK(reload.due(history));
    history.explore = false;
    auto back = pf::withdraw(next, job, reload.owned.rows);
    CHECK(back.steps.size() == 1 && back.steps[0].id == 2 && back.steps[0].room.empty());
    CHECK(back.finalRows.at(2).room.empty() && pf::equal(back.finalRows.at(1), job.items[0]));
    now.rows.at(2).x++;
    reload.load(path, now);
    CHECK(reload.owned.rows.empty() && pf::withdraw(next, job, reload.owned.rows).steps.empty());
    CHECK(std::filesystem::remove(path));
    std::cout << "PF3/PF4 transfer, joint layout, 90% boundary, ownership and withdrawal OK\n";
}
