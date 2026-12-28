"""Conditional birth and stray generators. See docs/research/night/03 and 04."""
from math import floor
from sim.home.core.precision import uniform_root
import re
from sim.home.core.catalog import GROUPS, CHANGE, SLOTS, catalog, kind, voice_meta
from sim.home.core.randoms import ratio, clamp
from sim.home.core.state import add_cat, require
from .names import advance
from sim.home.household.conditions import write as write_disease


def probabilities(z):
    s = z["Stimulation"]
    return {"active": clamp(.2+.025*(s+z["InheritAbilityChance"])+z["Guarantees"]),
            "second": clamp(.02+.005*s+.01*z["InheritSecondAbilityChance"]),
            "passive": clamp(.05+.01*s+.025*z["InheritPassiveChance"]),
            "class_active": clamp(.01*s+.05*z["InheritAbilityFavorClass"]),
            "class_passive": clamp(.01*s+.05*z["InheritPassiveFavorClass"]),
            "disease": clamp(.15+.025*z["InheritDisorderChance"])}


def maternal(x, y, z):
    bias = (.01*z["Stimulation"]+.1*z["InheritStatFavorBest"])*((x > y)-(x < y))
    return ratio(1+.25*z["InheritStatFavorMom"]+max(bias, 0),
                 1+.25*z["InheritStatFavorDad"]+max(-bias, 0))


def base_stats(r):
    base = [5]*7
    for count, low, high in ((7, 4, 6), (1, 3, 7)):
        for _ in range(1000):
            row = base.copy()
            for sign in (1, -1):
                for _ in range(count):
                    row[r.pick(range(7))] += sign
            if min(row) >= low and max(row) <= high:
                base = row
                break
    return base


def skill_pool(s, name="Colorless", prefix="A/"):
    d = catalog()
    return [k[2:] for k in d["classes"].get((name, prefix), [])
            if k not in d["unlocks"] or k in s["unlocked"]]


def disposition(r):
    r.u()
    libido = .5*uniform_root(r.u(), .25)
    if r.coin():
        libido = 1-libido
    same, mixed, u = r.roll(.1), r.roll(.1), r.u()
    aggression = r.u()
    r.u()
    return dict(libido=libido, orientation=1-.1*u if same else u if mixed else .1*u,
                aggression=aggression, fertility=1+.25*(1-uniform_root(r.u(), .5)))


def initialize(ctx, room, parents=(), f=0.):
    r = ctx.r
    key = f"{r.word():016x}"
    row = base_stats(r)
    starter = r.pick(ctx.starters)
    sex = int(r.u() >= .5)
    if r.roll(.1):
        sex = 2
    parts, sound, pitch = appearance(r, sex, ctx.s["adventures"])
    attempts, special = advance(ctx.s, r, sex)
    ctx.assume("initialization")
    if attempts > 1 or special:
        ctx.log("name_roll", id=ctx.s["last_id"]+1, attempts=attempts, special=special)
    animal = add_cat(ctx.s, room=room, parents=parents, f=f, age=1 if parents else 2,
                     stats=row, active=[starter], sex=sex, birth_key=key, **disposition(r))
    animal.update(parts=parts, voice=sound, pitch=pitch)
    return animal


def appearance(r, sex, adventures):
    # 751770..751FED. Four legs and each left/right group share one initial ID.
    parts = {"texture": 1+r.pick(range(250)), "palette": 1+r.pick(range(49))}
    for _ in range(3):  # wrinkles, gray hair, claws
        r.pick(range(10))
    for group in (("body",), ("head",), ("tail",), ("legs1","legs2","legs3","legs4"),
                  ("ears1","ears2"), ("eyes1","eyes2"), ("eyebrows1","eyebrows2"), ("mouth",)):
        value = 1+r.pick(range(250))
        parts.update(dict.fromkeys(group, value))
    sound, pitch = voice(r, sex, adventures)
    return parts, sound, pitch


def base_name(k):
    return re.sub(r"\d+$", "", k)


def add_disease(c, r, pool):
    candidates = [k for k in pool if k not in c["diseases"]]
    if candidates:
        k = r.pick(candidates)
        if "reason" not in write_disease(c,k,replace_rng=r):
            return k
    return None


def source_ratio(m,d,z,slot,favor_class):
    active = slot == "active"
    t = "Ability" if active else "Passive"
    x,y = [1+.5*z["Inherit"+t+"Favor"+k] for k in ("Mom","Dad")]
    if favor_class:
        prefix = "A/" if active else "P/"
        classed = catalog()["classed"]
        a,b = (any(prefix+(base_name(k) if active else k) in classed
                   for k in parent[slot]) for parent in (m,d))
        if a != b:
            x,y = x*int(a),y*int(b)
    return ratio(x,y)


def passive_pool(parent):
    return [k for k in parent["passive"] if k != "SKILLSHARE"]


def shared_passive(parent):
    if "SKILLSHARE" in parent["passive"] and parent["levels"].get("SKILLSHARE")==2:
        pool = passive_pool(parent)
        return pool[0] if pool else None


def extra_disorder(n,z,f):
    return 0 if n==2 or z["NoDefectRoll"] else .02+.4*clamp(f-.2)


def inherit_traits(r, c, m, d, z):
    p = probabilities(z)
    origins = {}

    def choose(slot):
        favor = r.roll(p["class_"+slot])
        return m if r.roll(source_ratio(m,d,z,slot,favor)) else d

    def transmit_passive(parent, gift=None):
        pool = passive_pool(parent)
        if pool:
            k = gift or r.pick(pool)
            c["passive"] = [k]
            c["levels"] = {k: 1}
            origins["passive"] = [k, parent["id"], "share" if gift else "roll"]

    for parent in (m,d):
        if gift := shared_passive(parent):
            transmit_passive(parent,gift)
    for slot in ("active", "second"):
        if r.roll(p[slot]):
            if slot == "active":
                c["active"].clear()
            parent = choose("active")
            if parent["active"]:
                k = base_name(r.pick(parent["active"]))
                if k not in map(base_name, c["active"]):
                    c["active"].append(k)
                    origins[slot] = [k, parent["id"]]
    if r.roll(p["passive"]):
        transmit_passive(choose("passive"))
    n = 0
    for parent in (m, d):
        if r.roll(p["disease"]) and parent["diseases"]:
            k = r.pick(parent["diseases"])
            if "reason" not in write_disease(c,k,replace_rng=r):
                origins["disease"+str(n)] = [k, parent["id"]]
                n += 1
    p["extra_disease"] = extra_disorder(n,z,c["f"])
    if r.roll(p["extra_disease"]):
        origins["extra_disease"] = add_disease(c, r, catalog()["diseases"]["birth_defects"])
    return origins, p


def part_kind(slot, value):
    rec = catalog()["parts"].get(kind(slot), {}).get(value)
    return 0 if rec is None else -1 if "birth_defect" in rec["tags"] else 1


def change_part(r, c, defect=False, paired=True, broad=False):
    def protected(slot):
        t = part_kind(slot, c["parts"].get(slot))
        return t < 0 if defect else t != 0

    groups = CHANGE if paired else [(slot,) for group in CHANGE for slot in group]
    for group in r.shuffle([g for g in groups if not any(map(protected, g))]):
        table = catalog()["parts"][kind(group[0])]
        pool = list(table)
        for j in range(len(pool)):
            k = r.pick(range(j, len(pool))) if j+1 < len(pool) else j
            pool[j], pool[k] = pool[k], pool[j]
            idx = pool[j]
            tags = table[idx]["tags"]
            if ("birth_defect" in tags) != defect or not (defect or broad or "common" in tags):
                continue
            for name in group:
                c["parts"][name] = idx
            return [list(group), idx]
    return None


def voice(r, sex, adventures):
    flags = voice_meta()
    block = (0 if r.roll(.1*adventures) else 1) | (0 if r.roll(.1*(adventures-4)) else 2)
    block |= (0 if sex == 0 else 4) | (0 if sex == 1 else 8)
    keys = tuple(flags)
    while True:
        name = r.pick(keys)
        if not flags[name] & block:
            break
    high = r.roll(.5)
    r.u()
    pitch = 1-.5*(1-uniform_root(r.u(), .5))
    return name, 1/pitch if high else pitch


def piece_bias(f,z):
    return {0: 0, 1: .01*z["Stimulation"]+.1*z["InheritPieceFavorMutation"],
            -1: 2*f-.01*z["Stimulation"]}


def piece_maternal(slot,left,right,bias):
    x, y = bias[part_kind(slot,left)], bias[part_kind(slot,right)]
    return (1+max(x,0)+max(-y,0))/(2+abs(x)+abs(y))


def inherit_parts(ctx, c, m, d, z):
    r, f = ctx.r, c["f"]
    extra = r.roll(1.5*f) and f >= .05
    skip = r.pick(range(11)) if r.roll(.2) else -1
    bias = piece_bias(f,z)
    for j, group in enumerate(GROUPS):
        if j == skip:
            continue
        for name in group:
            left, right = m["parts"].get(name, 0), d["parts"].get(name, 0)
            p = piece_maternal(name,left,right,bias)
            c["parts"][name] = left if r.roll(p) else right
    for group in GROUPS:
        if len(group) == 2:
            v = c["parts"][group[int(r.roll(.5))]]
            for slot in group:
                c["parts"][slot] = v
    if r.roll(.98):
        c["pitch"] = (m if r.roll(.5) else d)["pitch"]
    if r.roll(.75):
        source = m if r.roll(.5) else d
        flags = voice_meta().get(source["voice"], 0)
        if flags & 4 and c["sex"] != 0:
            source = m
        if flags & 8 and c["sex"] != 1:
            source = d
        c["voice"] = source["voice"]
    else:
        c["voice"], c["pitch"] = voice(r, c["sex"], ctx.s["adventures"])
        ctx.assume("voice_pool")
    changes = []
    if extra:
        for _ in range(1+int(f > .9)):
            changes.append(change_part(r, c, defect=True, paired=f <= .9))
    return {"skipped_group": skip, "defects": changes, "extra_trigger": extra}


def parent_roles(first,second):
    return (second,first) if first["sex"]==0 else (first,second)


def birth(ctx, first, second, z):
    m,d = parent_roles(first,second)
    ids = [first["id"], second["id"]]
    c = initialize(ctx, m["room"], ids, ctx.phi(*ids))
    odds = [maternal(x, y, z) for x, y in zip(m["stats"], d["stats"])]
    c["stats"] = [(m if ctx.r.roll(p) else d)["stats"][j] for j, p in enumerate(odds)]
    origin, rates = inherit_traits(ctx.r, c, m, d, z)
    parts = inherit_parts(ctx, c, m, d, z)
    ctx.log("birth", id=c["id"], room=c["room"], parents=ids, mother=m["id"], f=c["f"],
            stats=c["stats"][:], maternal=odds, rates=rates, sources=origin, **parts)
    return c


def visitor_pool(s, c, job, prefix):
    # C7BB0 -> D87F0 excludes existing active families. D8A10 tests exact passive IDs.
    pool = skill_pool(s, job, prefix)
    if prefix == "A/":
        used = {base_name(i) for i in c["active"]}
        return [i for i in pool if base_name(i) not in used]
    return [i for i in pool if i not in c["passive"]]


def visitor(ctx, z, template=None):
    c = initialize(ctx, "Floor1_Large")
    return visitor_traits(ctx, c, z, template)


def visitor_traits(ctx, c, z, template=None):
    r, s, data = ctx.r, ctx.s, catalog()
    c["stray"] = True
    require(template is None or type(template) is str and template in data["visitors"],"未知特殊来猫模板")
    if template is None and r.roll(z["SpecialStrayChance"]):
        template = r.pick(list(data["visitors"]))
    if template:
        row = data["visitors"][template]
        c.update(template=template,parts=row["parts"].copy(),voice=row["voice"],pitch=row["pitch"])
        c["blocked"] = row.get("no_breed") == "true"
        if row["gender"] != "any":
            c["sex"] = c["pref"] = {"male":0,"female":1,"neutral":2}[row["gender"]]
        ctx.assume("visitor_template")
    a = z["Appeal"]
    j = floor(.05*a+(1+.05*a)*r.u())
    active, passive = r.roll(.01*a), r.roll(.005*a)
    g = z["GayStrayChance"]
    gate = r.roll(g)
    def bonus(t, weight):
        return gate and t >= 0 and r.roll(1-1/(1+(1+t)*weight*g))
    extra_a, extra_p = bonus(.01*a, .15), bonus(.005*a, .075)
    for _ in range(max(0, j)):
        slot = r.pick(range(7))
        c["stats"][slot] = min(7, c["stats"][slot]+1)
    from sim.home.campaign.collars import pool as class_pool
    jobs = class_pool(s["classes"])
    for key, ok, prefix in (("active", active, "A/"), ("passive", passive, "P/")):
        if ok and jobs:
            name = r.pick(jobs)
            pool = visitor_pool(s, c, "Colorless" if key == "passive" and r.roll(.5) else name, prefix)
            if pool:
                c[key] = [r.pick(pool)]
    if r.roll(z["StrayDisorderChance"]):
        pool = "all_disorders" if r.roll(.5) else "birth_defects"
        add_disease(c, r, data["diseases"][pool])
    if (extra_a or extra_p) and ctx.donors:
        first = r.pick(ctx.donors)
        pref = first["pref"]
        second = r.pick([d for d in ctx.donors if d["pref"] == pref])
        changed = c["pref"] not in (2, pref)
        if changed:
            c["sex"] = c["pref"] = pref
            advance(s, r, pref, rename=True)
            # AFE8B uses R12 (first donor), not R15 (newcomer).
            first["voice"], first["pitch"] = voice(r, pref, s["adventures"])
        low = .5 if r.roll(.1) else .9
        c["orientation"] = low+(1-low)*ctx.auxiliary()
        for key, ok, donor, prefix in (("active", extra_a, first, "A/"),
                                       ("passive", extra_p, second, "P/")):
            pool = visitor_pool(s, c, donor.get("job", "Colorless"), prefix)
            if ok and pool:
                name = r.pick(pool)
                if name not in c[key] and len(c[key]) < (4 if key == "active" else 2):
                    c[key].append(name)
        ctx.log("donor", id=c["id"], orientation=c["orientation"], auxiliary_index=s["rng_aux"]["draws"],
                ids=[first["id"], second["id"]], changed=changed,
                active=extra_a, passive=extra_p, low=low)
    c["levels"] = {name:1 for name in c["passive"]}
    ctx.assume("visitor_generation")
    ctx.log("visitor", id=c["id"], template=template, points=j, appeal=a, stats=c["stats"][:])
    return c
