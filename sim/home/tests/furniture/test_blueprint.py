"""The furniture inspector is a projection only, including sample playback."""
from copy import deepcopy
import unittest

from sim.home import demo,layout,run
from sim.home.furniture.blueprint import blueprint,examples
from sim.home.furniture.layout import plan_layout
from sim.home.api.server import dispatch
from sim.home.core.state import MAIN,room


class BlueprintTests(unittest.TestCase):
    def test_model_controls_attic(self):
        s = demo()
        original = deepcopy(s)
        for house,y,w,h,n in [('House1',9,18,5,32),('House2',9,35,9,136),('House3',17,35,9,136)]:
            # Same room count, different house model.
            test = dict(s,house=house)
            z = dispatch('blueprint',dict(state=test))['rooms']['Attic']
            self.assertEqual((z['origin'],z['w'],z['h'],z['capacity']),([0,y],w,h,n))
            self.assertEqual(z['grid'],layout(test,'Attic')['grid'])
        self.assertEqual(s,original)

    def test_replay_positions(self):
        s = demo()
        for key,count in [('10',2),('30',3),('50',4),('100',5)]:
            d = blueprint(s,example=key)
            self.assertEqual(len(d['rooms']),count)
            self.assertEqual(d['rooms'][MAIN]['origin'],[1,1])
        full = blueprint(s,example='540',step=252)
        self.assertEqual(full['rooms']['Floor2_Small']['origin'],[1,9])
        self.assertEqual(full['rooms']['Floor2_Large']['origin'],[18,9])
        self.assertEqual(sum(r['capacity'] for r in full['rooms'].values()),584)
        self.assertFalse(any(r['unplaced'] for r in full['rooms'].values()))
        with self.assertRaises(ValueError):
            blueprint(s,example='540',step=253)

    def test_lost_items_retain_origin(self):
        s = demo()
        d = dispatch('blueprint',dict(state=s,example='820',reflow=True))
        self.assertEqual(sum(len(z['unplaced']) for z in d['rooms'].values()),7)
        attic = d['rooms']['Attic']
        self.assertEqual(len(attic['unplaced']),6)
        self.assertIsNone(attic['pieces'][43]['at'])
        self.assertEqual(attic['pieces'][43]['original'],[20,4])
        self.assertFalse(blueprint(s,example='820')['rooms']['Attic']['unplaced'])

    def test_stack_and_probe(self):
        d = demo()
        old = deepcopy(examples())
        for i,n in enumerate([0,1,2,2,1,0]):
            z = blueprint(d,example='stack',step=i,probe='object_smallrock')['rooms'][MAIN]
            self.assertEqual(len(z['probe']['valid']),n)
            if not i:
                self.assertEqual(z['free'],89)
                self.assertEqual(z['pieces'][0]['children'],list(range(1,7)))
                self.assertIn('support',z['probe']['failed']['5,3'])
        self.assertEqual(examples(),old)

    def test_slots_match_new_placement(self):
        s = demo()
        s['rooms']['Attic'] = dict(room(),anchors=[[4,1]],items=['object_box'])
        for item in ['object_smallrock','object_cattree1','set_wooden_chair']:
            probe = blueprint(s,probe=item)['rooms']['Attic']['probe']
            test = deepcopy(s)
            r = test['rooms']['Attic']
            r['items'].append(item)
            for x in range(1,19):
                for y in range(1,6):
                    fits = plan_layout(test,'Attic',r['anchors']+[[x,y]],new_placement=True)['fits']
                    self.assertEqual([x,y] in probe['valid'],fits,(item,x,y))

    def test_no_effect_on_live_state(self):
        s = demo()
        original = deepcopy(s)
        expected = run(deepcopy(s),2)
        for key in ['',*examples()]:
            dispatch('blueprint',dict(state=s,example=key,probe='object_box',reflow=True))
        self.assertEqual(s,original)
        self.assertEqual(run(s,2),expected)
