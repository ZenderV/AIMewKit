"""Join v2 boss layouts to character and ability data. Only emit derived priorities."""
from collections import defaultdict
from functools import lru_cache
import json
import re
import struct

import sys
from pathlib import Path
if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

from rooms.generators.skills import read, load, data, root, destinations, positive
from shared.gpak import directory
from distribution.dev_game import GAME
DEFAULT = GAME / 'resources.gpak'

def fixed_spawns(raw):
    # Version, map dimensions, layer, object count, reserved fields, tile dimensions.
    if len(raw)<275:raise ValueError('short level')
    header=struct.unpack_from('<9I',raw)
    if (header[:4]!=(2,10,10,1) or header[5:]!=(0,0,10,10) or header[4]>1024 or
        raw[36:63]!=b'\x0a\0\0\0spawns.gon\x09\0\0\0tiles.gon' or raw[63:71]!=bytes(8)):
        raise ValueError('unsupported level header')
    pos=71
    def take(fmt):
        nonlocal pos
        size=struct.calcsize(fmt)
        if pos+size>len(raw):raise ValueError('truncated level')
        row=struct.unpack_from(fmt,raw,pos)
        pos+=size
        return row
    def options():
        n,=take('<H')
        if not 1<=n<=512:raise ValueError('invalid random list')
        for _ in range(n):take('<HH')
    for _ in range(100):
        if take('<H')[0]==65535:options()
    fixed=[]
    for _ in range(header[4]):
        x,y,spawn=take('<HHI')
        if x>=10 or y>=10:raise ValueError('spawn coordinate')
        if spawn==65535:options()
        else:fixed.append(spawn)
    if raw[pos:]!=bytes(4) or fixed.count(1)<4:raise ValueError('unknown layout tail or player spawns')
    return fixed

def definitions(folder):
    records=defaultdict(dict)
    for f in sorted((data/folder).glob('*.gon')):
        for field in read(f):
            records[field.path[0]][field.path[1:]]=field.value.strip('"')
    def resolve(name,seen=()):
        if name in seen:raise ValueError('cycle '+name)
        fields=records[name]
        parent=fields.get(('variant_of',))
        if parent:
            if parent not in records:raise ValueError('missing variant '+parent)
            return {**resolve(parent,seen+(name,)),**fields}
        return fields
    return resolve

def signals(name,character,ability):
    result={}
    obj=character(name)
    turns=obj.get(('properties','dispersed_bonus_turns'),'')
    if positive(turns):result['额外行动']=('properties.dispersed_bonus_turns',turns,4)
    for path,key in obj.items():
        if path[0]!='abilities' or path[1] not in ('attack','spells') or key=='None':continue
        action=ability(key)
        if not action:raise ValueError('missing ability '+key)
        template=action.get(('template',))
        if template=='spawn':
            for field,unit in action.items():
                if field[:2]!=('spawn','object'):continue
                target=character(unit)
                if target.get(('properties','faction'))!='enemies':continue
                if target.get(('properties','type'))=='boss':
                    result['召唤首领单位']=(key,unit,4)
                else:result['召唤敌人']=(key,unit,2)
        for effect,label,need in [('Burn','燃烧',1),('Poison','中毒',1),('Webbed','蛛网',8),
                                   ('Slow','减速',8),('Stun','眩晕',8),('Reanimate','复活',2)]:
            value=action.get(('damage_instance','effects',effect),'')
            if positive(value) or re.fullmatch('[1-9][0-9]*%',value):
                result.setdefault(label,(key,effect+'='+value,need))
        damage=action.get(('damage_instance','damage'),'')
        if template in ('lobbed_attack','straightshot_attack') and positive(damage):
            result['抛射或直射']=(key,damage,4)
        if re.match(r'^(?:[7-9]|[1-9][0-9]+)(?:$|[+])',damage):
            result['高伤技能']=(key,damage,4)
            if template=='melee_attack':result['近身重击']=(key,damage,8)
    return result

@lru_cache(None)
def study():
    names=load()[0]
    fields=read('chapter_id_enum.gon')
    ids={f.value:int(f.path[1]) for f in fields if f.path[0]=='chapter_id_enum'}
    routes={};groups={}
    for f in fields:
        if f.path[0]!='chapter_names' or ids[f.path[1]]<2:continue
        k=f.path[1]
        meta={x.path:x.value for x in read('maps/'+k+'.gon')}
        assert meta['chapter_id',]==k and meta['levels','boss',0]=='boss'
        groups[k]=(ids[k],names[f.value],meta['levels','folder']+'/boss/')
    for f in read('house_boss_info.gon'):
        if f.path[1]=='level':groups[f.path[0]]=(0,'守家',f.value.strip('"'))
    assert len(groups)==27
    spawns={int(f.path[0]):f.value for f in read('spawns.gon') if f.path[1:]==('object',)}
    character=definitions('characters')
    ability=definitions('abilities')
    with DEFAULT.open('rb') as file:
        index={e.path[7:]:e for e in directory(file) if e.path.startswith('levels/') and e.path.endswith('.lvl')}
        for key,(chapter,label,prefix) in groups.items():
            evidence={};layouts={};common=None;titles=set()
            for path,e in sorted(index.items()):
                if not (path.startswith(prefix) if chapter else path==prefix):continue
                file.seek(e.offset)
                ids_here=fixed_spawns(file.read(e.size))
                bosses=sorted(spawns[i] for i in ids_here if i in spawns and
                              character(spawns[i]).get(('properties','type'))=='boss')
                if not bosses:raise ValueError('no boss in '+path)
                layouts[path]=bosses
                mask=0
                for name in bosses:
                    info=character(name)
                    title=names.get(info.get(('graphics','name'))) or name
                    titles.add(title if '{' not in title else name)
                    if name not in evidence:evidence[name]=signals(name,character,ability)
                    for _,_,flag in evidence[name].values():mask|=flag
                common=mask if common is None else common&mask
            if not layouts:raise ValueError('empty route '+key)
            reasons=sorted({desc for record in evidence.values() for desc,(_,_,flag) in record.items() if flag&common})
            routes[key]=dict(chapter=chapter,area=label,bosses=sorted(titles),emphasis=common,
                reasons=reasons,layouts=layouts,evidence=evidence)
    for i,(key,title,_) in destinations().items():
        assert routes[key]['chapter']==i and routes[key]['area']==title
    return routes

def generate(emit, *, player=False):
    rows=[]
    for key,v in sorted(study().items(),key=lambda item:(item[1]['chapter'],item[0])):
        if player and key=='lab':
            reasons=sorted({desc for record in v['evidence'].values()
                            for desc,(_,_,flag) in record.items() if flag&1})
            v=dict(v, emphasis=1, reasons=reasons)
        cells=[key,v['chapter'],v['area'],'、'.join(v['bosses']),v['emphasis'],'、'.join(v['reasons'])]
        rows.append('{'+','.join(json.dumps(c,ensure_ascii=False) for c in cells)+'},')
    emit('routes.inl','\n'.join(rows))

if __name__=='__main__':
    routes=study()
    (root/'build/encounters.json').write_text(json.dumps(routes,ensure_ascii=False,indent=2),encoding='utf8')
    generate(lambda name,body:print(body))
