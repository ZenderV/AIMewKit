from collections import Counter
from copy import deepcopy
import unittest

from sim.home import add_cat, apply, blank, demo, inspect, pair_report, run, step, upgrade
from sim.home.core.engine import Context
from sim.home.genetics.inheritance import skill_pool
from sim.home.household.settlement import aging_rates, damage, health
from sim.home.core.randoms import Stream, initial
from sim.home.core.state import MAIN
from sim.home.tests.scenarios import summary, two


class HouseholdTests(unittest.TestCase):
    def test_food_gate(self):
        s = blank()
        add_cat(s, food_multiplier=2)
        s["food"] = 1
        s["rooms"][MAIN]["effects"] = {"AutoFeedCat": 1}
        v = summary(s)
        self.assertEqual((v["food"], v["hungry"]), (1, 1))

    def test_starvation_and_reset(self):
        s = blank()
        add_cat(s)
        s["food"] = 0
        one = step(s)["state"]
        self.assertTrue(one["cats"][0]["hungry"])
        # The first night can leave waste, which would avert a starvation death.
        two = step(one,[{"op":"clean","room":MAIN}])["state"]
        self.assertFalse(two["cats"])
        self.assertEqual(two["graveyard"][0]["cause"], "starvation")
        food = step(one, [{"op":"supply", "food":1}])["state"]
        self.assertFalse(food["cats"][0]["hungry"])
        self.assertEqual(summary(food)["deaths"], 0)

    def test_substitution_preserves_hunger(self):
        for hungry in (True, False):
            s = blank()
            add_cat(s, hungry=hungry, diseases=["SCATOLOGICAL"])
            s["rooms"][MAIN]["waste"] = 1
            s["food"] = 0
            result = step(s)
            self.assertTrue(result["state"]["cats"][0]["hungry"])
            self.assertEqual(result["nights"][0]["summary"]["ate_waste"], int(hungry))

    def test_medical_job_only_modifies_effective_stats(self):
        s = two()
        c = s["cats"][0]
        c.update(job="Medic", stats=[5]*7)
        self.assertEqual(inspect(s)["cats"][0]["effective"], [5,4,7,5,4,7,5])
        self.assertEqual(c["stats"], [5]*7)
        self.assertAlmostEqual(pair_report(s, 1, 2)["weights"][1], 1.05)

    def test_morning_prefix(self):
        s = two()
        s.update(morning_prefix=True, weather="Snow")
        events = step(s, [{"op":"tink_reward"}], trace=True)["nights"][0]
        self.assertEqual([i[1] for i in events["draws"][:3]], ["actions","morning_prefix","feeding"])
        self.assertIn("morning_prefix", events["assumptions"])

    def test_history_capacity_and_retry(self):
        from sim.home.genetics.names import advance, index
        s = blank()
        # Seed 42 hits the .002 branch. Only an actual rename can select that pool.
        seed = Stream(initial(42))
        self.assertEqual(advance(s, seed, 0), (1, False))
        self.assertEqual(s["name_history"], [index()[1][2][int(.3030653113049855*2288)]])
        seed = Stream(initial(42))
        seed.word()
        seed.word()
        self.assertEqual(advance({}, seed, 0, rename=True), (1, True))
        s = blank()
        r = Stream(initial(1))
        advance(s, r, 0)
        self.assertEqual(r.draws, 6)
        s["name_history"] = [0]*499+s["name_history"]
        attempts, special = advance(s, Stream(initial(1)), 0)
        self.assertEqual((attempts, special), (2, False))
        self.assertEqual(len(s["name_history"]), 500)
        self.assertEqual([len(g) for g in index()[1]], [2483,1849,2288])

    def test_pending_visitors(self):
        s = blank()
        s["food"] = 0
        s["options"]["visitors"] = "model"
        a = step(s)["state"]
        self.assertTrue(a["cats"][0]["pending"])
        with self.assertRaises(ValueError):
            apply(a, [{"op":"return","id":1}])
        b = apply(a, [{"op":"accept", "id":1}])["state"]
        self.assertFalse(b["cats"][0]["away"])
        self.assertEqual(len(apply(a, [{"op":"dismiss", "id":1}])["state"]["cats"]), 3)
        self.assertEqual([c["id"] for c in step(a)["state"]["cats"]], [5,6,7,8])

    def test_mercy_clears_effects(self):
        s = blank()
        s["options"]["visitors"] = "model"
        s["food"] = 9
        s["rooms"][MAIN]["effects"] = {"ExtraStrayChance":20, "Appeal":30, "SpecialStrayChance":1}
        report = step(s)["nights"][0]
        invite, = [e for e in report["events"] if e["type"] == "invitations"]
        visitors = [e for e in report["events"] if e["type"] == "visitor"]
        self.assertEqual((invite["trials"],invite["count"],invite["mercy"]), (0,4,True))
        self.assertEqual([e["appeal"] for e in visitors], [30,0,0,0])
        self.assertEqual(sum(bool(e["template"]) for e in visitors), 1)
        self.assertEqual(invite["draw"], next(e["draw"] for e in report["phases"]
                                              if e["name"] == "visitors"))

    def test_invitation_limits_and_reset(self):
        s = blank()
        s.update(mercy_allowed=False, min_strays_tomorrow=9, special_stray_counter=0)
        s["options"]["visitors"] = "model"
        s["rooms"][MAIN]["effects"] = {"ExtraStrayChance":1.2}
        out = step(s)
        invite, = [e for e in out["nights"][0]["events"] if e["type"] == "invitations"]
        self.assertEqual((invite["trials"],invite["count"],invite["special"]), (2,6,.01))
        self.assertEqual(out["state"]["min_strays_tomorrow"],1)
        self.assertEqual(out["state"]["special_stray_counter"],-1)
        s["boss_days"] = 1
        self.assertTrue(step(s)["state"]["generated_mercy_strays_today"])

    def test_visitor_skips_existing_family(self):
        from sim.home.genetics.inheritance import visitor_pool
        s = blank()
        c = add_cat(s, active=["BRACE2"])
        original = skill_pool(s)
        self.assertEqual(visitor_pool(s,c,"Colorless","A/"), [k for k in original if k != "BRACE"])
        self.assertIn("BRACE", skill_pool(s))

    def test_roles_restart_from_pair(self):
        s = blank(4)
        for _ in range(2):
            add_cat(s, sex=1, orientation=1, libido=1, stats=[7]*7)
        ev = step(s)["nights"][0]["events"]
        self.assertEqual([e["ids"] for e in ev if e["type"] in ("pair","litter","bond")],
                         [[2,1],[1,2],[2,1]])

    def test_special_chance_timing(self):
        from sim.home.household.morning import special_rate
        self.assertEqual(special_rate(10), 0)
        self.assertAlmostEqual(special_rate(11), .001/1460)
        self.assertEqual(special_rate(2000), .001)
        s = blank()
        s["options"]["visitors"] = "model"
        s["rooms"][MAIN]["effects"] = {"SpecialStrayChance":.5}
        r = Stream(s["rng"])
        r.word()  # quiet night, one room draw and no resident draw
        self.assertEqual(step(s)["state"]["cats"][0]["birth_key"], f"{r.word():016x}")

    def test_position_count_and_trace(self):
        from sim.home.household.morning import spawn_cells, spawn_plan
        raw = {(0,0):2, (0,1):0, (0,2):0}
        self.assertEqual(spawn_cells(raw, {(0,0):2, (0,1):2, (0,2):1}), [(0,1),(0,2)])
        self.assertEqual(spawn_cells(raw, {(0,0):2, (0,1):2, (0,2):2}), [(0,1)])
        s = blank()
        s["options"]["visitors"] = "model"
        add_cat(s)
        self.assertEqual(len(spawn_plan(s,MAIN)[0]),16)
        upgrade(s, "SmallHouse_Attic")
        self.assertEqual(len(spawn_plan(s,"Attic")[0]),16)
        upgrade(s, "MediumHouse")
        self.assertEqual(len(spawn_plan(s,"Attic")[0]),33)
        n = step(s,trace=True)["nights"][0]
        self.assertEqual(sum(k=="positions" for i,k,w in n["draws"]),48)

    def test_anchor_persistence(self):
        from sim.home.household.morning import spawn_plan
        s = blank()
        s["inventory"]["special_foodbox"] = 1
        cmd = {"op":"place","item":"special_foodbox","room":MAIN,"anchors":[[5,1]],"require_fit":True}
        a = apply(s,[cmd])["state"]
        self.assertEqual(spawn_plan(a, MAIN)[1],"check")
        self.assertIn((5,2),spawn_plan(a, MAIN)[0])
        b = apply(a,[{**cmd,"op":"store"}])["state"]
        self.assertNotIn("anchors", b["rooms"][MAIN])

    def test_placed_storage(self):
        for count in (0, 1, 10, 11):
            s = blank()
            s["food"] = 600
            s["inventory"]["special_foodbox"] = 2
            s["rooms"][MAIN]["items"] = ["special_foodbox"] * count
            self.assertEqual(step(s)["state"]["food"], 100 + count * 40)

    def test_food_special(self):
        s = blank()
        add_cat(s, diseases=["VEGAN"])
        add_cat(s, parts={"mouth": 329})
        self.assertEqual(summary(s)["consumed"], 0)

    def test_health_short_circuit(self):
        ctx = Context(two(), False)
        c = ctx.s["cats"][0]
        c["injuries"][1] = 1
        c["diseases"] = ["OCD"]
        for result in ("heal", "cure", "ill"):
            health(ctx, c, Counter({"H+": 110, "H-": 100}))
            self.assertEqual(ctx.events[-1]["type"], result)

    def test_damage(self):
        self.assertEqual([damage(0, b, 0) for b in (-1, 0, 1, 5, 6)], [0, 0, 1, 1, 2])
        self.assertEqual(damage(7, 6, 3), 0)

    def test_calendar(self):
        from sim.home import calendar
        self.assertEqual(calendar(0), dict(year=0,month=6,day=1,weekday=5,season="summer"))
        self.assertEqual(calendar(146097)["year"], 400)
        self.assertEqual(calendar(365*3+59-151)["day"], 29)
        s = blank()
        s["day"] = 91
        e = step(s)["nights"][0]["events"]
        self.assertIn("season_fall_1", [v.get("token") for v in e])

    def test_weather_boundary(self):
        s = blank(0)
        s["options"]["weather"] = True
        s["day"] = 184  # December 2, sampled month is November.
        event = step(s)["nights"][0]["events"][0]
        self.assertEqual((event["offset"], event["value"], event["count"]), (-5,"Windy",3))
        s["weather"] = "Snow"
        self.assertEqual(step(s)["state"]["weather"], "Snow")
        s["rng"] = initial(42)
        self.assertEqual(step(s)["state"]["weather"], "None")

    def test_weather_retries_and_boss(self):
        s = blank(93)
        s["options"]["weather"] = True
        s["rooms"][MAIN]["items"] = ["special_weathervein"]
        event = step(s)["nights"][0]["events"][0]
        self.assertEqual((event["value"], event["count"]), ("Thunderstorm",4))
        s["boss_days"] = 10
        s["rooms"][MAIN]["effects"] = {"FastHouseBossCountdown":1}
        o = step(s)
        self.assertEqual(o["state"]["boss_days"], 0)
        self.assertEqual(o["nights"][0]["events"][1]["count"], 0)

    def test_secondary_rng(self):
        s = blank()
        a, b = Context(s, False), Stream(initial(10))
        s["rng_aux"] = initial(10)
        self.assertEqual(a.auxiliary(), b.u())
        self.assertEqual(s["rng_aux"], b.save())
        self.assertEqual(a.r.draws, 0)
        self.assertNotIn("aux_rng", a.assumptions)

    def test_interstitial_calls(self):
        def calls(mode):
            s = two()
            s["interstitials"] = mode
            return sum(v[1] == "relations" for v in step(s, trace=True)["nights"][0]["draws"])
        self.assertEqual(calls("off"), 2)
        self.assertEqual(calls("on"), 1)
        self.assertIn(calls("shuffle"), (2,3))

    def test_remains(self):
        s = blank(5)  # quiet room roll .486 then decay roll .051
        s["graveyard"] = [{"id":1,"day":0,"room":MAIN,"cause":"age"}]
        self.assertFalse(apply(s,[{"op":"clear_remains","id":1}])["state"]["graveyard"])
        x = step(s)["state"]
        self.assertEqual(x["rooms"][MAIN]["waste"], 2)
        s["graveyard"][0]["day"] = 1
        self.assertEqual(len(step(s)["state"]["graveyard"]), 1)

    def test_aging(self):
        self.assertEqual(aging_rates(None)[0], 18)
        self.assertAlmostEqual(aging_rates(0)[0], 18.011768174136826)
        s = blank()
        add_cat(s, age=18)
        self.assertEqual(step(s)["state"]["cats"][0]["stage"], 0)
        self.assertEqual(run(s, 2)["state"]["cats"][0]["stage"], 1)

    def test_round_trip(self):
        s = two()
        commands = [{"op":"depart","id":1},{"op":"return","id":1,"grant":{
            "active":["BLOCK"],"passive":["SKILLSHARE"],"levels":{"SKILLSHARE":2},
            "mutation":{"head":759},"defect":{"head":700}}}]
        original = deepcopy(s)
        with self.assertRaisesRegex(ValueError, "默认关闭"):
            apply(s, commands)
        self.assertEqual(original, s)
        s["options"]["grant_on_return"] = True
        with self.assertRaisesRegex(ValueError, "不能覆盖"):
            apply(s, commands)
        commands[1]["grant"].pop("defect")
        a = apply(s, commands)["state"]
        self.assertEqual(a["cats"][0]["parts"]["head"], 759)
        self.assertEqual(a["rng"], s["rng"])
        self.assertTrue(a["cats"][0]["retired"])

    def test_observed_return_without_experimental_grant(self):
        s = two()
        out = apply(s, [{"op":"depart","id":1},{"op":"return","id":1,
                        "observed":{"diseases":["OCD"],"parts":{"head":700}}}])
        self.assertEqual(out["state"]["cats"][0]["parts"]["head"], 700)

    def test_frank(self):
        s = blank()
        add_cat(s, retired=True)
        s["actions"] = [{"day":1, "op":"give", "npc":"Frank", "id":1}]
        a = step(s)["state"]
        self.assertIn("Attic", a["rooms"])
        self.assertFalse(a["frank"]["pending"])
        self.assertIn("Attic", step(a)["state"]["rooms"])
        self.assertNotIn("Attic", s["rooms"])

    def test_expansion_before_morning_positions(self):
        s = demo()
        s["frank"]["favor"] = 24
        before = apply(s,[dict(op="favor",npc="Frank")]*2)["state"]
        self.assertEqual(before["house"],"House1")
        self.assertEqual(before["frank"]["favor"],1)
        result = step(before)
        events = result["nights"][0]["events"]
        self.assertEqual(next(e["house"] for e in events if e["type"]=="quota"),"House1")
        self.assertEqual(result["state"]["house"],"House2")
        self.assertIn("Floor1_Small", [e["room"] for e in events if e["type"]=="positions"])

    def test_layout_and_waste_share_support(self):
        from sim.home.household.morning import spawn_plan
        s = blank()
        name = "object_electronics_microwave3"
        s["rooms"][MAIN]["items"] = [name]
        s["placements"] = [[1,name,MAIN,-7,-11,0]]
        initial = set(spawn_plan(s,MAIN)[0])
        s["rooms"][MAIN].update(waste=1,waste_cells=[[4,1]])
        final = set(spawn_plan(s,MAIN)[0])
        self.assertEqual(initial-final,{(4,2)})
        self.assertIn((4,1),final)

    def test_special_and_ordinary_visitor(self):
        s = apply(blank(), [{"op":"visitor", "template":"Isaac"}])["state"]
        self.assertTrue(s["cats"][0]["blocked"])
        s["options"]["visitors"] = "model"
        self.assertEqual(summary(s)["arrivals"], 1)
        s["food"] = 5
        self.assertEqual(summary(s)["arrivals"], 3)
