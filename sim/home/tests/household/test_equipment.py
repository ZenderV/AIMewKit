"""Equipment branches independent of any strategy or operating system randomness."""
from copy import deepcopy
import unittest

from sim.home import add_cat, apply, blank, inspect
from sim.home.core.catalog import catalog
from sim.home.core.engine import Context
from sim.home.household.equipment import loadout
from sim.home.household.settlement import injure
from sim.home.core.state import stats


def wear(*names, skills=(), diseases=(), levels=None, tags=None):
    s = blank()
    gear = {catalog()["equipment"][key]["kind"]:key for key in names}
    records = {k:dict(name=gear[k], **v) for k,v in (tags or {}).items()}
    add_cat(s, equipment=gear, equipped_items=records, passive=list(skills),
            levels=levels or {}, diseases=list(diseases))
    return s


def cat(*names, **options):
    return wear(*names, **options)["cats"][0]


class EquipmentTests(unittest.TestCase):
    def test_every_item_and_set(self):
        db = catalog()
        self.assertEqual(len(db["equipment"]), 1148)
        self.assertEqual(len(db["sets"]), 103)
        self.assertEqual({rule["required"] for rule in db["sets"].values()}, {3})
        self.assertEqual(sum(any(rule["stats"]) for rule in db["sets"].values()), 12)
        self.assertEqual(sum("sets" in rule for rule in db["equipment"].values()), 810)
        for name, rule in db["equipment"].items():
            g = loadout(cat(name))
            self.assertFalse(any(v["active"] for v in g["sets"].values()), name)
            if not rule.get("dynamic"):
                self.assertEqual(g["delta"], rule["stats"], name)

    def test_true_three_piece_and_global(self):
        c = cat("LuckyHat","LuckyMask","LuckyArmor",skills=["ARMORSPECIALIST"])
        g = loadout(c)
        self.assertEqual(g["sets"]["Lucky"]["delta"][-1], 2)
        self.assertEqual(g["sets"]["Leafy"]["pieces"], 1)
        self.assertEqual(stats(c)[6], 13)
        self.assertEqual(c["stats"], [5]*7)

    def test_bonus_credit_requires_named_piece(self):
        c = cat("LuckyHat",skills=["ITEMPROXY"])
        self.assertEqual(stats(c)[6], 6)
        c["levels"] = {"ITEMPROXY":2}
        self.assertEqual(stats(c)[6], 7)
        self.assertEqual(list(loadout(c)["sets"]), ["Lucky"])
        self.assertFalse(loadout(cat(diseases=["SINGLETON"]))["sets"])
        self.assertTrue(loadout(cat("LuckyHat",diseases=["SINGLETON"]))["sets"]["Lucky"]["active"])

    def test_wildcard_is_not_two_pieces_of_its_own_set(self):
        g = loadout(cat("LuckyHat","LuckyMask","RuneofPerthro"))
        self.assertEqual({k:v["pieces"] for k,v in g["sets"].items()}, {"Rune":1,"Lucky":3,"Leafy":2})
        self.assertEqual(g["delta"][-1], 3)

    def test_equipment_sources_add_once_without_recursive_bonus(self):
        c = cat("CapAndBells","ClownMakeup","Ruffle","LuckyCoin")
        g = loadout(c)
        self.assertEqual([g["items"][k]["repeat"] for k in ("head","face","neck","trinket")], [3,3,1,3])
        self.assertEqual(g["delta"][-1], -15)

    def test_trinket_additive_passives_and_set(self):
        g = loadout(cat("CopycatHat","CopycatMask","CopycatScarf","LuckyPenny",
                        skills=["ENCHANTEDRELIC"], levels={"ENCHANTEDRELIC":2}))
        self.assertEqual(g["items"]["trinket"]["repeat"], 1+3+1+2)
        self.assertEqual(g["delta"][-1], 7)

    def test_disease_bonus_and_amulet(self):
        g = loadout(cat("TinkerersAmulet","LuckyHat",diseases=["WRENCHEDNECK"]))
        self.assertEqual(g["items"]["head"]["repeat"], 3)
        self.assertEqual(g["delta"][-1], 3)

    def test_empty_and_weightless_armor(self):
        opts = dict(skills=["UNBURDENEDMOTION","UNBURDENEDTHOUGHTS"],levels={"UNBURDENEDMOTION":2})
        self.assertEqual(stats(cat(**opts)), [5,5,5,8,11,8,5])
        c = cat("HeadBrand","LuckyMask","PrayerBeads","LuckyPenny", **opts)
        self.assertEqual(loadout(c)["empty"], ["head","neck"])
        self.assertEqual(stats(c), [5,5,5,7,9,7,7])

    def test_instance_uses_zero_and_negative_aux(self):
        self.assertEqual(stats(cat("VibratingMeteorite")), [8]*7)
        for n in (0,-3):
            c = cat("VibratingMeteorite",tags={"trinket":{"aux":n}},skills=["ENCHANTEDRELIC"])
            self.assertEqual(stats(c), [5+n*2]*7)

    def test_seeded_stat_local_stream(self):
        s = wear("ExperimentalHat",tags={"head":{"str_aux":"42"}})
        before = deepcopy(s)
        for _ in range(2):
            self.assertEqual(inspect(s)["cats"][0]["effective"], [5,5,4,7,5,5,5])
        self.assertEqual(s, before)
        for key in ("ExperimentalMask","ExperimentalNeck","ExperimentalHat","SpottedMushroom"):
            slot = catalog()["equipment"][key]["kind"]
            c = cat(key,skills=["ARMORSPECIALIST"],tags={slot:{"str_aux":"18446744073709551615"}})
            self.assertEqual(sorted(loadout(c)["delta"]), [-2,0,0,0,0,0,4])

    def test_unknown_tag_warns_never_randomizes(self):
        for key in ("ExperimentalHat","LargeMeteor","ModelingClay"):
            g = loadout(cat(key))
            self.assertTrue(g["issues"])
            self.assertEqual(g["delta"], [0]*7)

    def test_copy_stat_not_set_or_slot(self):
        c = cat("ModelingClay",tags={"weapon":{"str_aux":"LuckyCoin"}})
        self.assertEqual(stats(c)[6], 7)
        self.assertNotIn("Lucky", loadout(c)["sets"])
        c = cat("LargeMeteor",tags={"trinket":{"str_aux":"FastFooted"}},skills=["ENCHANTEDRELIC"])
        self.assertEqual(stats(c)[4], 7)

    def test_injury_copy_and_prevention_draws(self):
        s = wear("Helmet","LargeMeteor",tags={"trinket":{"str_aux":"ThickSkull"}})
        c, ctx = s["cats"][0], Context(s,False)
        injure(ctx,c)
        self.assertEqual(ctx.r.draws, 2)
        self.assertEqual(sum(c["injuries"]), 0)
        self.assertEqual(ctx.events[-1]["type"], "immune")
        self.assertEqual(ctx.events[-1]["slot"], 3)

    def test_immune_before_random(self):
        for s in (wear("FleshKid"),wear(skills=["SACRIFICIALLAMB"],levels={"SACRIFICIALLAMB":2}),
                  wear("IrradiatedObject",tags={"weapon":{"str_aux":"FleshKid"}})):
            ctx = Context(s,False)
            injure(ctx, s["cats"][0])
            self.assertEqual(ctx.r.draws, 0)
            self.assertEqual(ctx.events[-1]["type"], "immune")

    def test_round_trip_recomputes(self):
        s = wear("LuckyHat","LuckyMask","LuckyArmor")
        changes = [dict(op="unequip",id=1,slot="face"),dict(op="equip",id=1,index=0)]
        after = apply(s,changes[:1])["state"]
        self.assertEqual(stats(after["cats"][0])[6], 7)
        self.assertEqual(stats(apply(after,changes[1:])["state"]["cats"][0])[6], 9)
