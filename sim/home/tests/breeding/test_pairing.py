import unittest

from sim.home import add_cat, pair_report, step
from sim.home.breeding.pairing import bond, quota, weight
from sim.home.core.randoms import Stream
from sim.home.core.state import MAIN, kinship
from sim.home.tests.scenarios import summary, two


class BreedingTests(unittest.TestCase):
    def test_fixed_stream(self):
        r = Stream({"words": ["1", "2", "3", "4"], "draws": 0})
        self.assertEqual(r.word(), 5)
        self.assertEqual(r.s, [7, 0, 262146, 6 << 45])
        before = r.save()
        self.assertEqual([r.roll(p) for p in (-.5, 0, 1, 2)], [False, False, True, True])
        self.assertEqual(before, r.save())

    def test_genealogy(self):
        s = two()
        for _ in range(2):
            add_cat(s, parents=(1, 2))
        add_cat(s, parents=(3, 4))
        phi = kinship(s)
        self.assertEqual(phi(3, 4), .25)
        self.assertEqual(phi(5, 5), .625)
        self.assertEqual(phi(1, 3), .25)

    def test_direction(self):
        s = two()
        a, b = s["cats"]
        self.assertAlmostEqual(weight(a, b, 0, 1), 1.05)
        self.assertAlmostEqual(weight(a, b, .05, 1), 1.05*15/19)
        self.assertEqual(weight(a, b, .125, 1), 0)
        a.update(lover=2, bond=.5)
        self.assertAlmostEqual(weight(a, b, .125, 0), 1.575)
        b.update(blocked=True)
        self.assertEqual(weight(a, b, 0, 0), 0)

    def test_pair_report(self):
        s = two()
        a, b = s["cats"]
        a.update(libido=.8, fertility=1.35, stats=[7]*7)
        b.update(libido=.5/1.05, stats=[7, 7, 4, 4, 4, 5, 4])
        s["rooms"][MAIN]["effects"] = {"Stimulation": 50}
        p = pair_report(s, 1, 2)
        self.assertAlmostEqual(p["success_first"][0], .3)
        self.assertAlmostEqual(p["perfect"], .07776)
        self.assertAlmostEqual(p["litter"][2], .35)

    def test_block_vs_suppress(self):
        s = two()
        s["rooms"][MAIN]["items"] = ["special_birthcontrol"]
        q = summary(s)
        self.assertEqual((q["pairs"], q["born"]), (1, 0))
        s["rooms"][MAIN]["items"] = ["special_suppressoridol"]
        self.assertEqual(summary(s)["pairs"], 0)

    def test_first_day(self):
        s = two()
        s["rooms"][MAIN]["effects"] = {"Comfort": -10, "PreventKittens": 1}
        self.assertEqual(summary(s)["pairs"], 0)
        s["day"] = 0
        self.assertEqual(summary(s)["born"], 1)

    def test_quota(self):
        expected = {(15, 5): 5, (14, 8): 6, (23, 6): 4, (24, 6): 3, (34, 6): 2}
        for (r, b), n in expected.items():
            self.assertEqual(quota("House1", r, b), n)
        self.assertEqual(quota("House2", 24, 6), 6)
        self.assertEqual(quota("House3", 99, 11), 5)

    def test_excess_all_kept_advances_once(self):
        s = two()
        s["census"] = 20
        s["cats"][0]["fertility"] = 2
        out = step(s, trace=True)
        self.assertEqual(sum(v[1] == "quota" for v in out["nights"][0]["draws"]), 1)
        self.assertEqual(out["nights"][0]["summary"]["kept"], 2)
        self.assertIsNone(out["state"]["census"])

    def test_exempt_and_pedigree(self):
        s = two()
        for _ in range(2):
            add_cat(s, sex=2, libido=3, fertility=2, stats=[7]*7)
        for c in s["cats"]:
            c.update(fertility=2, sex=2, pref=2)
        s["census"] = 100
        out = step(s)
        self.assertEqual(out["nights"][0]["summary"]["discarded"], 2)
        self.assertEqual(len(out["state"]["pedigree"]), 8)
        s["rooms"][MAIN]["items"] = ["special_bottlecap"]
        self.assertEqual(summary(s)["kept"], 4)

    def test_bond(self):
        a, b = two()["cats"]
        bond(a, b)
        self.assertEqual(a["bond"], .25)
        bond(a, b)
        self.assertAlmostEqual(a["bond"], .325)
        bond(a, b, True, True)
        self.assertEqual(a["hostility"], .5)
