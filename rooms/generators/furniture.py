"""Read furniture metadata and room geometry for the local C++ build."""
import csv
import re
import struct
from sim.home.core.catalog import DATA
KEYS = 'Comfort Stimulation Health Evolution Appeal FoodStorage BreedSuppression FightRisk FightBonusRewards'.split()

def catalog():
    with (DATA / 'text/combined.csv').open(encoding='utf-8-sig', newline='') as f:
        zh = {r[0]: r[-1].replace('\u200b', '').replace(' ·', '·') for r in csv.reader(f) if r}
    raw = (DATA / 'furniture_effects.gon').read_text(encoding='utf-8-sig')
    raw = re.sub(r'//[^\n]*|/\*[\s\S]*?\*/', '', raw)
    items = {}
    for key, body in re.findall(r'^(\w+)\s*\{([^{}]*)\}', raw, re.M):
        if re.search(r'\bremoved\s+true', body):
            continue
        if key.startswith('special_') and key not in {
            'special_foodbox', 'special_appealidol', 'special_comfortidol', 'special_evolutionidol',
            'special_fightidol', 'special_healthidol', 'special_stimulationidol', 'special_suppressoridol'
        }:
            continue
        fields = {k: int(v) for k, v in re.findall(r'^\s*(\w+)\s+(-?\d+)\s*$', body, re.M) if k != 'set'}
        assert fields and fields.keys() <= set(KEYS), key
        name = zh['FURNITURE_NAME_' + key.upper()]
        items[key] = [name, [fields.get(k, 0) for k in KEYS], 'can_be_rare false' not in body]
    assert len(items) == 633
    return items


def load_shapes():
    data = (DATA / 'furniture_info.data').read_bytes()
    version, size = struct.unpack_from('<II', data)
    assert (version, size) == (1, 647)
    offset = 8
    result = {}
    for _ in range(size):
        n, = struct.unpack_from('<Q', data, offset)
        offset += 8
        name = data[offset:offset+n].decode()
        offset += n
        _, grid = struct.unpack_from('<I576s', data, offset)
        offset += 580
        assert name not in result and max(grid) <= 5
        result[name] = [(i % 24, i // 24, t) for i, t in enumerate(grid) if t]
    assert len(data) == offset
    return result


def grids():
    text = (DATA / 'house.gon').read_text('utf-8-sig')
    for key in ['SmallAttic', 'LargeAttic']:
        src = text.split(key + ' {', 1)[1].split('built_in_collision [',1)[1].split('reverb',1)[0]
        lines = [list(map(int, row.split())) for row in re.findall(r'\[([\d ]+)\]', src)]
        yield {(i,j): n for j,line in enumerate(reversed(lines)) for i,n in enumerate(line)}
    # Default room with the surface border. Proposed placements use only the floor.
    yield {(x,y): 2 if x in (0,17) or y in (0,8) else 0 for x in range(18) for y in range(9)}
