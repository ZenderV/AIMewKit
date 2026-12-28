"""Outgoing parties, user-supplied outcomes and transmission after return."""
from copy import deepcopy
import unittest

from sim.home import add_cat, apply, blank, demo, plan_trip, run, step
from sim.home.api.server import dispatch


class TripTests(unittest.TestCase):
    def test_same_day_grant_and_real_inheritance(self):
        s = blank(6)
        for sex in (0,1):
            add_cat(s,sex=sex,libido=1.,orientation=0.,fertility=1.,stats=[7]*7)
        party = [dict(id=1,grant={"passive":["SKILLSHARE","CHARMING"],
                                  "levels":{"SKILLSHARE":2},"diseases":["OCD"]})]
        with self.assertRaisesRegex(ValueError,"默认关闭"):
            plan_trip(s,1,party)
        s["options"]["grant_on_return"] = True
        result = plan_trip(s,1,party)
        self.assertEqual(result["state"]["rng"],s["rng"])
        self.assertEqual(result["state"]["cats"],s["cats"])
        self.assertEqual(s["actions"],[])
        out = step(result["state"])
        events = out["nights"][0]["events"]
        order = [e["type"] for e in events]
        self.assertLess(order.index("grant"),order.index("homecoming"))
        self.assertLess(order.index("homecoming"),order.index("pair"))
        self.assertEqual(next(e for e in events if e["type"]=="homecoming")["draw"],0)
        child = out["state"]["cats"][2]
        self.assertEqual(child["passive"],["CHARMING"])
        self.assertEqual(child["diseases"],["OCD"])

    def test_default_party_complete_and_loss(self):
        s = demo()
        members = [dict(id=1,parts_delta={"tail":2}),dict(id=2,lost=True)]
        params = dict(state=s,day=12,members=members,loot=dict(coins=8),adventures=6)
        result = plan_trip(**params)
        self.assertEqual(result,dispatch("trip",params))
        self.assertEqual(result["preview"][0]["changes"]["parts"]["after"],{"head":759,"tail":2})
        self.assertTrue(result["preview"][1]["lost"])
        out = run(result["state"],2,snapshots=True)
        self.assertTrue(out["nights"][0]["after"]["cats"][0]["away"])
        self.assertFalse([e for e in out["nights"][0]["events"]
                          if e["type"]=="feed" and e["id"] in (1,2)])
        state = out["state"]
        self.assertEqual(state["adventures"],6)
        self.assertEqual(state["coins"],s["coins"]+8)
        self.assertIn("2",state["pedigree"])
        self.assertNotIn(2,[c["id"] for c in state["cats"]+state["graveyard"]])
        self.assertFalse(state["cats"][0]["away"])
        self.assertTrue(state["cats"][0]["retired"])
        self.assertFalse([e for e in out["nights"][1]["events"] if e["type"]=="grant"])

    def test_observation_resets_stale_levels(self):
        s = blank()
        add_cat(s,passive=["SKILLSHARE","CHARMING"],levels={"SKILLSHARE":2,"CHARMING":2})
        returned = apply(s,[dict(op="depart",id=1),dict(op="return",id=1,
                         observed=dict(passive=["CHARMING","BAREMINIMUM"],retired=False))])
        c = returned["state"]["cats"][0]
        self.assertEqual(c["levels"],{"CHARMING":2,"BAREMINIMUM":1})
        self.assertFalse(c["retired"])
        self.assertEqual(returned["state"]["rng"],s["rng"])

    def test_named_gear_survives_partial_equipment_patch(self):
        from sim.home.core.catalog import catalog
        s = blank()
        name = next(iter(catalog()["equipment"]))
        slot = catalog()["equipment"][name]["kind"]
        gear = {slot:name}
        c = add_cat(s,equipment=gear,equipped_items={slot:dict(name=name,durability=4)})
        self.assertNotIn("equipped_items",plan_trip(s,1,[dict(id=c["id"],observed=dict(equipment=gear))])
                         ["preview"][0]["changes"])

    def test_already_away(self):
        s = blank()
        add_cat(s,away=True)
        plan = plan_trip(s,1,[dict(id=1)])
        self.assertEqual(plan["schedule"],[dict(day=1,op="return",id=1)])
        self.assertEqual(plan["state"]["adventures"],0)
        with self.assertRaises(ValueError):
            plan_trip(plan["state"],2,[dict(id=1)])

    def test_party_rejects_invalid_observations_atomically(self):
        s = demo()
        s["options"]["grant_on_return"] = True
        old = deepcopy(s)
        for row in (dict(id=1),dict(id=2,lost=True,grant={}),dict(id=2,observed={"parts":[]}),
                    dict(id=2,observed={"levels":{"CHARMING":1}}),dict(id=2,observed={"active":"B"}),
                    dict(id=2,parts_delta={"head":759},observed={"parts":{}}),
                    dict(id=2,grant={"levels":{"CHARMING":True}}),dict(id=2,grant={"active":["BRACE"]}),
                    dict(id=2,parts_delta={"head":700},grant={"mutation":{"head":759}})):
            with self.subTest(row=row),self.assertRaises(ValueError):
                plan_trip(s,11,[dict(id=1),row])
        self.assertEqual(s,old)

    def test_supplies_credited_only_once(self):
        s = demo()
        loot = dict(rare_items={"set_sewer_sink":1},items={"special_bottlecap":1})
        plan = plan_trip(s,11,[dict(id=1),dict(id=2)],loot=loot)
        out = step(plan["state"])["state"]
        self.assertEqual(out["rare_furniture"],{"set_sewer_sink":1})
        self.assertEqual(out["inventory"]["special_bottlecap"],2)
        with self.assertRaises(ValueError):
            plan_trip(s,11,[dict(id=1)],loot=dict(coins=-2))
