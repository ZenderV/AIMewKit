"""Beta class data for per-parent inheritance and the ordinary starting ability."""
from collections import Counter
from functools import lru_cache


from shared.gon import parse
import re

@lru_cache(None)
def pools(data):
    def fields(path):
        return parse((data/path).read_text(encoding='utf-8-sig'))
    birth=['D/'+f.value.upper() for f in fields('passive_pools.gon') if f.path[0]=='birth_defects']
    if len(birth)!=22 or Counter(birth).most_common(1)!=[('D/TOURETTES',2)]:
        raise ValueError('先天障碍池权重变化')
    starters=['A/'+f.value.upper() for f in fields('classes/classes.gon')
              if f.path[:2]==('Colorless','ability_pool')]
    if len(starters)!=108:raise ValueError('无职业技能表变化')
    classed=set()
    for kind,prefix,field in [('abilities','A/',('meta','class')),('passives','P/',('class',))]:
        files=sorted((data/kind).glob('*_'+kind+'.gon'))
        for path in files:
            for f in fields(path.relative_to(data)):
                if f.path[1:]==field and f.value.strip('"').upper()!='COLORLESS':
                    key=prefix+f.path[0].upper()
                    classed.add(re.sub(r'\d+$','',key) if prefix=='A/' else key)
    if 'P/CARETAKER' not in classed or 'A/BLOCK' in classed or 'A/RANGEDHEAL' not in classed:
        raise ValueError('职业归属记录变化')
    locked={'A/'+f.value.upper() for f in fields('locked_content.gon') if f.path[0]=='locked_abilities'}
    if len(locked.intersection(starters))!=15:raise ValueError('锁定技能数变化')
    return birth,starters,sorted(classed),locked

@lru_cache(None)
def class_tables(data):
    tables={}
    locked={}
    for f in parse((data/'locked_content.gon').read_text(encoding='utf-8-sig')):
        if f.path[0] in ('locked_abilities','locked_passives'):
            kind='A/' if f.path[0]=='locked_abilities' else 'P/'
            locked[kind+f.value.upper()]=True
    for name in ('classes','advanced_classes'):
        for f in parse((data/f'classes/{name}.gon').read_text(encoding='utf-8-sig')):
            if len(f.path)!=3 or f.path[1] not in ('ability_pool','passive_pool'):continue
            kind='A/' if f.path[1]=='ability_pool' else 'P/'
            tables.setdefault((f.path[0],kind),[]).append(kind+f.value.upper())
    return tables,locked
