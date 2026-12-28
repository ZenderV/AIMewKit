from collections import Counter
import unittest

from sim.home import apply, demo
from sim.home.core.catalog import catalog
from sim.home.core.engine import Context
from sim.home.household.settlement import health
from sim.home.tests.scenarios import two


class InjuryAndCampaignTests(unittest.TestCase):
    def test_injury_mapping_and_stats(self):
        from sim.home.core.state import stats
        from sim.home.household.settlement import FIGHT_STATS
        self.assertEqual(len(catalog()["injuries"]),12)
        for slot, dim in enumerate(FIGHT_STATS):
            c = two()["cats"][0]
            c["injuries"][slot] = 2
            self.assertEqual(stats(c),[7-2*(i==dim) for i in range(7)])
            self.assertEqual(c["stats"],[7]*7)
        c["injuries"] = [0]*7+[1]*5+[0]*4
        self.assertEqual(stats(c),[6,6,5,6,7,6,4])

    def test_equipped_and_hungry(self):
        from sim.home.core.state import stats
        c = two()["cats"][0]
        c.update(equipment={"head":"LuckyHat"},hungry=True,age=1)
        self.assertEqual(stats(c),[4]*6+[5])
        self.assertEqual(c["stats"],[7]*7)

    def test_immunity_and_force(self):
        from sim.home.household.settlement import injure
        ctx = Context(two(), False)
        c = ctx.s["cats"][0]
        c["equipment"] = {"neck":"BulletproofVest"}
        injure(ctx, c)
        self.assertEqual((sum(c["injuries"]),ctx.r.draws),(0,0))
        c.update(equipment={"head":"Helmet"},passive=["THICKSKULL"])
        injure(ctx, c)
        self.assertEqual((sum(c["injuries"]),ctx.r.draws),(0,2))
        c.update(equipment={})
        injure(ctx,c)
        self.assertEqual(c["injuries"][3],1)
        self.assertIn(c["scars"]["head"],range(23,34))
        self.assertEqual(ctx.r.draws,5)

    def test_treatment(self):
        ctx = Context(two(), False)
        c = ctx.s["cats"][0]
        c["injuries"][3:5] = [1,1]
        c["scars"]["head"] = 28
        health(ctx,c,Counter({"H+":100}))
        self.assertEqual(c["injuries"][3:5],[0,1])
        self.assertFalse(c["scars"])
        self.assertEqual(ctx.r.draws,1)
        health(ctx,c,Counter({"H+":100}))
        self.assertEqual(ctx.r.draws,1)
        c["injuries"][1]=1
        health(ctx,c,Counter({"H+":100}))
        self.assertEqual(ctx.r.draws,3)

    def test_quiet_night(self):
        from sim.home.household.settlement import quiet_night
        ctx = Context(two(),False)
        ctx.log("age",stage=1)
        quiet_night(ctx)
        self.assertEqual(ctx.r.draws,2)
        self.assertEqual(ctx.events[-1]["type"], "quiet")
        ctx.log("rejection",below_threshold=True)
        quiet_night(ctx)
        self.assertEqual(ctx.r.draws,2)

    def test_instance_exchange(self):
        from sim.home.campaign.shops import offer
        s = demo()
        item = dict(offer("item","LuckyHat",10),durability=-1,aux=0,str_aux="")
        s["shops"]["tracy"] = [item]
        c = s["cats"][0]
        c["equipment"] = {"head":"Helmet"}
        out = apply(s,[dict(op="buy",shop="tracy",index=0),dict(op="equip",id=1,index=0)])["state"]
        self.assertEqual(out["cats"][0]["equipment"],{"head":"LuckyHat"})
        self.assertEqual(out["supplies"],{"Helmet":1,"LuckyHat":0})
        back = apply(out,[dict(op="unequip",id=1,slot="head")])["state"]
        self.assertEqual(back["supply_items"][-1]["durability"],-1)
        self.assertEqual(back["supplies"]["LuckyHat"],1)
        self.assertNotIn("supply_items",s)
        with self.assertRaises(ValueError):
            apply(back,[dict(op="equip",id=1,index=-1)])

    def test_shop_roll_instance(self):
        from sim.home.campaign.shops import item_instance
        ctx = Context(two(),False)
        self.assertEqual(item_instance(ctx,"FoodMedium"),dict(durability=1,aux=12,str_aux=""))
        self.assertEqual(ctx.r.draws,0)
        self.assertIn(item_instance(ctx,"Lighter")["durability"],range(8,13))
        self.assertIn(item_instance(ctx,"ChampionsMask")["str_aux"],("str","dex","con","int","spd","cha","lck"))
        self.assertEqual(ctx.r.draws,2)

    def test_npc_completion_threshold(self):
        from sim.home.campaign.progress import task_group, npc_points
        tasks = list(task_group()[1])
        self.assertEqual(len(tasks),50)
        self.assertEqual([npc_points(tasks[:n]) for n in (0,18,19,49,50)],[0,7,8,19,20])
        s = two()
        s["progress"] = dict(completed=tasks[:18],percent=9,threshold=10,parts={})
        cmd = dict(op="milestone",task=tasks[18])
        result = apply(s,[cmd,cmd])
        p = result["state"]["progress"]
        self.assertEqual((p["threshold"],p["percent"]),(20,10))
        self.assertTrue(p["parts"])
        self.assertEqual(sum(e["type"]=="cover_mutation" for e in result["events"]),1)
        self.assertEqual(s["cats"],result["state"]["cats"])
        self.assertGreaterEqual(result["state"]["rng"]["draws"],10)
