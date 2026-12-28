from collections import Counter
import unittest

from sim.home.genetics.inheritance import base_stats, change_part, inherit_traits, maternal, part_kind, probabilities
from sim.home.core.randoms import Stream, initial, ratio
from sim.home.tests.scenarios import two


class GeneticsTests(unittest.TestCase):
    def test_favor(self):
        self.assertEqual(ratio(0, 0), .5)
        self.assertAlmostEqual(maternal(7, 1, Counter(InheritStatFavorMom=1)), 5/9)
        for st, p in [(-50, .4), (0, .5), (50, .6)]:
            self.assertAlmostEqual(maternal(7, 1, Counter(Stimulation=st)), p)
        self.assertAlmostEqual(probabilities(Counter(Stimulation=20))["second"], .12)

    def test_skillshare_does_not_draw(self):
        m, d = two()["cats"]
        m.update(passive=["SKILLSHARE", "EXTRA"], levels={"SKILLSHARE": 2})
        d.update(passive=["OTHER", "SKILLSHARE"], levels={"SKILLSHARE": 2})
        c = two()["cats"][0]
        r = Stream(initial(1234))
        z = Counter(Stimulation=-100, NoDefectRoll=1, InheritDisorderChance=-10)
        inherit_traits(r, c, m, d, z)
        self.assertEqual(c["passive"], ["OTHER"])
        self.assertEqual(r.draws, 0)

    def test_disease_duplicate_and_block(self):
        m, d = two()["cats"]
        m["diseases"] = d["diseases"] = ["OCD"]
        c = two()["cats"][0]
        z = Counter(InheritDisorderChance=40, NoDefectRoll=1)
        _, p = inherit_traits(Stream(initial(7)), c, m, d, z)
        self.assertEqual(c["diseases"], ["OCD"])
        self.assertEqual(p["extra_disease"], 0)

    def test_environment_pool(self):
        r = Stream(initial(99))
        c = two()["cats"][0]
        c["parts"] = {"head": 759}
        for _ in range(9):
            names, v = change_part(r, c)
            self.assertEqual(part_kind(names[0], v), 1)
            self.assertEqual(c["parts"]["head"], 759)
        self.assertIsNone(change_part(r, c))
        names, v = change_part(r, c, defect=True)
        self.assertEqual(part_kind(names[0], v), -1)

    def test_base_stats(self):
        r = Stream(initial(25))
        for _ in range(200):
            v = base_stats(r)
            self.assertEqual(sum(v), 35)
            self.assertTrue(min(v) >= 3 and max(v) <= 7)
