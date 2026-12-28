"""Verify the new Steam image independently against the last reviewed beta."""

import sys
from pathlib import Path
if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

from distribution.audit import Game, root, hashes, images, pattern, hashlib, json, struct, out, steam, build

def check(ok, message):
    if not ok:
        raise ValueError(message)

def check_resources():
    with (steam/'resources.gpak').open('rb') as f:
        check(hashlib.file_digest(f,'sha256').hexdigest()==
              '2f45485c6956ff93349a31cdfa819142c3b8d1372469a886d1ee79f9cad24afc','GPAK changed')
    before=root/'build/beta-27388741/catalog/data'
    after=root/'build/beta-27557204/catalog/data'
    def index(d):
        return {p.relative_to(d).as_posix():hashlib.sha256(p.read_bytes()).hexdigest()
                for p in d.rglob('*') if p.is_file()}
    a,b=index(before),index(after)
    check(a.keys()==b.keys() and len(b)==238,'catalog entries changed')
    changes=sorted(k for k in a if a[k]!=b[k])
    permitted={'house.gon','events/debug_events.gon','events/npc_events.gon','butch_quest_setup.gon'}
    check(all(k in permitted or k.startswith(('characters/','abilities/','items/','text/','passives/'))
              for k in changes),'breeding data changed')
    import re
    old=(before/'house.gon').read_bytes()
    new=(after/'house.gon').read_bytes()
    stripped,count=re.subn(rb'\t\tkitten_limits \{[^}]*\}\r?\n\r?\n',b'',new)
    check(count==3 and stripped==old,'house layout changed')
    return changes

def relocate(new):
    changes=check_resources()
    pe=struct.unpack_from('<I',new.data,60)[0]
    updated=build==27561992
    check(struct.unpack_from('<I',new.data,pe+8)[0]==(1797825745 if updated else 1797805985) and
          struct.unpack_from('<I',new.data,pe+80)[0]==22749184,'unexpected PE metadata')
    original=root/'local/backups/beta-27388741/original-engine/Mewgenics.exe'
    hashes[original]=images[27388741]
    old=Game(original)
    raw=(root/'build/beta-27388741/rewrite/addresses.json').read_bytes()
    check(hashlib.sha256(raw).hexdigest()=='799f3019cd689cccee9ba4eb05b5e3fab2270e587a3cc8ffd91d55afcca8eb88',
          'previous reference map changed')
    previous={int(k,16):int(v,16) for k,v in json.loads(raw).items()}
    # Globals checked independently in port.mappings via their references,
    # unique strings, RTTI and SDK. No global shift assumption.
    table={0xf0f230:0xf0d220,0xf32638:0xf30708,0xf441c8:0xf423a8,
           0x1337130:0x1335140,0x13fe779:0x13fc9b9,0x14024a0:0x14006e0,
           0x1402860:0x1400aa0,0x1417940:0x1415b80,0x1417bd0:0x1415e10,
           0x1436790:0x14349d0}
    if updated:
        table={0xf0f230:0xf0d220,0xf32638:0xf30780,0xf441c8:0xf42268,
               0x1337130:0x1335130,0x13fe779:0x13fcaf9,0x14024a0:0x1400820,
               0x1402860:0x1400be0,0x1417940:0x1415cc0,0x1417bd0:0x1415f50,
               0x1436790:0x1434b10}
    sites=[0x285408,0x285426,0xf219d,0x294961,0x3d7310,0x2faac8,0x1ef4bb,
           0x28f926,0x28f946,0x28f94b,0x99d8b0,0x28f8bb,0x90ee92,0x912546,
           0x912660,0x912658,0x912c40,0x912c92,0x91259a,0x912615]
    lengths={}
    for address in sorted(set(previous.values())|set(sites)):
        if address in table:continue
        for size in (80,512,48,28,16):
            sig=pattern(old,address,size)
            if not sig or sum(sig[1])<10:continue
            hits=new.resolve(sig)
            if len(hits)==1 and old.resolve(sig)==[address]:
                table[address]=hits[0]
                lengths[hex(address)]=size
                break
        else:raise ValueError('unresolved beta reference '+hex(address))
    delta=0xe0 if updated else 0
    check(table[0x285408]==0x282658+delta and table[0x285426]==0x282676+delta and
          new.read(0x282676+delta,44)==old.read(0x285426,44) and
          new.read(0x282941+delta,9)==old.read(0x2856f1,9),'NPC acceptance branch changed')
    table[0x285447]=0x282697+delta
    table[0x2856f1]=0x282941+delta
    check(len(previous)==110 and len(set(table.values()))==len(table),'ambiguous beta map')
    (out/'compatibility.json').write_text(json.dumps(dict(catalog_changes=changes,
        code_bytes=lengths,sites={hex(k):hex(v) for k,v in table.items()}),indent=2))
    return {k:table[v] for k,v in previous.items()},table
