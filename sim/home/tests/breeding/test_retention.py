"""Quota at a changing census, and exact enumeration of the protected subset."""
from collections import Counter
from copy import deepcopy
from itertools import combinations
import unittest

from sim.home import add_cat, blank, inspect, retention, step, upgrade
from sim.home.api.server import dispatch
from sim.home.core.state import MAIN

def room_test(seed=0):
    s = blank(seed)
    upgrade(s,"SmallHouse_Attic")
    s["rooms"]["Attic"]["items"] = ["special_bottlecap"]
    for i in range(24):
        add_cat(s, room="Attic" if i<2 else MAIN, age=4 if i<6 else 1, sex=2,
                libido=2, aggression=0, fertility=2, stats=[7]*7)
    s["rooms"][MAIN]["effects"]["Comfort"] = 18
    return s


def event(s):
    return next(x for x in step(s)["nights"][0]["events"] if x["type"]=="quota")


class PopulationTests(unittest.TestCase):
    def test_registry_and_room_counts(self):
        s = blank()
        for _ in range(4):
            add_cat(s,age=1)
        add_cat(s,away=True)
        add_cat(s,away=True,pending=True)
        s["graveyard"] = [dict(id=7,day=0,room=MAIN)]
        s["last_id"] = 7
        report = inspect(s)
        self.assertEqual(report["population"],dict(living=4,away=1,pending=1,remains=1,total=5,override=None))
        room = report["rooms"][MAIN]["effects"]
        self.assertEqual((room["count"],room["bodies"],room["k"]),(5,1,.9))
        out = step(s)["nights"][0]
        self.assertEqual(out["summary"]["census"],5)
        self.assertEqual(sum(e["type"]=="feed" for e in out["events"]),4)
        self.assertEqual(next(e["id"] for e in out["events"] if e["type"]=="departure"),6)

    def test_furniture_removes_before_feed_and_selection(self):
        s = blank()
        add_cat(s)
        s["last_id"] = 2
        s["graveyard"] = [dict(id=2,day=0,room=MAIN)]
        s["rooms"][MAIN]["effects"]["RemoveCatsEachDay"] = 2
        out = step(s)["nights"][0]
        self.assertEqual(sorted((e["id"],e["body"]) for e in out["events"] if e["type"]=="removed"),
                         [(1,False),(2,True)])
        self.assertFalse(any(e["type"]=="feed" for e in out["events"]))
        self.assertEqual(out["summary"]["census"],0)

    def test_starvation_does_not_automatically_free_slot(self):
        s = blank()
        s["food"] = 0
        add_cat(s,hungry=True)
        v = event(s)["population"]
        self.assertEqual((v["total"],v["living"],v["remains"]),(1,0,1))

    def test_eaten_object_removed_before_quota(self):
        for seed, total in [(0,1),(1,2)]:
            s = blank(seed)
            s["food"] = 0
            add_cat(s,hungry=True)
            s["last_id"] = 2
            s["graveyard"] = [dict(id=2,day=0,room=MAIN)]
            self.assertEqual(event(s)["residents"],total)

    def test_critical_room_and_house(self):
        s = room_test()
        s["cats"].pop()
        self.assertEqual((event(s)["residents"], event(s)["quota"]),(23,4))
        s["graveyard"] = [dict(id=24,day=0,room=MAIN)]
        self.assertEqual((event(s)["residents"], event(s)["quota"]),(24,3))
        s["census"] = 23
        out = step(s)
        self.assertEqual(out["nights"][0]["summary"]["quota"],4)
        self.assertIsNone(out["state"]["census"])

    def test_protection_includes_exempt_kittens(self):
        for seed, kept in [(0,4),(3,5),(4,3)]:
            record = step(room_test(seed),trace=True)["nights"][0]
            q = next(e for e in record["events"] if e["type"]=="quota")
            self.assertEqual((q["candidates"],q["quota"],q["exempt"],q["kept"]),(6,3,2,kept))
            self.assertEqual(q["exempt_protected"],5-kept)
            self.assertEqual(sum(d[1]=="quota" for d in record["draws"]),5)
            for c in (e for e in record["events"] if e["type"]=="candidate"):
                self.assertEqual(c["protected"],c["id"] in q["order"][:3])
                self.assertEqual(c["kept"],c["protected"] or c["exempt"])


class RetentionTests(unittest.TestCase):
    def test_exact_distribution_by_enumeration(self):
        s = blank()
        for count in (13,15,20,24,30,90):
            s["census"] = count
            for b in range(11):
                for u in range(b+1):
                    result = retention(s,b,u)
                    freq = Counter(u+sum(i>=u for i in chosen)
                                   for chosen in combinations(range(b),result["quota"]))
                    probs = {k:n/freq.total() for k,n in freq.items()}
                    self.assertEqual(probs,{x["kept"]:x["p"] for x in result["distribution"]})
                    self.assertAlmostEqual(sum(k*p for k,p in probs.items()),result["expected_kept"])
                    if b==u:
                        self.assertIsNone(result["ordinary_probability"])

    def test_same_threshold_vs_overflow(self):
        s = blank()
        for n,keep,draws in ((13,7,0),(14,6,6)):
            s["census"] = n
            r = retention(s,7)
            self.assertEqual((r["quota"],r["shuffle_draws"]),(keep,draws))
        self.assertEqual(retention(dict(s,census=20),2)["shuffle_draws"],1)

    def test_preview_is_read_only(self):
        s = room_test()
        original = deepcopy(s)
        report = dispatch("retention",dict(state=s,candidates=6,exempt=2))
        self.assertEqual(s,original)
        self.assertEqual(report,retention(s,6,2))
        self.assertEqual(report["distribution"],[dict(kept=k,p=p) for k,p in ((3,.2),(4,.6),(5,.2))])

    def test_bad_candidate_counts(self):
        s = blank()
        for b,u in ((0,1),(-1,0),(1,True),(True,0),(1.1,1),(1001,0),(1,-1)):
            with self.assertRaises(ValueError):
                retention(s,b,u)
