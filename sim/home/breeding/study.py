"""Joint targets for one hypothetical birth. No pairing, litter count or culling."""
from collections import Counter
from copy import deepcopy
from math import prod, sqrt

from sim.home.core.catalog import GROUPS, SLOTS
from sim.home.genetics.inheritance import base_name, birth, part_kind, piece_bias, piece_maternal
from sim.home.core.randoms import Stream, clamp, initial
from sim.home.core.state import require


def parameters(spec):
    defaults = dict(samples=1024, seed=42, parts={}, active=[], passive=[], diseases=[],
                    min_sevens=0, no_defects=False, no_diseases=False, inherited_only=False)
    require(isinstance(spec,dict) and spec.keys() <= defaults.keys(), "联合实验参数无效或存在未知字段")
    q = defaults | spec
    require(type(q["samples"]) is int and 1 <= q["samples"] <= 8192, "每次抽样须为 1–8192 只")
    require(type(q["seed"]) is int, "起始种子须为整数")
    require(type(q["min_sevens"]) is int and 0 <= q["min_sevens"] <= 7, "七点属性数须为 0–7")
    for k in ("no_defects","no_diseases","inherited_only"):
        require(type(q[k]) is bool, k+" 须为布尔值")
    require(isinstance(q["parts"],dict) and all(
        k in SLOTS and type(v) is int and part_kind(k,v) for k,v in q["parts"].items()),
        "parts 请按部位填写目录内的变异或缺陷编号")
    for slot in ("active","passive","diseases"):
        names = q[slot]
        require(isinstance(names,list) and all(type(k) is str and k and k.upper()==k for k in names),
                slot+" 须为大写名称数组")
    q["active"] = list(dict.fromkeys(map(base_name,q["active"])))
    return q


def parts_before_extra(a,b,z,f,targets):
    """Joint probability after mirroring. A single skipped group affects all targets."""
    bias = piece_bias(f,z)
    rows = []
    for group in GROUPS:
        wanted = {targets[k] for k in group if k in targets}
        if not wanted:
            continue
        chance = 0.
        if len(wanted)==1:
            value = next(iter(wanted))
            for k in group:
                x,y = a["parts"].get(k,0), b["parts"].get(k,0)
                p = piece_maternal(k,x,y,bias)
                chance += (p*(x==value)+(1-p)*(y==value))/len(group)
        rows.append(dict(slots=list(group), given_not_skipped=chance))
    joint = (1-.2*len(rows)/len(GROUPS))*prod(row["given_not_skipped"] for row in rows)
    return dict(groups=rows,joint=joint,extra_trigger=clamp(1.5*f) if f>=.05 else 0.)


def matches(c,sources,q):
    if c["stats"].count(7)<q["min_sevens"] or (q["no_diseases"] and c["diseases"]):
        return False
    if any(c["parts"][k]!=v for k,v in q["parts"].items()):
        return False
    if q["no_defects"] and any(part_kind(k,v)<0 for k,v in c["parts"].items()):
        return False
    for slot,keys in (("active",("active","second")),("passive",("passive",)),
                      ("diseases",("disease0","disease1"))):
        if not q[slot]:
            continue
        names = ([sources[k][0] for k in keys if k in sources] if q["inherited_only"]
                 else c[slot])
        if slot=="active":
            names = list(map(base_name,names))
        if not all(k in names for k in q[slot]):
            return False
    return True


def wilson(hits,n):
    p,z = hits/n,1.959963984540054
    center = p+z*z/(2*n)
    delta = z*sqrt((p*(1-p)+z*z/(4*n))/n)
    scale = 1+z*z/n
    return [0. if not hits else (center-delta)/scale, 1. if hits==n else (center+delta)/scale]


def experiment(s,a,b,z,f,spec):
    from .pairing import role_order
    from sim.home.core.engine import Context
    q = parameters(spec)
    a,b = sorted((a,b),key=lambda c:c["id"])
    prior = parts_before_extra(a,b,z,f,q["parts"])
    work = deepcopy(s)
    ctx = Context(work,False)
    history = work.get("name_history",[])
    hits, histogram = 0,Counter()
    for i in range(q["samples"]):
        # Start at the role coin for each sample. Restore every write made by birth.
        ctx.r = Stream(initial(q["seed"]+i))
        work["name_history"] = history.copy()
        child = birth(ctx,*role_order(ctx.r,a,b),z)
        hits += int(matches(child,ctx.events[-1]["sources"],q))
        mutations = sum(any(part_kind(k,child["parts"][k])==1 for k in group) for group in GROUPS)
        histogram[mutations] += 1
        ctx.events.clear()
        work["cats"].pop()
        del work["pedigree"][str(child["id"])]
        work["last_id"] -= 1
    return dict(parameters=q, parts_before_extra=prior, hits=hits, rate=hits/q["samples"],
                wilson95=wilson(hits,q["samples"]),
                mutation_groups=[histogram[i] for i in range(len(GROUPS))],
                conditional_on="one hypothetical birth before culling")
