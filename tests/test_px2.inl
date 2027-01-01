// Run the actual player boundary on an isolated save identity.
void testPx2(mewkit::RoomSnapshot s, mewkit::Profiles g, mewkit::World w, mewkit::Options cfg) {
    using namespace mewkit;
    namespace fs = std::filesystem;
    auto folder = fs::temp_directory_path() / ("AIMewKit-px2-" + std::to_string(GetCurrentProcessId()));
    CHECK(fs::create_directory(folder));
    w.slot = "steamcampaign01-" + std::string(16, 'a');
    s.scene = 10;
    w.crossed = true;
    for (auto key : {"room:Floor1_Small", "room:Floor2_Large", "room:Floor2_Small"}) {
        CatLocation loc;
        loc.key = key;
        loc.component = s.locations.size() + 1;
        loc.kind = LocationKind::Room;
        s.locations.push_back(loc);
        w.rooms[key].sum.comfort = 4;
    }
    CatLocation box;
    box.key = w.box;
    box.kind = LocationKind::Box;
    box.component = 12;
    s.locations.push_back(box);
    for (int j = 0; j < 12; ++j) {
        auto c = s.cats.at(j % 4);
        auto& room = s.locations.at(2 + j / 4);
        c.id = s.cats.size() + 1;
        c.component = 100 + c.id;
        c.location_key = room.key;
        c.location = room.component;
        ++w.rooms.at(room.key).count;
        g[c.id] = g.at(1);
        g[c.id].seed = 300 + c.id;
        w.family[c.id] = {};
        w.canBox.insert(c.id);
        w.aura[c.id] = {};
        s.cats.push_back(c);
    }
    for (auto& c : s.cats) {
        c.details.genetic.fill(7);
        c.details.real.fill(7);
    }
    auto old = folder / ("breeding-" + w.slot + ".txt");
    px::BreedingRecord legacy;
    legacy.first = 21;
    legacy.pair = 35;
    legacy.day = 40;
    legacy.twins = true;
    legacy.seen = 36;
    legacy.inherited = 37;
    auto original = legacy.encode(w.slot);
    CHECK(same_day::write(old, original));
    px::PlayerStudy study;
    auto poll = [&] {
        for (int j = 0; j < 2; ++j)
            study.poll(s, g, folder, w.slot, 1, true, [](Id, std::array<Id, 2>&) { return false; }, true);
        CHECK(study.ready());
    };
    poll();
    auto& h = study.record.history;
    CHECK(h.targets.goals.size() == 1 && h.targets.goals[0].id == 759 && h.targets.inherited.count(1));
    CHECK(study.record.first == 21 && study.record.pair == 35 && h.explore && !h.active);
    auto small = w;
    for (auto& [key, r] : small.rooms) r.sum.comfort = 3;
    CHECK(!study.activate(small)); // five rooms but only 35 places
    small.rooms.erase("room:Floor2_Small");
    for (auto& [key, r] : small.rooms) r.sum.comfort = 5;
    auto three = small;
    three.rooms.erase("room:Floor2_Large");
    for (auto& [key, r] : three.rooms) r.sum.comfort = 10;
    CHECK(!study.activate(three)); // capacity alone cannot unlock exploration
    small.rooms.at("room:Floor1_Small").sum.comfort = 4;
    CHECK(!study.activate(small));
    small.rooms.at("room:Floor1_Small").sum.comfort = 5;
    CHECK(study.activate(small) && h.active); // exactly four rooms and 36 places
    auto file = study.file;
    CHECK(file != old && same_day::read(old) == original);
    CHECK(!study.choose(s, g, {{3, 300}}, true)); // no such resident
    px2::Goals goals = {{2, 759}, {3, 300}, {1, 300}, {4, 300}, {5, 301},
                        {6, 300}, {7, 300}, {8, 300}, {9, 300}, {0, 301}};
    CHECK(px2::valid(goals));
    for (auto& [id, v] : g)
        for (auto t : goals) {
            int k = px2::indices[t.slot];
            v.pfParts[k] = t.id;
            if (t.paired()) v.pfParts[k + 1] = t.id;
            v.markPart(t.key(), t.slot == 4 ? 3 : t.slot == 5 ? 4 : 0);
        }
    poll();
    auto stale = g;
    stale.at(1).dead = true;
    stale.erase(2);
    auto visible = px2::inventory(s, stale);
    for (auto& [part, ids] : visible) CHECK(!ids.count(1) && !ids.count(2));
    CHECK(!study.choose(s, stale, goals, true));
    CHECK(study.choose(s, g, goals, true));
    CHECK(h.targets.inherited.count(1) && px2::completeSides(g.at(1), goals));
    auto half = g.at(1);
    half.pfParts[5] = 0;
    CHECK(px2::hits(half, goals) == 1023 && !px2::completeSides(half, goals));
    cfg.minRoster = 0;
    cfg.pureParty = 3;
    cfg.pureExtra = 3;
    w.rooms.at("room:Attic").sum.evolution = 6;
    w.rooms.at("room:Attic").tenRoom = -1;
    px::LivePlan plan;
    Today today;
    CHECK(plan.update(study, s, g, w, cfg, 1, false, false, today) == px::LiveStatus::Ready);
    CHECK(today.team.empty() && today.safe && today.pure);
    {
        auto partial=g;
        partial.erase(20);
        px::PlayerStudy check=study;
        fixture::observe(check,s,partial,w);
        px::LivePlan filtered;
        Today next;
        CHECK(filtered.update(check,s,partial,w,cfg,1,false,false,next)==px::LiveStatus::Ready);
        CHECK(next.safe&&next.housed==20&&next.pureKeep.count(20));
        CHECK(next.cats.at(20).target==s.cats.back().location_key);
        CHECK(check.record.history.targets.goals==goals);
    }
    plan.pin();
    CHECK(study.choose(s, g, goals, false));
    CHECK(plan.update(study, s, g, w, cfg, 1, false, false, today) == px::LiveStatus::Changed);
    CHECK(study.choose(s, g, goals, true));
    // A same-day return uses the morning policy. Transmission requires a new
    // kitten with both parents housed together on the preceding night.
    auto lineage = h;
    lineage.targets.goals.resize(2);
    lineage.targets.inherited.clear();
    lineage.prior.cats.at(2).room = lineage.prior.cats.at(1).room;
    auto morning = lineage.prior;
    auto nextDay = s;
    morning.day = ++nextDay.game_day;
    auto baby = morning.cats.rbegin()->first + 1;
    auto& kid = morning.cats[baby];
    kid.room = morning.cats.at(1).room;
    kid.young = true;
    kid.parents = {1, 2};
    auto family = g;
    family[baby] = family.at(1);
    lineage.observe(nextDay, family, morning, s.game_day);
    CHECK(lineage.targets.inherited.size() == 3 && lineage.targets.inherited.count(3));
    nextDay.game_day += 2;
    morning.day = nextDay.game_day;
    lineage.observe(nextDay, family, morning, s.game_day + 1);
    CHECK(lineage.targets.inherited.empty());
    px::LivePlan boxPlan;
    BoxForecast post;
    CHECK(boxPlan.update(study, s, g, w, cfg, 1, false, false, today, true) == px::LiveStatus::Ready);
    px::dispatch(s, g, w, px::PlayerGoal(study, cfg), today, post);
    CHECK(today.playerExact && today.team.size() == 3 && post.added == 3);
    CHECK(h.firstFullTrip < 0 && h.returned < 0);
    fixture::g_snapshot = s;
    fixture::world = w;
    fixture::profiles = g;
    fixture::preferences = cfg;
    fixture::mkStudy = study;
    fixture::slotName = w.slot;
    fixture::watchError.clear();
    auto& hint = fixture::mkAvailability;
    hint.refresh(1);
    CHECK(hint.full && hint.party == 3);
    fixture::world.canBox.clear();
    hint.refresh(1);
    CHECK(!hint.full);
    fixture::world = w;
    hint.refresh(1);
    CHECK(hint.full);
    hint.refresh(2);
    CHECK(!hint.full);
    CHECK(fixture::mkStudy.record.history.firstFullTrip < 0);
    for (auto id : today.team) {
        CHECK(px2::completeSides(g.at(id), goals));
        g.at(id).retired = true;
    }
    poll();
    CHECK(h.firstFullTrip == s.game_day && h.returned == s.game_day);
    ++s.game_day;
    poll();
    CHECK(h.firstFullTrip == s.game_day - 1);
    auto edited = goals;
    for (int group : {2, 3, 6}) {
        px2::Target t{group, 0};
        for (int id = 1; id < 2000; ++id) {
            t.id = id;
            if (t.valid() && std::find(edited.begin(), edited.end(), t) == edited.end()) break;
        }
        CHECK(t.valid());
        g.at(1).pfParts[px2::indices[group]] = t.id;
        poll();
        for (auto& current : edited)
            if (current.slot == group) current = t;
        CHECK(study.choose(s, g, edited, true) && h.active && h.explore && h.targets.goals.size() == 10);
        CHECK(!h.targets.inherited.count(1) && h.firstFullTrip < 0);
        CHECK(plan.update(study, s, g, w, cfg, 1, false, false, today) == px::LiveStatus::Changed);
    }
    CHECK(study.choose(s, g, edited, false) && !h.explore);
    study = {};
    poll();
    CHECK(h.active && !h.explore && h.targets.goals == edited);
    CHECK(study.choose(s, g, {}, true) && h.explore && h.targets.inherited.empty());
    auto nextReturn = std::find_if(g.begin(), g.end(), [](auto& entry) { return !entry.second.retired; });
    CHECK(nextReturn != g.end());
    nextReturn->second.retired = true;
    poll();
    CHECK(h.returned == s.game_day);
    auto after = px::PlayerGoal(study, cfg).decide(s, g, w, false);
    CHECK(after.plan.pure && after.plan.team.empty());
    auto record = same_day::read(file);
    px::BreedingRecord decoded;
    CHECK(px::BreedingRecord::decode(record, w.slot, decoded));
    CHECK(!px::BreedingRecord::decode(record + "x", w.slot, decoded));
    CHECK(!px::BreedingRecord::decode(record, w.slot + "x", decoded));
    CHECK(fs::remove(old) && fs::remove(file) && fs::remove(folder));
    std::cout << "pureX 2.0 migration, takeover, ten targets, stale plan, replacement and return OK\n";
}
