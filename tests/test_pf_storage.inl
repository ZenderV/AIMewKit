void storageCases(RoomSnapshot s, Profiles g, World w, Today a) {
    px::PlayerStudy study;
    a.pureKeep = {1, 2};
    f::Job job;
    for (Id id = 1; id <= 10; ++id) job.items.push_back(item(id, "special_foodbox"));
    auto verify = [&](char suffix, bool active, bool explore) {
        w.slot = "steamcampaign01-" + std::string(16, suffix);
        auto& history = study.record.history;
        history.active = active;
        history.explore = explore;
        history.targets.slot = w.slot;
        a.projected = w.rooms;
        click(s, g, w, a, job, study, w.slot);
    };
    verify('1', false, false);
    for (auto name : {"room:Floor1_Small", "room:Floor2_Large", "room:Floor2_Small"}) {
        CatLocation l;
        l.key = name;
        l.kind = LocationKind::Room;
        l.component = s.locations.size() + 1;
        s.locations.push_back(l);
        w.rooms[name] = {};
        if (w.rooms.size() == 4) verify('2', true, true);
    }
    verify('3', true, true);
    verify('4', true, false);

    // Restrict the packet to one legal two-cell shelf footprint. The room
    // geometry and final occupancy are still verified against the real board.
    auto box = item(20, "special_foodbox");
    auto idol = item(21, "special_comfortidol");
    idol.room = "Floor1_Large";
    idol.grid = 1;
    idol.actor = 121;
    idol.x = 1 - pf::definition(idol.key).left;
    idol.y = 1 - pf::definition(idol.key).bottom;
    w.rooms.at(a.nursery).sum.comfort = 5;
    a.projected = w.rooms;
    px::LivePlan locked;
    locked.fixed = a;
    job.items = {box, idol};
    auto tight = [&] {
        auto d = pf::demand(s, g, w, a, study, job, {});
        auto h = puref::parse(d.input.c_str());
        for (auto& room : h.rooms) {
            std::string mask(room.grid.size(), '1');
            if (room.name == idol.room) {
                mask[1] = mask[2] = '2';
                mask[1 + room.stride()] = mask[2 + room.stride()] = mask[1 + 2 * room.stride()] = '0';
            }
            auto pos = d.input.find(room.grid, d.input.find("\n" + room.name + " "));
            CHECK(pos != std::string::npos);
            d.input.replace(pos, room.grid.size(), mask);
        }
        return pf::placeStorage(d, job, s, w, locked);
    };
    auto plan = tight();
    CHECK(plan.steps.size() == 2 && plan.steps.front().id == 21 && plan.steps.front().room.empty());
    CHECK(plan.finalRows.at(20).room == idol.room && plan.finalRows.at(21).room.empty());
    job.items.back().key = "special_fightidol";
    CHECK(tight().steps.empty());
    std::cout << "Storage: old stock, 2/4/5 rooms, exploration off, 10 receipts, clearance and blockers OK\n";
}
