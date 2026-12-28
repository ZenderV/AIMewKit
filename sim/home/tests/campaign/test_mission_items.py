"""Chapter 32. Synthetic item records, chapter checks and the trash drawer."""
import json
import struct
import unittest

from sim.home import apply, inspect, plan_trip, step, validate
from sim.home.campaign.beanies import import_targets, report, rules
from sim.home.campaign.shops import read_item
from sim.home.campaign.storage import read
from .test_beanies import opened, give, KEY

CLAIM = dict(op="sidequest_claim")
WEAR = [dict(op="withdraw_quest",index=0),dict(op="equip",index=0,id=2)]
STORE = [dict(op="unequip",slot="weapon",id=2),dict(op="stash",index=0)]


def record(name=KEY,flags=6,chapter=5,status=0):
    raw = name.encode()
    return (struct.pack("<IBQ",5,1,len(raw))+raw+bytes(8)+
            struct.pack("<iiIibB",-1,42,flags,1010,chapter,status))


def get_box(storage=b"",trash=b""):
    def vec(raw):
        return struct.pack("<I",int(bool(raw)))+raw
    t = dict(properties={},files=dict(inventory_storage=vec(storage),inventory_trash=vec(trash)))
    return read(t,dict(rep=0))


def carry(status=0):
    s = apply(opened(),[give(),*WEAR])["state"]
    s["cats"][0]["equipped_items"]["weapon"].update(status=status,item_flags=0x40000006)
    return s


class MissionItems(unittest.TestCase):
    def test_enum_and_tail(self):
        r = rules()
        self.assertEqual(len(r["chapter_ids"]),20)
        self.assertEqual([r["chapter_ids"][k] for k in r["destinations"]],[5,6,7,11,12,13,17,18,19])
        raw = record(flags=0x80002006,chapter=19,status=5)
        item,end = read_item(b"abc"+raw+b"extra",3)
        self.assertEqual(end,len(raw)+3)
        self.assertEqual(item,dict(name=KEY,str_aux="",durability=-1,aux=42,
                                   item_flags=0x80002006,chapter_id=19,status=5))
        for n in [0,4,len(raw)-1]:
            with self.assertRaises(ValueError):
                read_item(raw[:n],0)

    def test_read_and_claim(self):
        s = opened()
        s["sidequests"]["active"] = [KEY]
        for number,k in [(5,"caves"),(11,"moon"),(19,"endoftime")]:
            s["sidequests"]["targets"].clear()
            s["locker"] = get_box(record(flags=8192,chapter=number))
            import_targets(s)
            self.assertEqual(s["sidequests"]["targets"],{KEY:k})
            self.assertTrue(report(s)["active"][0]["ready"])
            a = apply(s,[CLAIM])["state"]
            self.assertEqual(a["coins"]-s["coins"],rules()["destinations"][k])
            self.assertFalse(a["locker"]["quest"])
            self.assertEqual(a["locker"]["slots"]["0"]["name"],KEY+"_Fixed")
            with self.assertRaises(ValueError):
                apply(a,[CLAIM])

    def test_invalid_target(self):
        s = opened()
        s["sidequests"]["active"] = [KEY]
        for n in (-1,0,4,127):
            s["locker"] = get_box(record(flags=8192,chapter=n))
            import_targets(s)
            self.assertFalse(report(s)["active"][0]["ready"])
            with self.assertRaises(ValueError):
                apply(s,[CLAIM])
        s["locker"] = get_box(record())
        s["sidequests"]["targets"][KEY] = "moon"
        with self.assertRaises(ValueError):
            validate(s)

    def test_status_and_bit(self):
        for before,after in enumerate([0,1,2,2,2,3,6]):
            s = carry(before)
            out = apply(s,[dict(op="chapter",chapter="caves",members=[2])])
            v = out["state"]["cats"][0]["equipped_items"]["weapon"]
            self.assertEqual((v["item_flags"],v["status"]),(0x40002006,after))
            self.assertEqual(out["state"]["rng"],s["rng"])
            self.assertEqual(report(out["state"])["active"][0]["carrier"],2)
            self.assertIsNone(report(out["state"])["next"])

    def test_party_filter(self):
        s = carry()
        for cmd in (dict(op="chapter",chapter="caves"),dict(op="chapter",chapter="caves",members=[3]),
                    dict(op="chapter",chapter="boneyard",members=[2]),dict(op="adventure_complete")):
            self.assertFalse(report(apply(s,[cmd])["state"])["active"][0]["completed"])
        for members in ([2,2],[False],None,[987]):
            with self.assertRaises(ValueError):
                apply(s,[dict(op="chapter",chapter="caves",members=members)])
        a = apply(s,[*STORE,dict(op="chapter",chapter="caves",members=[2])])["state"]
        self.assertFalse(report(a)["active"][0]["completed"])
        with self.assertRaises(ValueError):
            apply(a,[dict(**CLAIM,success=True)])

    def test_full_cycle(self):
        s = carry(5)
        v = plan_trip(s,11,[dict(id=2),dict(id=3)],chapters=["caves"])
        self.assertEqual(len(v["mission_events"]),1)
        self.assertEqual(v["mission_events"][0]["status"],3)
        self.assertFalse(report(v["state"])["active"][0]["completed"])
        home = step(json.loads(json.dumps(v["state"])))["state"]
        self.assertTrue(inspect(home)["sidequests"]["active"][0]["completed"])
        with self.assertRaises(ValueError):
            apply(home,[CLAIM])
        a = apply(home,[*STORE,CLAIM])
        self.assertEqual(a["state"]["coins"]-home["coins"],200)
        event = next(e for e in a["events"] if e["type"]=="sidequest_closed")
        self.assertEqual((event["observed"],event["location"]),(False,"storage"))

    def test_observed_change(self):
        s = carry()
        v = plan_trip(s,11,[dict(id=2,observed={"equipment":{}})],chapters=["caves"])
        self.assertFalse(v["mission_events"])
        v = plan_trip(s,11,[dict(id=2,lost=True)],chapters=["caves"])
        self.assertFalse(v["mission_events"])
        a = step(v["state"])["state"]
        self.assertEqual(report(a)["next"],KEY)
        b = apply(a,[CLAIM])["state"]
        self.assertEqual(b["coins"],a["coins"])
        self.assertFalse(b["sidequests"]["active"])

    def test_priority(self):
        s = opened()
        s["sidequests"]["active"] = ["AirHorn","NuclearKnife",KEY]
        s["locker"] = get_box(record(flags=8192))
        s["locker"]["quest"].append(dict(name="NuclearKnife_Glowing",item_flags=8192,chapter_id=19))
        self.assertEqual(report(s)["next"],KEY)
        with self.assertRaises(ValueError):
            apply(s,[dict(**CLAIM,item="AirHorn")])
        a = apply(s,[CLAIM,CLAIM])["state"]
        self.assertEqual(a["coins"],s["coins"]+700)
        self.assertEqual(report(a)["next"],"AirHorn")
        self.assertEqual(a["locker"]["slots"]["1"]["name"],"NuclearKnife_Fixed")

    def test_trash(self):
        s = apply(opened(),[give()])["state"]
        out = apply(s,[dict(op="discard_item",index=0)])["state"]
        self.assertEqual(report(out)["active"][0]["locations"],["trash"])
        self.assertIsNone(report(out)["next"])
        again = apply(out,[dict(op="restore_item",index=0)])["state"]
        self.assertEqual(again["locker"],s["locker"])
        out["locker"] = get_box(trash=record(status=5))
        with self.assertRaises(ValueError):
            apply(out,[dict(op="restore_item",index=0)])
        for raw in [record(name="PutridLeech"),record(flags=8192)]:
            s["locker"] = get_box(raw)
            with self.assertRaises(ValueError):
                apply(s,[dict(op="discard_item",index=0)])

    def test_capacity(self):
        s = opened()
        box = s["locker"]
        box["slots"] = {str(i):dict(name="Helmet") for i in range(9)}
        box["trash"] = [dict(name="Helmet"),dict(name=KEY)]
        with self.assertRaises(ValueError):
            apply(s,[dict(op="restore_item",index=0)])
        a = apply(s,[dict(op="restore_item",index=1),dict(op="discard_item",slot=1),
                     dict(op="restore_item",index=0)])["state"]
        self.assertEqual(len(a["locker"]["slots"]),9)
        self.assertEqual(a["locker"]["quest"],[dict(name=KEY)])
        self.assertEqual(a["locker"]["trash"],[dict(name="Helmet")])

    def test_overflow(self):
        s = apply(carry(),[dict(op="chapter",chapter="caves",members=[2]),*STORE])["state"]
        s["locker"]["slots"] = {str(i):dict(name="Helmet") for i in range(9)}
        out = apply(s,[CLAIM])
        self.assertEqual(out["state"]["supplies"][KEY+"_Fixed"],1)
        self.assertTrue(any(e["type"]=="reward_overflow" for e in out["events"]))

    def test_reject_malformed(self):
        for patch in [dict(status=True),dict(item_flags=2**32),dict(chapter_id=128),
                      dict(chapter_id=-2),dict(status=256)]:
            s = opened()
            s["locker"]["trash"] = [dict(name=KEY,**patch)]
            with self.assertRaises(ValueError):
                validate(s)
