"""Resolve skill IDs against class definitions, variant chains, and the Chinese text table."""
import csv
import json
from pathlib import Path
import re
import sys
from collections import defaultdict
from functools import lru_cache
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root))
from shared.gon import parse
from sim.home.core.catalog import DATA as data

def read(file):
    return parse((data/file).read_text(encoding='utf-8-sig'))

def positive(raw):
    return bool(re.match(r'^[1-9][0-9]*(?:$|[+*])',raw))

def tags(fields):
    def value(*args):return fields.get(args,'')
    def effect(*names):return any(positive(value('damage_instance','effects',k)) for k in names)
    flags=0
    if positive(value('damage_instance','heal')) or effect('HealthRegenUp','DamageOrHealConditionally'):flags|=1
    if effect('Stun','Freeze','Sleep','Petrify','Charmed','Immobile','Blind'):flags|=2
    if effect('Shield','DivineShield','Cleanse','Taunting'):flags|=4
    if positive(value('damage_instance','damage')) or positive(value('damage_instance','raw_damage')):
        reach=value('target','max_range')
        if reach.isdecimal() and int(reach)>=3:flags|=8
        elif value('template') in ('melee_attack','dash_attack'):flags|=16
    return flags

@lru_cache(None)
def load():
    with (data/'text/combined.csv').open(encoding='utf-8-sig',newline='') as stream:
        names={r[0]:r[-1].replace('\u200b','').strip() for r in csv.reader(stream) if r}
    classes=defaultdict(list)
    for path in ('classes/classes.gon','classes/advanced_classes.gon'):
        for field in read(path):
            if field.path[1]=='levelup_stats':
                classes[field.path[0]].append('str dex con int spd cha lck'.split().index(field.value))
    assert len(classes)==14
    definitions=defaultdict(dict)
    owners={}
    for owner in classes:
        for kind,prefix in (('abilities','A/'),('passives','P/')):
            for f in read(f'{kind}/{owner.lower()}_{kind}.gon'):
                key=prefix+f.path[0].upper()
                if key in owners and owners[key]!=owner:raise ValueError(key)
                owners[key]=owner
                definitions[key][f.path[1:]]=f.value.strip('"')
    @lru_cache(None)
    def resolve(key,depth=0):
        if depth>8:raise ValueError('variant cycle '+key)
        record=definitions.get(key,{})
        parent=record.get(('variant_of',),'')
        if not parent:return record
        return {**resolve(key[:2]+parent.upper(),depth+1),**record}
    skills={}
    for key,owner in owners.items():
        fields=resolve(key)
        label=fields.get(('meta','name') if key.startswith('A/') else ('name',))
        if not label:continue
        title=names.get(label)
        if not title:continue
        if ('variant_of',) in definitions[key] and ('meta','name') not in definitions[key]:
            title+=' · '+key[2:]
        skills[key]=(title,owner,tags(fields) if key.startswith('A/') else 0)
    assert skills['A/RANGEDHEAL']==('治愈真言','Medic',1)
    assert skills['A/DASH'][0]=='蛮牛冲撞' and skills['A/DASH'][2]==16
    assert skills['A/FREEZERAY'][2]&2 and skills['A/BLOCK'][2]&4
    assert skills['A/HUNT'][2]&8 and skills['A/RANGEDHEAL2'][2]&1
    assert skills['P/PURIFIER'][0]=='净化者'
    return names,classes,skills

@lru_cache(None)
def equipment(player=False):
    names=load()[0]
    items=defaultdict(dict)
    for p in sorted((data/'items').glob('*.gon')):
        if player and p.name.startswith('new_'):
            continue
        for f in read(p):
            if len(f.path)==2:
                items[f.path[0]][f.path[1]]=f.value.strip('"')
    def resolve(key,seen=()):
        if key in seen:raise ValueError(key)
        v=items.get(key,{})
        return {**resolve(v['variant_of'],seen+(key,)),**v} if 'variant_of' in v else v
    slots=dict(head='头部',face='面部',neck='颈部',weapon='武器',trinket='饰品')
    catalog={}
    for key in sorted(items):
        v=resolve(key)
        if v.get('kind') not in slots:continue
        name=names.get(v.get('name')) or key
        catalog[key]=(name,v['kind'],slots[v['kind']],v.get('quest_item')=='true',v.get('parasite')=='true')
    locks=[('D/'+f.path[0],f.value) for f in read('passives/disorders.gon') if f.path[1:3]==('lock_item_slot','slot')]
    assert all(slot in slots for key,slot in locks) and len(locks)==33
    assert catalog['StorageLocker'][0:4]==('储物柜','neck','颈部',True)
    assert catalog['AmoebaNeck'][-1] and catalog['Pinworm'][-1]
    return catalog,locks

@lru_cache(None)
def strays():
    table=defaultdict(dict)
    for f in read('custom_cats.gon'):
        if len(f.path)==2:table[f.path[0]][f.path[1]]=f.value
    parts=['body','head','tail','leg1','arm1','mouth']
    signatures={key:tuple(int(rec[k]) for k in parts) for key,rec in table.items()
                if all(rec.get(k,'').isdigit() for k in parts)}
    special={f.value for f in read('special_strays.gon') if f.path[1]=='catdata'}
    titles={f.value.strip('"') for f in read('special_strays.gon') if f.path[1]=='name'}
    assert len(special)==len(titles)==17 and special<=signatures.keys()
    names=set(special)
    with (data/'text/combined.csv').open(encoding='utf-8-sig',newline='') as stream:
        for row in csv.reader(stream):
            if row and row[0] in titles:names.update(s.replace('\u200b','').strip() for s in row[1:])
    names.discard('')
    return special,signatures,names

@lru_cache(None)
def destinations():
    names=load()[0]
    fields=read('chapter_id_enum.gon')
    ids={f.value:int(f.path[1]) for f in fields if f.path[0]=='chapter_id_enum'}
    labels={f.path[1]:names.get(f.value) for f in fields if f.path[0]=='chapter_names'}
    rewards={f.path[2]:int(f.value) for f in read('npc_favor_unlocks.gon')
             if f.path[:2]==('beanies_questinfo','destinations')}
    result={ids[k]:(k,labels[k],v) for k,v in rewards.items()}
    assert len(result)==9 and result[5]==('caves','山洞',200) and result[6]==('boneyard','墓园',200)
    assert all(v[1] and v[2]>0 for v in result.values())
    return result

@lru_cache(None)
def active_upgrades():
    """Use explicit variant links or shared name plus the exact stage-2 text key."""
    _,classes,skills=load()
    records=defaultdict(dict)
    for owner in classes:
        for f in read('abilities/'+owner.lower()+'_abilities.gon'):
            records['A/'+f.path[0].upper()][f.path[1:]]=f.value.strip('"')
    result={}
    for key,fields in records.items():
        base=key[:-1]
        if not key.endswith('2') or key not in skills or base not in skills or skills[key][1]!=skills[base][1]:
            continue
        parent=fields.get(('variant_of',))
        name=fields.get(('meta','name'))
        if parent is not None:
            if 'A/'+parent.upper()!=base:continue
        elif not (name and name==records[base].get(('meta','name')) and
                  fields.get(('meta','desc'))=='ABILITY_'+key[2:]+'_DESC'):
            continue
        result[key]=base
    assert len(set(result.values()))==len(result) and not set(result.values())&result.keys()
    return result

@lru_cache(None)
def training():
    names,classes,skills=load()
    pools={}
    for path in ('classes/classes.gon','classes/advanced_classes.gon'):
        for f in read(path):
            prefix={'ability_pool':'A/','passive_pool':'P/'}.get(f.path[1])
            if not prefix:continue
            key=prefix+f.value.upper()
            assert key in skills and key not in pools
            pools[key]=f.path[0]
    rules=defaultdict(lambda:defaultdict(list))
    for f in read('adventure_progression_unlocks.gon'):
        if f.path[1]!='popup':rules[f.path[0]][f.path[1]].append(f.value)
    gates={}
    events={}
    for name,rule in rules.items():
        for kind,prefix in [('unlock_ability','A/'),('unlock_passive','P/')]:
            if kind not in rule:continue
            assert set(rule)=={kind,'complete_chapter_with_class'}
            area,role=rule['complete_chapter_with_class']
            assert role in classes
            for raw in rule[kind]:
                key=prefix+raw.upper()
                assert key in pools and key not in gates
                gates[key]=(role,area)
        if name.startswith('class_unlock_') and rule.get('trigger_npc_sequence')==[name]:
            role=next(c for c in classes if name=='class_unlock_'+c.lower())
            area,=rule['complete_chapter']
            events[role]=area
    labels={c:names['CAT_CLASS_'+c.upper()+'_NAME'] for c in classes}
    assert len(gates)==60 and len(pools)==1078 and len(events)==9
    return pools,gates,events,labels

def generate(emit, *, player=False):
    names,classes,skills=load()
    encoded=lambda x:json.dumps(x,ensure_ascii=False)
    gear,locks=equipment(player)
    if player:
        # Preserve the 0.1.11 combat tags without modifying load()'s cached result.
        skills=dict(skills)
        for key in ('A/HOGRUSH2','A/PUSHMOVE2','A/PUSHTHROUGH2'):
            title,owner,_=skills[key]
            skills[key]=(title,owner,8)
    emit('destinations.inl','\n'.join('{'+str(idx)+',{'+encoded(title)+','+str(gold)+'}},'
             for idx,(_,title,gold) in sorted(destinations().items())))
    special,signatures,aliases=strays()
    emit('stray_names.inl',',\n'.join(map(encoded,sorted(aliases))))
    emit('stray_parts.inl','\n'.join('{{'+','.join(map(str,sig))+'}},' for sig in sorted(set(signatures.values()))))
    emit('equipment.inl','\n'.join('{'+encoded(key)+',{'+','.join(map(encoded,values))+'}},' for key,values in gear.items()))
    emit('locks.inl','\n'.join('{'+encoded(k)+','+encoded(slot)+'},' for k,slot in locks))
    labels=[f'{{{encoded(key)},{encoded(title)}}},' for key,(title,_,_) in sorted(skills.items())]
    emit('skills.inl','\n'.join(labels))
    emit('active_upgrades.inl','\n'.join('{'+encoded(k)+','+encoded(v)+'},' for k,v in sorted(active_upgrades().items())))
    abilities=[f'{{{encoded(key)},{{{encoded(owner)},{mask}}}}},' for key,(_,owner,mask) in sorted(skills.items())]
    emit('combat_skills.inl','\n'.join(abilities))
    roles=[]
    for cls,stats in sorted(classes.items()):
        if len(stats)!=3:continue
        title=names['CAT_CLASS_'+cls.upper()+'_NAME']
        roles.append('{'+encoded(cls)+','+encoded(title)+',{'+','.join(map(str,stats))+'}},')
    assert len(roles)==12
    emit('roles.inl','\n'.join(roles))
    pools,gates,events,titles=training()
    emit('training_classes.inl','\n'.join('{'+encoded(k)+',{'+encoded(v)+','+encoded(events.get(k,''))+'}},'
         for k,v in sorted(titles.items())))
    emit('training_pools.inl','\n'.join('{'+encoded(k)+',{'+','.join(map(encoded,(v,*gates.get(k,('','')))))+'}},'
         for k,v in sorted(pools.items())))

if __name__=='__main__':
    names,classes,skills=load()
    print(len(classes),'classes',len(skills),'IDs',sum(bool(mask) for name,cls,mask in skills.values()),'tagged')
    for id in ('A/RANGEDHEAL','A/FREEZERAY','A/DASH','A/BLOCK','A/HUNT','P/PURIFIER'):
        print(id,*skills[id])
