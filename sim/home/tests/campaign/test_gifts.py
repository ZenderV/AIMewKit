"""Eligibility for four contacts, including rejection cases not observed in daily records."""
from copy import deepcopy
import unittest

from sim.home import apply, demo, inspect, step, validate
from sim.home.campaign.gifts import report


def give(s,npc,i):
    return apply(s,[dict(op="give",npc=npc,id=i)])["state"]


def open_jack(s):
    return apply(s,[dict(op="begin_accepting",npc="Jack")])["state"]


class EligibilityTests(unittest.TestCase):
    def test_demo(self):
        a = demo()
        info = inspect(a)["gifts"]
        self.assertEqual(info["Tink"]["eligible"],[])
        self.assertEqual(info["Frank"]["eligible"],[])
        self.assertEqual(info["Tracy"]["eligible"],[3,4,5,6,7,8])
        self.assertTrue(info["Jack"]["blocked"])
        with self.assertRaises(ValueError):
            give(a,"Tink",1)

    def test_young(self):
        s = demo()
        a,b,c = s["cats"][:3]
        a["age"],b["age"] = 1,2
        c["diseases"] = ["ETERNALYOUTH"]
        self.assertEqual(report(s)["Tink"]["eligible"],[1,3])
        self.assertEqual(give(s,"Tink",3)["supplies"]["TinksBow"],1)

    def test_retired_kitten(self):
        s = demo()
        s["cats"][0].update(age=1,retired=True)
        self.assertEqual(give(s,"Frank",1)["frank"]["favor"],1)
        with self.assertRaises(ValueError):
            give(s,"Frank",2)

    def test_reception(self):
        s = demo()
        with self.assertRaises(ValueError):
            open_jack(s)
        a = step(s)["state"]
        self.assertEqual(report(a)["Jack"]["eligible"],[])
        with self.assertRaises(ValueError):
            give(a,"Jack",6)
        b = open_jack(a)
        self.assertFalse(b["jack_tutorial"]["registered"])
        self.assertEqual(a["rng"],b["rng"])
        self.assertEqual(report(b)["Jack"]["eligible"],[6])
        c = give(b,"Jack",6)
        self.assertEqual(c["shops"]["jack_level"],1)
        self.assertNotIn(6,[cat["id"] for cat in c["cats"]])
        with self.assertRaises(ValueError):
            open_jack(b)

    def test_gift_does_not_open(self):
        s = step(demo())["state"]
        a = apply(s,[dict(op="jack_dialog",through=8,opened=True)])["state"]
        self.assertFalse(a["npc_access"]["Jack"]["accepting"])
        with self.assertRaises(ValueError):
            give(a,"Jack",6)

    def test_injury_not_disorder(self):
        a = open_jack(step(demo())["state"])
        a["cats"][0]["injuries"][15] = 1
        a["cats"][1]["diseases"] = ["OCD"]
        self.assertIn(1,report(a)["Jack"]["eligible"])
        self.assertEqual(give(a,"Jack",1)["shops"]["jack_level"],1)
        with self.assertRaises(ValueError):
            give(a,"Jack",2)

    def test_pending_constrains_selection(self):
        s = demo()
        for c in s["cats"][:2]:
            c["age"] = 1
        a = apply(s,[dict(op="give",id=1,npc="Tink",claim=False)])["state"]
        self.assertTrue(report(a)["Tink"]["ready"])
        self.assertFalse(report(a)["Tink"]["eligible"])
        b = apply(a,[dict(op="claim_task",npc="Tink")])["state"]
        self.assertEqual(report(b)["Tink"]["eligible"],[2])

    def test_unavailable(self):
        s = demo()
        s["npc_access"]["Tracy"]["accepting"] = False
        s["cats"][2]["away"] = True
        self.assertEqual(report(s)["Tracy"]["eligible"],[])
        x = apply(s,[dict(op="begin_accepting",npc="Tracy")])["state"]
        self.assertNotIn(3,report(x)["Tracy"]["eligible"])
        self.assertIn(4,report(x)["Tracy"]["eligible"])

    def test_legacy(self):
        s = demo()
        old = deepcopy(s)
        del old["npc_access"]
        self.assertEqual(report(s),report(old))
        self.assertFalse(step(old)["state"].get("npc_access"))
        self.assertTrue(open_jack(step(old)["state"])["npc_access"]["Jack"]["accepting"])
        s["npc_access"]["Jack"]["unlocked"] = True
        with self.assertRaises(ValueError):
            validate(s)
