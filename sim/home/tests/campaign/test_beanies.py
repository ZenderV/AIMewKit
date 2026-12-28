"""Chapter 31. Synthetic cases separated from the locked D11 baseline."""
import json
import unittest
from sim.home import apply, demo, inspect, plan_trip, step, validate
from sim.home.campaign.beanies import catalog, destinations, empty, rules, sample
from sim.home.core.randoms import Stream, initial

KEY = "PersuasionDevice"
NPC = "Beanies"


def opened():
    s = demo()
    s["story"]["beanies"].update(unlocked=True,accepting=True)
    s["sidequests"] = empty()
    return s


def give(n=1,claim=True):
    return dict(op="give",npc=NPC,id=n,claim=claim)


def result(item=KEY,success=True,**kwargs):
    return dict(op="sidequest_result",item=item,success=success,**kwargs)


class Missions(unittest.TestCase):
    def test_rules(self):
        r = rules()
        self.assertEqual((len(r["main_pool"]),len(r["destinations"]),r["intro"]),(20,9,[KEY]))
        self.assertEqual(r["aliases"],{"NuclearKnife_Glowing":"NuclearKnife"})
        self.assertEqual(len(r["rewards"]),22)
        items = catalog()["equipment"]
        for k,v in r["rewards"].items():
            self.assertTrue(items[k]["quest_item"] and items[k]["label"])
            self.assertTrue(items[v]["label"] and not items[v].get("quest_item"))
        self.assertEqual(sum(bool(v.get("parasite")) for v in items.values()),36)

    def test_filter(self):
        s = opened()
        s["cats"][1]["equipment"] = dict(trinket="Tapeworm")
        self.assertEqual(inspect(s)["gifts"][NPC]["eligible"],[1,2,5])
        s["sidequests"]["active"] = rules()["main_pool"][:5]
        self.assertFalse(inspect(s)["gifts"][NPC]["eligible"])
        for state,cmd in [(demo(),give()),(s,give(2)),(opened(),give(3)),(opened(),dict(op="give",npc="?",id=1))]:
            with self.assertRaises(ValueError):
                apply(state,[cmd])

    def test_trip(self):
        s = demo()
        plan = plan_trip(s,11,[dict(id=2)],chapters=["boneyard","caves","meatworld"])
        v = step(plan["state"])["state"]
        self.assertEqual(destinations(v),["caves","boneyard","meatworld"])
        self.assertTrue(v["story"]["beanies"]["unlocked"])
        with self.assertRaises(ValueError):
            apply(v,[give()])
        v = apply(v,[dict(op="dialog_finish",sequence="beanies_begin_accepting_cats")])["state"]
        self.assertTrue(v["story"]["beanies"]["accepting"])

    def test_pending(self):
        s = opened()
        v = apply(s,[give(claim=False)])["state"]
        self.assertTrue(v["quests"][NPC]["ready"])
        self.assertEqual(v["sidequests"]["abilities"],["BLOCK"])
        self.assertFalse(v["sidequests"]["active"])
        with self.assertRaises(ValueError):
            apply(v,[give(5)])
        a = apply(v,[dict(op="claim_task",npc=NPC)])["state"]
        self.assertEqual(a,apply(s,[give()])["state"])
        self.assertEqual(a["sidequests"]["targets"],{KEY:"caves"})
        self.assertEqual(a["sidequests"]["rng"]["draws"],0)
        self.assertEqual(a["rng"],s["rng"])

    def test_gates(self):
        s = opened()
        s["story"]["visited"] = list(rules()["destinations"])
        self.assertEqual(destinations(s),[])
        s["sidequests"]["completed"] = ["moon","theend","caves"]
        self.assertEqual(destinations(s),["caves"])
        s["story"]["map_flags"] = ["IceAgeUnlocked"]
        self.assertEqual(destinations(s),["caves","moon"])
        s["sidequests"]["completed"].append("endoftime")
        self.assertEqual(destinations(s),["caves","moon","theend","endoftime"])

    def test_rng(self):
        s = opened()
        s["sidequests"].update(completed=list(rules()["destinations"]),rng=initial(42))
        for c in s["cats"]:
            c["diseases"] = ["OCD"]
        a = apply(s,[give(i) for i in range(1,7)])["state"]
        self.assertEqual(a["rng"],s["rng"])
        self.assertEqual(a["sidequests"]["rng"]["draws"],3)
        self.assertEqual(a["sidequests"]["targets"],{KEY:"caves","MagicMirror":"boneyard"})
        self.assertEqual(a["quests"][NPC]["favor"],0)
        # For a newly derived stream, batching a previous random action must be immaterial.
        s = opened()
        first = dict(op="jack_intro")
        interim = apply(s,[first])["state"]
        self.assertNotEqual(interim["rng"],s["rng"])
        together = apply(s,[first,give()])["state"]
        self.assertEqual(together["sidequests"],apply(interim,[give()])["state"]["sidequests"])

    def test_retry(self):
        r = Stream(initial(42))
        self.assertIsNone(sample(r,["a","b","c"],set("abc")))
        self.assertEqual(r.draws,2)
        s = opened()
        pool = rules()["main_pool"]
        s["sidequests"].update(history=pool.copy(),active=pool[:4],rng=initial(42))
        s["quests"][NPC].update(task="beanies_quests_repeat",favor=4)
        v = apply(s,[give()])
        event = next(x for x in v["events"] if x["type"]=="sidequest_issued")
        self.assertTrue(event["reset"])
        self.assertGreaterEqual(event["draws"],20)
        self.assertNotIn(event["item"],pool[:4])
        self.assertEqual(v["state"]["sidequests"]["history"],[event["item"]])

    def test_storage(self):
        s = opened()
        withdraw = dict(op="withdraw_quest",index=0)
        for ops in [[],[withdraw],[withdraw,dict(op="equip",index=0,id=2)],[withdraw,dict(op="stash",index=0)]]:
            v = apply(s,[give(),*ops])["state"]
            a = apply(json.loads(json.dumps(v)),[result()])["state"]
            self.assertEqual(a["coins"],s["coins"]+200)
            self.assertEqual(a.get("supplies",{}).get(KEY,0),0)
            self.assertEqual(a["locker"]["slots"]["0"]["name"],KEY+"_Fixed")
            self.assertFalse(a["sidequests"]["active"])
            self.assertEqual(a["sidequests"]["history"],[KEY])
            with self.assertRaises(ValueError):
                apply(a,[result()])

    def test_alias(self):
        s = opened()
        k,alias = "NuclearKnife","NuclearKnife_Glowing"
        s["sidequests"].update(active=[k],targets={k:"endoftime"})
        s["locker"]["backpack"] = [dict(name=alias)]
        a = apply(s,[result(k)])["state"]
        self.assertFalse(a["locker"]["backpack"])
        self.assertEqual(a["locker"]["slots"]["0"]["name"],k+"_Fixed")
        self.assertEqual(a["coins"],s["coins"]+500)

    def test_missing(self):
        s = apply(opened(),[give(),dict(op="withdraw_quest",index=0),dict(op="equip",index=0,id=2),dict(op="depart",id=2)])["state"]
        with self.assertRaises(ValueError):
            apply(s,[result()])
        a = apply(s,[dict(op="lost",id=2)])["state"]
        with self.assertRaises(ValueError):
            apply(a,[result()])
        b = apply(a,[result(success=False)])["state"]
        self.assertFalse(b["sidequests"]["active"])
        self.assertEqual(b["coins"],s["coins"])

    def test_imported(self):
        s = apply(opened(),[give()])["state"]
        with self.assertRaises(ValueError):
            apply(s,[result(chapter="moon")])
        s["sidequests"]["targets"].clear()
        self.assertEqual(apply(s,[result()])["state"]["coins"],s["coins"]+200)
        s["locker"]["quest"][0].pop("chapter_id")
        with self.assertRaises(ValueError):
            apply(s,[result()])
        self.assertEqual(apply(s,[result(chapter="moon")])["state"]["coins"],s["coins"]+300)
        for bad in [dict(rng=42),dict(active=[KEY,KEY]),dict(active=["x"]),dict(targets={KEY:"lab"})]:
            a = opened()
            a["sidequests"].update(bad)
            with self.assertRaises(ValueError):
                validate(a)
