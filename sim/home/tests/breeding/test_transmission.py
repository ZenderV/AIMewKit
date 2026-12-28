"""Check the probability reports against actual writes, including rare branches."""
import unittest
from collections import Counter
from copy import deepcopy
from itertools import product
from unittest.mock import patch

from sim.home import add_cat, blank, demo, pair_report
from sim.home.breeding.pairing import role_order
from sim.home.core.engine import Context
from sim.home.genetics.inheritance import birth, inherit_traits, part_kind
from sim.home.core.randoms import initial, Stream
from sim.home.core.state import MAIN
from sim.home.genetics.transmission import outcomes


class Branch(Exception):
    pass


class Choices:
    """Rerun from the root until every positive-mass path has a terminal child."""
    def __init__(self,path):
        self.path = iter(path)

    def draw(self,options):
        options = [(k,p) for k,p in options if p>0]
        if len(options)==1:
            return options[0][0]
        try:
            return next(self.path)
        except StopIteration:
            raise Branch(options) from None

    def roll(self,p):
        return self.draw([(True,p),(False,1-p)])

    def pick(self,items):
        return self.draw([(k,1/len(items)) for k in items])


def enumerate_writes(m,d,z,f,starter):
    paths = [([],1.)]
    while paths:
        path,weight = paths.pop()
        c = dict(active=[starter],passive=[],diseases=[],levels={},f=f)
        try:
            src,_ = inherit_traits(Choices(path),c,m,d,z)
        except Branch as request:
            paths.extend((path+[k],weight*p) for k,p in request.args[0])
        else:
            yield c,src,weight


class Transmission(unittest.TestCase):
    def setUp(self):
        self.s = blank()
        self.m = add_cat(self.s,sex=1,stats=[7]*7)
        self.d = add_cat(self.s,sex=0,stats=[6,6,7,7,7,7,7])
        self.room = self.s["rooms"][MAIN]

    def report(self):
        return pair_report(self.s,1,2)["offspring"]

    def test_nine_orders(self):
        for x,y in product(range(3),repeat=2):
            self.m["sex"],self.d["sex"] = x,y
            ids = [1,2] if x==y else [1 if x==2 or y==0 else 2]
            o = self.report()
            self.assertEqual([r["mother"] for r in o["roles"]],ids)
            self.assertEqual(o,pair_report(self.s,2,1)["offspring"])

    def test_order_with_maternal_bias(self):
        self.d.update(sex=2,stats=[6]+[7]*6)
        self.room["effects"] = {"InheritStatFavorMom":4}
        self.assertAlmostEqual(self.report()["perfect"],1/3)
        self.assertAlmostEqual(pair_report(self.s,2,1)["perfect"],1/3)
        self.assertAlmostEqual(self.report()["mean"][0],6+1/3)

    def test_shared_parent_role_across_stats(self):
        self.d["sex"] = 1
        self.room["effects"] = {"InheritStatFavorMom":4}
        o = self.report()
        self.assertAlmostEqual(o["perfect"],5/18)
        self.assertAlmostEqual(o["seven"][0],.5)

    def test_class_and_family(self):
        self.m["active"] = ["BLOCK2"]
        self.d["active"] = ["LIGHTENTHELOAD"]
        self.room["effects"] = dict(InheritAbilityFavorClass=20,GuaranteeInheritAbility=1,
                                    InheritSecondAbilityChance=100)
        o = self.report()
        self.assertEqual(o["active"][0]["name"],"LIGHTENTHELOAD")
        self.assertEqual(o["inherited_active_count"],[0,1,0])
        self.d["active"] = ["BLOCK"]
        self.assertEqual(self.report()["inherited_active_count"],[0,1,0])

    def test_cleared_and_empty(self):
        self.room["effects"] = dict(GuaranteeInheritAbility=1)
        self.assertEqual(sum(r["present"] for r in self.report()["active"]),0)

    def test_passive_priority(self):
        for c,k in zip((self.m,self.d),("CHARMING","BAREMINIMUM")):
            c.update(passive=["SKILLSHARE",k],levels={"SKILLSHARE":2})
        self.room["effects"] = dict(InheritPassiveChance=-5)
        self.assertEqual(self.report()["passive"][0]["share"],1)
        self.assertEqual(self.report()["passive"][0]["name"],"BAREMINIMUM")
        self.room["effects"]["InheritPassiveChance"] = 40
        rows = self.report()["passive"]
        self.assertEqual([r["present"] for r in rows],[.5,.5])
        self.assertEqual(sum(r["share"] for r in rows),0)

    def test_duplicate_rejection(self):
        self.m["diseases"] = self.d["diseases"] = ["OCD"]
        self.room["effects"] = dict(InheritDisorderChance=34,NoBirthDefects=1)
        o = self.report()
        self.assertEqual(o["disease_count"],[0,1,0])
        self.assertEqual(o["diseases"][0]["parents"],{"1":1,"2":0})

    def compare_paths(self,z,f):
        starters = ["REST","BLOCK"]
        with patch("sim.home.genetics.transmission.skill_pool",return_value=starters):
            actual = outcomes(self.s,[(self.m,self.d)],z,f)
        expected = Counter()
        for starter in starters:
            for c,src,weight in enumerate_writes(self.m,self.d,z,f,starter):
                p = weight/len(starters)
                for slot in ("active","passive","diseases"):
                    for k in c[slot]:
                        expected[slot,k,"present"] += p
                for field,slot in (("active","active"),("second","active"),("passive","passive"),
                                   ("disease0","diseases"),("disease1","diseases")):
                    if field in src:
                        k,i = src[field][:2]
                        expected[slot,k,str(i)] += p
                expected["disease_count",len(c["diseases"])] += p
                expected["inherited_active_count",sum(k in src for k in ("active","second"))] += p
        for slot in ("active","passive","diseases"):
            for r in actual[slot]:
                for k,v in {"present":r["present"],**r["parents"]}.items():
                    self.assertAlmostEqual(expected.pop((slot,r["name"],k),0),v,places=11)
        for slot in ("disease_count","inherited_active_count"):
            for i,v in enumerate(actual[slot]):
                self.assertAlmostEqual(expected.pop((slot,i),0),v,places=11)
        self.assertFalse(expected)

    def test_every_skill_path(self):
        self.m.update(active=["BLOCK2","LIGHTENTHELOAD"],passive=["CHARMING","BAREMINIMUM"])
        self.d.update(active=["BLOCK"],passive=["SKILLSHARE","CHARMING"],levels={"SKILLSHARE":2})
        self.compare_paths(Counter(InheritAbilityFavorMom=1,InheritAbilityFavorClass=10,
                                   InheritDisorderChance=-10,NoDefectRoll=1),0)

    def test_every_disease_path_including_rest(self):
        self.m.update(diseases=["SLEEPPARALYSIS","OCD"])
        self.d.update(diseases=["OCD","ADHD"])
        self.compare_paths(Counter(Stimulation=-100,InheritDisorderChance=10),.25)


class Joint(unittest.TestCase):
    def setUp(self):
        self.s = blank()
        add_cat(self.s,sex=1,parts={"head":759,"ears1":300})
        add_cat(self.s,sex=0,parts={"tail":300})

    def study(self,**opts):
        return pair_report(self.s,1,2,study={"samples":16,**opts})["study"]

    def test_group_skip_and_mirror(self):
        q = dict(head=759,ears1=300,ears2=300,tail=300)
        prior = self.study(parts=q)["parts_before_extra"]
        self.assertEqual(len(prior["groups"]),3)
        self.assertAlmostEqual(prior["joint"],.5*.25*.5*(1-.2*3/11))
        q["ears2"] = 301
        self.assertEqual(self.study(parts=q)["parts_before_extra"]["joint"],0)

    def test_zero_and_certainty(self):
        x = self.study(min_sevens=7)
        self.assertEqual(x["hits"],0)
        self.assertTrue(0<x["wilson95"][1]<1)
        y = self.study()
        self.assertEqual(y["hits"],16)
        self.assertEqual(y["wilson95"][1],1)
        self.assertEqual(sum(y["mutation_groups"]),16)

    def test_direct_only(self):
        self.s["cats"][0]["diseases"] = ["SLEEPPARALYSIS"]
        self.s["rooms"][MAIN]["effects"] = {"InheritDisorderChance":34}
        self.assertEqual(self.study(active=["REST"])["hits"],16)
        self.assertEqual(self.study(active=["REST"],inherited_only=True)["hits"],0)
        self.assertEqual(self.study(no_diseases=True)["hits"],0)

    def test_stable_and_isolated(self):
        s = demo()
        before = deepcopy(s)
        opts = dict(samples=64,seed=72,active=["BLOCK2"],parts={"head":759})
        x = pair_report(s,1,2,study=opts)["study"]
        self.assertEqual(pair_report(s,2,1,study=opts)["study"],x)
        self.assertEqual(s,before)
        self.assertNotIn("study",pair_report(s,1,2))

    def test_fresh_birth_with_inbreeding(self):
        for sex in (0,1):
            add_cat(self.s,sex=sex,parents=[1,2],parts=dict(head=759,tail=300),active=["BLOCK"])
        self.s["name_history"] = list(range(500))
        x = pair_report(self.s,3,4,study=dict(seed=10,samples=80,parts={"head":759,"tail":300},
                                         no_defects=True,active=["BLOCK"]))["study"]
        self.assertEqual(x["parts_before_extra"]["extra_trigger"],.375)
        count = 0
        for i in range(10,90):
            ctx = Context(deepcopy(self.s),False)
            ctx.r = Stream(initial(i))
            c = birth(ctx,*role_order(ctx.r,*ctx.s["cats"][-2:]),ctx.z[MAIN])
            count += int(c["parts"]["head"]==759 and c["parts"]["tail"]==300 and
                         "BLOCK" in c["active"] and all(part_kind(k,v)>=0 for k,v in c["parts"].items()))
        self.assertEqual(x["hits"],count)
        self.assertGreater(count,0)

    def test_bad_options(self):
        for q in ({"unknown":1},{"samples":0},{"seed":False},{"parts":{"head":3}},
                  {"samples":8193},{"active":"BLOCK"},{"inherited_only":1},{"min_sevens":8}):
            with self.assertRaises(ValueError):
                self.study(**q)
