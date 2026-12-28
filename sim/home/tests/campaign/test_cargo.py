import unittest
from copy import deepcopy

from sim.home import apply, demo, plan_trip, step
from sim.home.campaign.beanies import report
from sim.home.core.catalog import catalog
from sim.home.campaign.shops import read_item
from .test_mission_items import carry, record, opened, give, KEY


def settle(s,**kw):
    return apply(s,[dict(op="adventure_complete",**kw)])


class Cargo(unittest.TestCase):
    def test_forced(self):
        s = demo()
        out = settle(s,backpack=[dict(name="Helmet",status=i) for i in range(7)],final_chapter=4)["state"]
        self.assertEqual([v["status"] for v in out["locker"]["slots"].values()],[1,3,3,5,5,5,6])
        self.assertEqual(out["rng"],s["rng"])

    def test_roll(self):
        for seed,n in [(1,5),(4,3)]:
            out = settle(demo(seed),backpack=[dict(name="Helmet",status=3)],final_chapter=3)["state"]
            self.assertEqual(out["locker"]["slots"]["0"]["status"],n)
            self.assertEqual(out["rng"]["draws"],1)

    def test_exceptions_and_resets(self):
        s = demo()
        items = [dict(name="GnarledClaw",item_flags=0x5806,status=3,aux=100,durability=7),
                 dict(name="ModelingClay",str_aux="Fire"),"TinksBow","Nuke"]
        out = settle(s,backpack=items)["state"]
        a,b,c = out["locker"]["slots"].values()
        self.assertEqual((a["status"],a["item_flags"],a["aux"],a["durability"]),(3,0x4006,1,7))
        self.assertEqual(b["str_aux"],"ModelingClay_Default")
        self.assertEqual([c["status"],out["locker"]["quest"][0]["status"]],[0,0])
        self.assertEqual(out["rng"],s["rng"])
        self.assertEqual(read_item(record("Helmet",flags=0x5806),0)[0]["item_flags"],0x5806)

    def test_plan_and_rewards(self):
        s = demo()
        s["locker"]["backpack"] = [dict(name="Helmet")]
        snap = deepcopy(s)
        loot = dict(random_furniture=1,coins=5,backpack=["FurnitureBox","FurnitureBox_Rare",
                    "MoneyBag_Huge",dict(name="GoldenTooth",aux=4)])
        plan = plan_trip(s,11,[dict(id=1)],loot=loot,victory=True)
        self.assertEqual(s,snap)
        out = step(plan["state"])
        actual = [e for e in out["nights"][0]["events"] if e["type"].startswith("cargo_")]
        self.assertEqual(plan["cargo_events"],actual)
        t = out["state"]
        self.assertEqual(t["coins"],s["coins"]+9+catalog()["equipment"]["MoneyBag_Huge"]["aux"])
        self.assertFalse(t["locker"]["slots"] or t["locker"]["backpack"])
        self.assertEqual([v["rare"] for v in actual if "rare" in v],[False,False,True])
        for e in actual:
            if "rare" in e:
                self.assertFalse(catalog()["furniture"][e["furniture"]].get("special"))
                self.assertTrue(t["rare_furniture" if e["rare"] else "inventory"][e["furniture"]])

    def test_order(self):
        s = demo()
        for c in s["cats"][:2]:
            c["equipment"] = dict(weapon="GnarledClaw",head="Helmet")
        s["locker"]["backpack"] = [dict(name="Helmet")]
        out = settle(s,members=[2,1])
        self.assertEqual([(v.get("id"),v.get("slot")) for v in out["events"] if v["type"]=="cargo_wear"],
                         [(2,"head"),(2,"weapon"),(1,"head"),(1,"weapon"),(None,None)])
        self.assertFalse(out["state"]["cats"][0]["equipment"])
        self.assertEqual(len(out["state"]["locker"]["slots"]),5)

    def test_locks(self):
        for gear,patch,kept in [
            (dict(head="BlackCandle",trinket="GoldenIdol"),{},["head"]),
            (dict(trinket="GoldenIdol"),{},["trinket"]),
            (dict(trinket="Tapeworm"),dict(passive=["HOST"]),[]),
            (dict(trinket="Tapeworm"),{},["trinket"]),
            (dict(weapon="MonkFist"),{},["weapon"]),
            (dict(head="SludgeHat"),dict(parts={"tail":329}),[])]:
            s = demo()
            s["cats"][0].update(equipment=gear,**patch)
            out = settle(s,members=[1])["state"]
            self.assertEqual(list(out["cats"][0]["equipment"]),kept)
            if "head" in kept:
                self.assertEqual(out["coins"]-s["coins"],500)

    def test_mark_then_wear(self):
        s = carry(3)
        plan = plan_trip(s,s["day"],[dict(id=2)],chapters=["caves"],victory=True)
        a = step(plan["state"])["state"]
        self.assertEqual(plan["cargo_events"][0]["before"]["status"],2)
        self.assertEqual(a["locker"]["quest"][0]["status"],3)
        self.assertTrue(report(a)["active"][0]["ready"])
        self.assertFalse(a["cats"][0]["equipment"])

    def test_observation_only(self):
        s = demo()
        s["locker"]["backpack"] = [dict(name="Helmet",status=3)]
        m = dict(id=1,journey=[1,4,1])
        self.assertEqual(plan_trip(s,11,[m])["cargo_events"],[])
        forced = plan_trip(s,11,[m],victory=True)["cargo_events"][0]
        self.assertEqual((forced["draw"],forced["after"]["status"]),(0,5))
        normal = plan_trip(s,11,[m],victory=True,final_chapter=2)["cargo_events"][0]
        self.assertEqual(normal["draw"],1)

    def test_failure(self):
        s = demo()
        s["locker"]["backpack"] = [dict(name="Helmet",status=3)]
        for failure,expected in [({},[]),({"items":[]},[]),({"items":[dict(name="Helmet",status=3)]},[3])]:
            plan = plan_trip(s,11,[dict(id=1,lost=True)],failure=failure,final_chapter=4)
            t = step(plan["state"])["state"]
            self.assertEqual(len(plan["cargo_events"]),int("items" not in failure))
            self.assertFalse(t["locker"]["backpack"])
            self.assertEqual([v["status"] for v in t["recovery"]["stock"] if v["kind"]=="item"],expected)

    def test_trash_timing(self):
        s = apply(opened(),[give(),dict(op="discard_item",index=0)])["state"]
        self.assertIsNone(report(s)["next"])
        out = step(s)
        self.assertEqual(report(out["state"])["next"],KEY)
        self.assertFalse(out["state"]["locker"]["trash"])
        clear = [e for e in out["nights"][0]["events"] if e["type"]=="trash_cleared"]
        self.assertEqual([e["items"] for e in clear],[[KEY]])
        kept = step(s,[dict(op="restore_item",index=0)])["state"]
        self.assertIsNone(report(kept)["next"])
        self.assertEqual(kept["rng"],out["state"]["rng"])

    def test_bad_inputs(self):
        for kw in [dict(final_chapter=True),dict(loot={"backpack":{}}),dict(loot={"random_furniture":-1}),
                   dict(loot={"backpack":["bogus"]}),dict(loot={"backpack":[dict(name="Helmet",status=256)]})]:
            with self.assertRaises(ValueError):
                plan_trip(demo(),11,[dict(id=1)],victory=True,**kw)
        with self.assertRaises(ValueError):
            plan_trip(demo(),11,[dict(id=1)],loot={"backpack":[]})
        with self.assertRaises(ValueError):
            settle(demo(),members=[1,1])

    def test_capacity(self):
        s = demo()
        s["locker"]["slots"] = {str(i):dict(name="Helmet") for i in range(9)}
        t = settle(s,backpack=["GnarledClaw","Nuke"])["state"]
        self.assertEqual(t["supply_items"][-1]["status"],1)
        self.assertEqual(t["locker"]["quest"][0]["name"],"Nuke")
