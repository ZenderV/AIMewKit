"""Directed mate lottery, whole-house culling and relationship changes."""
from copy import deepcopy
from math import sin, cos, pi, sqrt, prod
from sim.home.genetics.inheritance import birth, parent_roles, probabilities
from sim.home.core.randoms import clamp
from sim.home.core.state import residents, stats, young, effects, kinship, require
from .retention import distribution, population, quota


def weight(i, j, f, prevent):
    if i["id"] == j["id"] or young(j) or i["blocked"] or j["blocked"]:
        return 0.
    theta = pi*i["orientation"]/2
    x, y = i["pref"], j["pref"]
    direction = 1 if 2 in (x, y) else sin(theta) if x == y else cos(theta)
    love = 1 if i["lover"] == -1 else 1+i["bond"]*(1 if i["lover"] == j["id"] else -1)
    factor = clamp(1-prevent*clamp((f-.03)*10.526315789473685))
    return .15*max(0, stats(j)[5])*i["libido"]*direction*love*factor


def eligible(a, b, z):
    return not z["PreventKittens"] and bool(a["sex"] != b["sex"] or a["sex"] == 2 or z["AllowGayKittens"])


def bond(a, b, rival=False, jealousy=False):
    k, v = ("rival", "hostility") if rival else ("lover", "bond")
    if jealousy:
        if a[k] == b["id"]:
            a[v] = 1-.75*(1-a[v])
        else:
            a[k], a[v] = b["id"], .5
    elif a[k] == -1 or a[v] <= .05:
        a[k], a[v] = b["id"], .25
    elif a[k] == b["id"]:
        a[v] = 1-.9*(1-a[v])
    else:
        a[v] *= .9


def pair_report(s, first, second, *, study=None):
    group = {c["id"]: c for c in residents(s)}
    require(first != second and first in group and second in group, "请选择两只不同的在家猫")
    a, b = group[first], group[second]
    require(a["room"] == b["room"], "两只猫须在同一房间")
    z, _ = effects(s, a["room"])
    phi = kinship(s)
    f = phi(first, second)
    scale = sqrt(max(0, z["k"]))
    w, p, share = [], [], []
    for x, y in ((a, b), (b, a)):
        weights = {c["id"]: weight(x, c, phi(x["id"], c["id"]), z["PreventIncest"])
                   for c in residents(s, a["room"]) if c != x}
        v, total = weights[y["id"]], sum(weights.values())
        w.append(v)
        p.append(clamp(v*scale) if s["day"] else 1.)
        share.append(v/total if total and not z["BreedSuppression"] else 0.)
    q = a["fertility"]*b["fertility"]
    litters = [1-clamp(q), clamp(q)-clamp(q-1), clamp(q-1)]
    if not s["day"]:
        litters = [0, 1, 0]
    elif not eligible(a, b, z):
        litters = [1, 0, 0]
    from sim.home.genetics.transmission import outcomes
    roles = [parent_roles(*ordered_pair(a,b,swap)) for swap in (False,True)]
    detail = outcomes(s,roles,z,f)
    report = dict(ids=[first, second], f=f, weights=w, acceptance=p, selection=share, comfort=z["k"],
                success_first=[x*prod(p) for x in share], litter=litters, perfect=detail["perfect"], offspring=detail,
                expected_litter=litters[1]+2*litters[2], inheritance=probabilities(z),
                conditional_on="all candidates available, not a whole-night forecast")
    if study is not None:
        from .study import experiment
        report["study"] = experiment(s,a,b,z,f,study)
    return report


def pair(ctx):
    r, s = ctx.r, ctx.s
    paired, failed, matches = set(), [], []
    rooms = {k: r.shuffle(residents(s, k)) for k in ctx.z}
    for k, order in rooms.items():
        z = ctx.z[k]
        if z["BreedSuppression"]:
            ctx.log("suppressed", room=k)
            continue
        scale = sqrt(max(0, z["k"]))
        weights = {}
        def w(i, j):
            key = i["id"], j["id"]
            if key not in weights:
                weights[key] = weight(i, j, ctx.phi(*key), z["PreventIncest"])
            return weights[key]
        for i in order:
            if i["id"] in paired:
                continue
            pool = [(j, w(i, j)) for j in order if j["id"] not in paired]
            target = r.weighted(pool)
            total = sum(v for _, v in pool)
            if not target or target == i or total <= 0:
                ctx.log("no_target", id=i["id"], room=k, total=total)
                continue
            a, b = w(i, target), w(target, i)
            x, y = clamp(a*scale), clamp(b*scale)
            first = r.roll(x) or s["day"] == 0
            passed = first and (r.roll(y) or s["day"] == 0)
            ids = [i["id"], target["id"]]
            ctx.log("pair", room=k, ids=ids, selection=a/total, weights=[a, b],
                    acceptance=[x, y], first=first, accepted=passed, f=ctx.phi(*ids))
            if passed:
                paired.update(ids)
                matches.append((i, target))
            elif first and not young(i) and not young(target):
                failed.append((i, target))
    return matches, failed, paired


def role_order(r, a, b):
    return ordered_pair(a,b,r.coin())


def ordered_pair(a,b,swap):
    if swap:
        a, b = b, a
    if a["sex"] == 1:
        a, b = b, a
    if b["sex"] == 0:
        a, b = b, a
    return a, b


def breed(ctx):
    r, s = ctx.r, ctx.s
    # 1F32D9 snapshots the whole container before the alive/room checks.
    roster = population(s)
    if roster["override"] is None:
        ctx.assume("census")
    ctx.phase("pairing")
    matches, failed, paired = pair(ctx)
    ctx.phase("litters")
    events, brood = [], []
    for first, second in matches:
        a, b = role_order(r, first, second)
        z = ctx.z[a["room"]]
        q = a["fertility"]*b["fertility"]
        raw = int(r.roll(q))+int(q > 1 and r.roll(q-1))
        count = 1 if s["day"] == 0 else raw if eligible(a, b, z) else 0
        ctx.log("litter", room=a["room"], ids=[a["id"], b["id"]], q=q, rolled=raw, count=count)
        children = [birth(ctx, a, b, z) for _ in range(count)]
        brood.extend(children)
        # 1F4329 reloads both original handles before the second role roll.
        events.append((first, second, children))
    ctx.phase("quota")
    s["census"] = None
    n = len(brood)
    exempt = {c["id"] for c in brood if ctx.z[c["room"]]["RemoveKittenLimit"]}
    odds = distribution(s["house"], roster, n, len(exempt))
    keep = odds["quota"]
    order = [c["id"] for c in brood]
    if odds["excess"]:
        r.shuffle(order)
    protected = set(order[:keep])
    rejected = set(order)-protected-exempt
    for c in brood:
        ctx.log("candidate", id=c["id"], protected=c["id"] in protected, exempt=c["id"] in exempt,
                kept=c["id"] not in rejected, cat=deepcopy(c))
    s["cats"] = [c for c in s["cats"] if c["id"] not in rejected]
    ctx.log("quota", **odds, residents=roster["total"], exempt_protected=len(protected & exempt),
            order=order, kept=n-len(rejected), discarded=sorted(rejected))
    ctx.phase("relations")
    zero = [a["id"] for a, _, children in events if not children]
    if zero:
        ctx.assume("event_flags")
        r.shuffle(zero)
    for a, b, children in events:
        if children and all(c["id"] in rejected for c in children):
            continue
        for x, y in ((a, b), (b, a)):
            bond(x, y)
            for other in residents(s):
                if other["id"] not in (a["id"], b["id"]) and other["lover"] == x["id"]:
                    bond(other, y, rival=True, jealousy=True)
        # 1F43D3 and 1F49A3 draw even on ordinary retained litters.
        a, b = role_order(r, a, b)
        if a["sex"] == b["sex"] != 2:
            ctx.donors.extend([a, b])
        mode = s.get("interstitials", "off")
        pg = mode == "on" or mode == "shuffle" and r.roll(.5)
        rare = not pg and r.roll(.1)
        ctx.log("bond", ids=[a["id"], b["id"]], values=[a["bond"], b["bond"]], pg=pg, rare=rare)
    for a, b in failed:
        if not paired.intersection((a["id"], b["id"])):
            v = weight(b, a, ctx.phi(a["id"], b["id"]), 0)
            if v < .05:
                if s.get("interstitials") == "shuffle":
                    r.roll(.5)
                if a["sex"] == 2 or a["sex"] == b["sex"]:
                    r.roll(.5)
            ctx.log("rejection", ids=[a["id"], b["id"]], raw_reverse=v, below_threshold=v < .05)
