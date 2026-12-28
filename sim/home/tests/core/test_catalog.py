import unittest

from sim.home import add_cat, blank, inspect, public_catalog
from sim.home.core.catalog import catalog
from sim.home.genetics.inheritance import skill_pool
from sim.home.core.state import MAIN, effects
from sim.home.tests.scenarios import summary, two


class CatalogTests(unittest.TestCase):
    def test_catalog(self):
        a = public_catalog()
        self.assertEqual(len(a["furniture"]), 646)
        self.assertEqual(len({key for i in a["furniture"].values() for key in i["effects"]}), 21)
        self.assertEqual(sum(len(v) for v in a["parts"].values()), 761)
        self.assertEqual(a["furniture"]["special_superdisease"]["effects"]["StrayDisorderChance"], .25)
        self.assertTrue(a["furniture"]["autofeeder"]["removed"])
        self.assertEqual(len(catalog()["shapes"]), 647)

    def test_tables(self):
        d = catalog()
        self.assertEqual(len(skill_pool(blank())), 93)
        self.assertEqual(len(d["diseases"]["birth_defects"]), 22)
        self.assertEqual(d["diseases"]["birth_defects"].count("TOURETTES"), 2)
        self.assertEqual([i["cost"] for i in d["frank"]], [1, 25, 50, 100])
        self.assertEqual(d["frank"][1]["upgrades"], ["MediumHouse", "MediumHouse_SmallRoom"])

    def test_signed_health(self):
        s = two()
        s["rooms"][MAIN]["items"] = ["special_healthidol"]*4 + ["poop"]*2
        s["rooms"][MAIN]["effects"] = {"Health": -1}
        z = inspect(s)["rooms"][MAIN]["effects"]
        self.assertEqual((z["Health"], z["H+"], z["H-"]), (15, 20, 5))

    def test_nested_effects(self):
        s = blank()
        c = add_cat(s, diseases=["PRIMORDIALDWARF"], passive=["CHARMING"])
        self.assertEqual(inspect(s)["cats"][0]["effective"], [3,3,3,3,3,4,17])
        c["levels"]["CHARMING"] = 2
        self.assertEqual(inspect(s)["cats"][0]["effective"][5], 5)
        self.assertEqual(c["stats"], [5]*7)

    def test_permanent_kitten(self):
        s = two()
        s["cats"][1]["diseases"] = ["ETERNALYOUTH"]
        self.assertEqual(effects(s, MAIN)[0]["Stimulation"], 1)
        self.assertTrue(inspect(s)["cats"][1]["young"])
        self.assertEqual(summary(s)["pairs"], 0)
