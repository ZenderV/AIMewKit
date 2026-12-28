"""Extract unconditional fields only. Reject ambiguous or changed key mappings."""
from collections import defaultdict


from rooms.generators.skills import data,read
import re

parts=('body','head','tail','legs','eyes','eyebrows','ears','mouth','texture')
axes=('str','dex','con','int','spd','cha','lck','shield','divine_shield')

def catalog():
    entries=defaultdict(dict)
    for path in sorted((data/'mutations').glob('*.gon')):
        for field in read(path):
            part,num,*tail=field.path
            if part!=path.stem or part not in parts or not re.fullmatch('-?[0-9]+',num):
                raise ValueError(field)
            record=entries[f'M/{part}/{num}']
            if len(tail)==1 and tail[0] in axes:
                if tail[0] in record or not re.fullmatch('-?[0-9]+',field.value) or abs(int(field.value))>100:
                    raise ValueError(field)
                record[tail[0]]=int(field.value)
            elif tail!=['tag']:
                record['other']=1
    return {key:(parts.index(key.split('/')[1]),*(d.get(k,0) for k in axes),d.get('other',0))
            for key,d in sorted(entries.items())}

def generate(emit):
    records=catalog()
    from rooms.generators.assets import host
    path=host/'src/trait_catalog.generated.hpp'
    reader=path.read_text(encoding='utf8')
    native={f'M/{k}/{n}' for k,n in re.findall(r'\{"(\w+)", (-?\d+), (?:false|true), "',reader)}
    # The host can have negative IDs represented as -2, not unsigned integers.
    if len(native)!=761 or native!=set(records):
        raise ValueError('Mutation catalog differs from the pinned reader')
    # Player decision values are frozen at 0.1.11. The standalone core uses catalog().
    del records['M/mouth/329']
    records['M/mouth/328']=(7,0,0,0,0,0,0,0,0,0,1)
    # The host reader has a second stat table. Keep its flags and deltas consistent.
    replacements={
        '"mouth", 328,': (5, 2, 0),
        '"Boils",': (5, -1, -2),
        '"Declawed",': (0, -2, -3),
        '"FelineAids",': (4, -1, 0),
    }
    result=[]
    for line in reader.splitlines(keepends=True):
        if line.startswith('    {"mouth", 329,'):
            continue
        for key,(index,current,previous) in replacements.items():
            if line.startswith('    {'+key):
                start=line.rindex('{')+1
                end=line.index('}',start)
                stats=list(map(int,line[start:end].split(',')))
                assert len(stats)==7 and stats[index]==current
                stats[index]=previous
                line=line[:start]+', '.join(map(str,stats))+line[end:]
        result.append(line)
    path.write_text(''.join(result),encoding='utf8')
    emit_values(records,emit)


def emit_values(records,emit):
    emit('part_values.inl','\n'.join('{"%s",%d,{%s},%d,%d,%d},'%
        (key,row[0],','.join(map(str,row[1:8])),*row[8:]) for key,row in records.items()))
