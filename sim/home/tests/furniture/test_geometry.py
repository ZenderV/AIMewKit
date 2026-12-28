import unittest

from sim.home import apply, blank, demo, upgrade
from sim.home.api.server import dispatch
from sim.home.core.state import MAIN


class GeometryTests(unittest.TestCase):
    def test_attic_growth(self):
        from sim.home.furniture.layout import layout
        s = demo()
        self.assertEqual(layout(s,"Attic")["capacity"], 32)
        upgrade(s, "MediumHouse")
        self.assertEqual(layout(s,"Attic")["capacity"], 136)
        self.assertEqual(layout(s)["capacity"], 112)

    def test_support(self):
        s = blank()
        s["rooms"][MAIN]["items"] = ["special_foodbox", "special_bottlecap"]
        def test(anchors):
            return dispatch("layout", {"state":s,"room":MAIN,"anchors":anchors})
        ok = test([[1,1], [2,2]])
        self.assertTrue(ok["fits"])
        self.assertEqual(ok["supports"]["1"], [0])
        self.assertFalse(test([[1,1], [1,1]])["fits"])
        self.assertFalse(test([[1,1], [3,2]])["fits"])
        self.assertFalse(test([[16,1], [2,1]])["fits"])

    def test_fit_is_optional(self):
        s = blank()
        s["inventory"]["special_bottlecap"] = 1
        cmd = {"op":"place","item":"special_bottlecap","room":MAIN,"anchors":[[1,4]]}
        with self.assertRaisesRegex(ValueError, "支撑"):
            apply(s, [{**cmd,"require_fit":True}])
        self.assertEqual(apply(s,[cmd])["state"]["inventory"]["special_bottlecap"], 0)
