"""Generate pureF observation tables from the same local game data as the simulator."""
from collections import defaultdict
from pathlib import Path
from rooms.generators.furniture import catalog, load_shapes
from sim.home.core.catalog import fields
from sim.home.furniture.space import FIELDS, fixed_effect


def generate(work: Path):
    rows = defaultdict(dict)
    for field in fields("furniture_effects.gon"):
        item, key = field.path
        rows[item][key] = field.value
    old = catalog()
    shapes = load_shapes()
    definitions, extras = [], []
    for name, cells in sorted(shapes.items()):
        row = rows[name]
        if name not in old:
            if row.get("special") != "true" or row.get("removed") == "true":
                continue
            # Geometry only. An unfamiliar effect is never treated as mobile.
            shape = "".join(chr(x+65)+chr(y+65)+str(t) for x,y,t in cells if t in (1,2,3))
            assert not any(float(row.get(k,0)) for k in ("Comfort","Stimulation","Health","Appeal","Evolution","FightRisk","BreedSuppression"))
            extras.append('{"%s",{"%s",{},false,false,"%s"}},' % (name,name,shape))
        body = [(x,y,t) for x,y,t in cells if t in (1,2,4,5)]
        feet = [(x,y) for x,y,t in cells if t == 3]
        if not body:
            raise ValueError(name)
        left, bottom = min(x for x,y,t in body), min(y for x,y,t in body)
        effect_keys = row.keys()-{"name","desc","special","can_be_rare","removed","set"}
        fixed = fixed_effect(name, row.get("special") == "true", effect_keys)
        packed = [len(body)]
        for x,y,t in body:
            packed.extend((x-left,y-bottom,t))
        packed.append(len(feet))
        for x,y in feet:
            packed.extend((x-left,y-bottom))
        # The solver sees separate stock for each quality, with identical geometry.
        for factor in (1, 2) if row.get("can_be_rare") != "false" else (1,):
            key = name if factor == 1 else name + "#rare"
            values = [factor * float(row.get(k, 0)) for k in FIELDS]
            line = " ".join(map(str, [key, int(fixed), *values, *packed]))
            definitions.append('{"%s",{%d,%d,"%s"}},' % (key, left, bottom, line))
    (work/"pf_catalog.generated.inl").write_text("\n".join(definitions),encoding="utf8")
    (work/"pf_fixed.generated.inl").write_text("\n".join(extras),encoding="utf8")
