"""Read-only view of house geometry. All coordinates use the simulator's bottom-left origin."""
from collections import defaultdict
from copy import deepcopy
from functools import lru_cache
import json
from pathlib import Path

from sim.home.core.catalog import catalog, fields
from .furnishings import transfer
from .layout import can_place, current_layout, dependents, plan_layout, shape, surface
from sim.home.core.state import blank, require, validate


@lru_cache(None)
def positions(house):
    result = defaultdict(lambda:[0,0])
    for field in fields('house.gon'):
        p = field.path
        if p[:3]==('houses',house,'room_positions'):
            result[p[3]][p[4]] = int(field.value)
    return dict(result)


@lru_cache(maxsize=1)
def examples():
    return json.loads((Path(__file__).parents[1]/'examples/blueprint_examples.json').read_bytes())


def frame(key,step):
    require(key in examples(),'未知回放样本')
    sample = examples()[key]
    actions = sample['steps']
    require(type(step) is int and 0<=step<=len(actions),'回放步数越界')
    s = blank()
    s.update({k:deepcopy(sample[k]) for k in ('house','rooms','inventory')})
    for a in actions[:step]:
        room = s['rooms'][a['room']]
        if a['op']=='place':
            transfer(s,dict(a,require_fit=True,anchors=room['anchors']+[a['at']]))
        else:
            transfer(s,a)
            if not room['items']:
                room['anchors'] = []
            require('anchors' in room,'样本支撑链不完整')
    return validate(s),len(actions),actions[step-1] if step else None


def slots(live,w,h,item):
    """Ask can_place at every anchor. Explain rejections separately for the UI."""
    body,feet = shape(item)
    valid,failed = [],{}
    for y in range(1,h+1):
        for x in range(1,w+1):
            inside = all(1<=x+a<=w and 1<=y+b<=h for a,b,t in body if t!=4)
            if body and inside and can_place(live,body,feet,x,y):
                valid.append([x,y])
                continue
            reasons = set()
            if not inside or not body:
                reasons.add('outside')
            for a,b,t in body:
                cell = live.get((x+a,y+b))
                if cell is None:
                    reasons.add('outside')
                elif cell in (6,7,8):
                    reasons.add('reserved')
                elif (t in (1,2) and cell in (1,2,5)) or (t==5 and cell in (2,5)):
                    reasons.add('occupied')
            if any(live.get((x+a,y+b))!=2 for a,b in feet):
                reasons.add('support')
            failed[f'{x},{y}'] = sorted(reasons)
    return dict(item=item,body=body,feet=feet,valid=valid,failed=failed)


def blueprint(state,*,example='',step=0,probe='',reflow=False,optimized=False):
    require(type(reflow) is bool and type(optimized) is bool,'试排标记无效')
    count,last = 0,None
    if example:
        state,count,last = frame(example,step)
    if probe:
        f = catalog()['furniture'].get(probe)
        require(f and f.get('model') and not f.get('removed'),'无此家具模型')
    house = state['house']
    origins = positions(house)
    rooms = {}
    for key,r in state['rooms'].items():
        original = current_layout(state,key)
        pl = plan_layout(state,key,new_placement=True) if reflow else original
        method = 'original' if not reflow else 'greedy'
        if reflow and optimized:
            from sim.home.furniture.space import movable,pack
            if (r['waste'] or r.get('rare_indices') or not all(movable(i) for i in r['items'])):
                pl,method = original,'protected'
            elif not pl['fits']:
                found = pack(state,key)
                if found:
                    pl,method = found,'search'
                else:
                    pl,method = original,'fallback'
        model = pl['model']
        base,live = surface(state,key,pl['anchors'])
        w,h = pl['width'],pl['height']
        def matrix(grid):
            return [[grid[x,y] for x in range(1,w+1)] for y in range(h,0,-1)]
        pieces = []
        above = dependents(pl)
        for i,k in enumerate(r['items']):
            body,feet = shape(k)
            pieces.append(dict(id=k,at=pl['anchors'][i],original=original['anchors'][i],body=body,feet=feet,
                rare=i in r.get('rare_indices',[]),special=bool(catalog()['furniture'][k].get('special')),
                parents=pl['supports'].get(str(i),[]),children=sorted(above[i])))
        rooms[key] = dict(method=method,origin=origins.get(model),model=model,w=w,h=h,capacity=pl['capacity'],
            base=matrix(base),live=matrix(live),grid=pl['grid'],mode=pl['mode'],issues=pl.get('issues',[]),
            unplaced=pl['unplaced'],pieces=pieces,free=sum(base[p]==0 and live[p]==0 for p in base),
            cats=[dict(name=c['name'],cell=c.get('cell')) for c in state['cats']
                  if c['room']==key and not c.get('away')],
            probe=slots(live,w,h,probe) if probe else None)
    return dict(house=house,rooms=rooms,step=step,total=count,last=last,example=example,reflow=reflow)
