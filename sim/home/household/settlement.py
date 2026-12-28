"""Night stages surrounding mating. Assumption keys are returned with every run."""
from collections import Counter
from datetime import date, timedelta
from math import floor, log, tanh
from .equipment import loadout
from sim.home.core.state import residents, young, stats, upgrade, require
from sim.home.core.catalog import catalog
from sim.home.breeding.pairing import bond, weight
from sim.home.genetics.inheritance import change_part
from .conditions import cure as cure_disease, hygiene, rates
from .morning import deposit, invitations, place_residents
from sim.home.campaign.shops import refresh
from sim.home.core.randoms import clamp
from sim.home.furniture.furnishings import rare_ids
from .feeding import feed, house_list
from sim.home.campaign.quests import steven_credit


def forecast(ctx):
    """1F9B81 precedes 1F2350. Weather uses the old day, before increment."""
    s, r = ctx.s, ctx.r
    z = ctx.total()
    boss = s["boss_days"]
    if boss is not None:
        ctx.phase("boss")
        ctx.assume("boss")
        if z["FastHouseBossCountdown"]:
            remaining = 0
        else:
            remaining = boss-1
        s["boss_days"] = remaining if remaining >= 0 else None
        ctx.log("boss", remaining=s["boss_days"])
    enabled = s["options"]["weather"]
    if not enabled and not s.get("morning_prefix"):
        return
    ctx.phase("morning_prefix")
    ctx.assume("weather" if enabled else "morning_prefix")
    start = r.draws
    old = s["weather"]
    offset = None
    if s["boss_days"] == 0 or r.u() < .5:
        result = "None"
    elif old != "None":
        result = old
    else:
        offset = r.pick(range(-7, 8))
        month = calendar(s["day"]+offset)["month"]
        table = catalog()["weather"][month-1]
        result = "None"
        for _ in range(1+int(z["HouseWeatherChance"])):
            result = r.weighted(table.items())
            if result != "None":
                break
    if enabled:
        s["weather"] = result
    ctx.log("weather" if enabled else "morning_prefix", previous=old, value=result,
            applied=enabled, offset=offset, count=r.draws-start)


def provision(ctx):
    ctx.phase("removal")
    s, r = ctx.s, ctx.r
    for key, z in ctx.z.items():
        n = int(z["RemoveCatsEachDay"])
        if n > 0:
            ctx.assume("removal_candidates")
            pool = [c for c in house_list(s) if c["room"] == key]
            for c in r.shuffle(pool)[:n]:
                body = c in s["graveyard"]
                s["graveyard" if body else "cats"].remove(c)
                ctx.log("removed", id=c["id"], room=key, body=body)
                steven_credit(ctx,c["id"],"furniture")
    ctx.refresh()
    feed(ctx)
    ctx.refresh()
    ctx.phase("waste")
    for c in residents(s):
        k = c["room"]
        if not ctx.z[k]["PreventPoop"] and r.roll(.1):
            ctx.waste[k] += 1
            ctx.log("waste", id=c["id"], room=k)


def luck(r, value):
    delta = .1*(value-5)
    k = floor(abs(delta))
    u1 = r.u()
    b = r.roll(abs(delta)-k)
    v = max(b*u1, r.u()**(1/(1+k)))
    u = v if delta >= 0 else 1-v
    if u in (0, 1):
        return float("-inf") if not u else float("inf")
    return 1.698116359475543*log(u/(1-u))


def damage(own, enemy, defense):
    x = enemy-defense-3*(own > enemy)
    return int(x > 0)+int(x > 5)


def fight_weight(i, j):
    rho = 0 if i["rival"] == -1 else 1 if i["rival"] == j["id"] else -1
    return (i["aggression"]+rho*i["hostility"]+.25*i["hungry"])*(1-(8/3)*weight(i, j, 0, 0))


# Injury IDs and the fight reward draw both order CHA before SPD.
FIGHT_STATS = (0, 1, 2, 3, 5, 4, 6)


def scar_part(r, part):
    if part == "limbs":
        part = "legs" if r.roll(.5) else "arms"
    if part in ("legs", "arms"):
        index = (1 if part == "legs" else 3) + int(not r.roll(.5))
        return f"legs{index}"
    return part


def injure(ctx, cat):
    gear = loadout(cat)
    if gear["immune"]:
        ctx.log("immune", id=cat["id"])
        return
    slot = ctx.r.pick(range(7))
    if gear["force"]:
        name = ctx.r.pick(gear["force"])
        slot = next(i for i, item in enumerate(catalog()["injuries"]) if item["key"] == name)
    if catalog()["injuries"][slot]["key"] in gear["prevent"]:
        ctx.log("immune", id=cat["id"], slot=slot)
        return
    cat["injuries"][slot] += 1
    scars = {}
    for part, (lo, hi) in catalog()["injuries"][slot]["scars"].items():
        part = scar_part(ctx.r, part)
        scars[part] = ctx.r.pick(range(lo, hi+1))
    cat.setdefault("scars", {}).update(scars)
    ctx.log("injury", id=cat["id"], slot=slot, count=cat["injuries"][slot], scars=scars)


def resolve_fight(ctx, a, b, z):
    r = ctx.r
    bond(a, b, rival=True)
    bond(b, a, rival=True)
    attrs = [stats(a), stats(b)]
    attacks = [v[0]+luck(r, v[6])+z["FightRisk"] for v in attrs]
    defenses = [v[2]+luck(r, v[6]) for v in attrs]
    levels = [damage(attacks[i], attacks[1-i], defenses[i]) for i in range(2)]
    winner, reward = None, 0
    if levels[0] != levels[1]:
        winner = a if levels[0] < levels[1] else b
        reward = int(1+z["FightBonusRewards"])
        stat = r.pick(FIGHT_STATS)
        winner["bonus"][stat] += reward
    ctx.log("fight", room=a["room"], ids=[a["id"], b["id"]], levels=levels,
            winner=winner["id"] if winner else None, reward=reward, stat=stat if winner else None)
    for cat, severity in zip((a, b), levels):
        if severity == 2:
            ctx.death(cat, "fight")
        elif severity:
            injure(ctx, cat)
    ctx.auxiliary()  # 1F64F1, tie display consumes TLS+198 even with a winner
    if winner and 2 in levels:
        return (b if winner is a else a), winner


def conflicts(ctx):
    ctx.phase("conflicts")
    r = ctx.r
    ctx.assume("fight_order")
    groups = {key:r.shuffle([c for c in residents(ctx.s, key) if not young(c)]) for key in ctx.z}
    fights = []
    for key, order in groups.items():
        z = ctx.z[key]
        occupied = set()
        for a in order:
            if a["id"] in occupied:
                continue
            candidates = [(c, 0. if c is a or c["id"] in occupied else fight_weight(a, c))
                          for c in order]
            b = r.weighted(candidates)
            if b is None:
                ctx.assume("fight_fallback")
                b = r.pick(order)
            if b is a or b["id"] in occupied:
                continue
            risk = 1-z["k"]
            if a["rival"] == b["id"]:
                risk = max(-.25, risk)
            p = clamp(.15*(fight_weight(a, b)+risk))
            success = r.roll(p)
            ctx.log("fight_check", ids=[a["id"], b["id"]], p=p, triggered=success, room=key)
            if success:
                occupied.update((a["id"], b["id"]))
                fights.append((a, b, z))
    casualties = [resolve_fight(ctx, a, b, z) for a, b, z in fights]
    for pair in filter(None, casualties):
        victim, survivor = pair
        for c in residents(ctx.s):
            if c is not survivor and c["lover"] == victim["id"]:
                bond(c, survivor, rival=True, jealousy=True)
                ctx.log("revenge", id=c["id"], victim=victim["id"], rival=survivor["id"])
    ctx.refresh()


def health(ctx, c, z):
    r = ctx.r
    p, cure, disease = rates(z)
    counts = c["injuries"]
    if sum(counts) and r.roll(p):
        # D4F21..D4F2B selects the first cumulative count >= a zero-based integer.
        total = sum(counts[:len(catalog()["injuries"])])
        if not total:
            ctx.assume("injury")
            return
        left = r.pick(range(total)) if total > 1 else 0
        for idx, count in enumerate(counts):
            left -= count
            if count and left <= 0:
                break
        c["injuries"][idx] -= 1
        cleared = [scar_part(r, part) for part in catalog()["injuries"][idx]["scars"]]
        for part in cleared:
            c.get("scars", {}).pop(part, None)
        ctx.log("heal", id=c["id"], slot=idx, p=p, cleared=cleared)
    elif c["diseases"] and r.roll(cure):
        v,slot = cure_disease(c,r)
        ctx.log("cure", id=c["id"], disease=v, slot=slot, p=cure)
    elif r.roll(disease):
        result = hygiene(c,r)
        if "unequipped" in result or "protected" in result:
            ctx.assume("disease_gear")
        ctx.log("ill_rejected" if "reason" in result else "ill", id=c["id"], p=disease, **result)


def aging_rates(h):
    if h is None:
        return 18., .11, .16499999999999998
    t = 20+15*tanh((18+.5*h-20)/15)
    y = .05*tanh(-.1*h)
    x = y+max(0., y)
    return t, clamp(.11+x), clamp(.16499999999999998+x)


def aftercare(ctx):
    r, s = ctx.r, ctx.s
    # 1F6B82 shuffles the full list before 1F6BC6 filters the dead.
    cats = r.shuffle(sorted(house_list(s), key=lambda c:c["id"]))
    dead = {id(c) for c in s["graveyard"]}
    groups = {k:r.shuffle([c for c in cats if c["room"] == k and id(c) not in dead]) for k in ctx.z}
    for key, z in ctx.z.items():
        if not groups[key]:
            continue
        ctx.phase("environment")
        for c in groups[key]:
            e = z["Evolution"]
            if r.roll(.01*e):
                broad = r.roll(.025*e-.25)
                result = change_part(r, c, broad=broad)
                ctx.log("mutation", id=c["id"], room=key, broad=broad, result=result)
        ctx.phase("health")
        for c in groups[key]:
            health(ctx, c, z)
    ctx.refresh()
    ctx.phase("age")
    for c in residents(s):
        if young(c):
            continue
        t, one, two = aging_rates(ctx.z[c["room"]]["Health"])
        stage = c["stage"]
        if stage == 0 and c["age"] >= t or stage == 1 and r.roll(one):
            c["stage"] += 1
            ctx.log("age", id=c["id"], stage=c["stage"], threshold=t)
        elif stage == 2 and r.roll(two):
            ctx.death(c, "age")


def calendar(day):
    # 3D5710 uses 146097-day cycles, January 1 of year zero plus 151 days.
    cycles, offset = divmod(day+151, 146097)
    when = date(1, 1, 1)+timedelta(days=offset)
    year = cycles*400+when.year-1
    season = ("winter", "spring", "summer", "fall")[(when.month % 12)//3]
    return dict(year=year, month=when.month, day=when.day, weekday=(day+152)%7, season=season)


def quiet_night(ctx):
    # 1F7DA0 tests the native message queue. Its field-by-field reconstruction is partial.
    visible = {"food_notice", "bond", "fight", "mutation", "heal", "cure", "ill", "death"}
    if any(e["type"] in visible or (e["type"] == "age" and e["stage"] == 2)
           or (e["type"] == "rejection" and e["below_threshold"]) for e in ctx.events):
        return
    ctx.assume("quiet_night")
    room = ctx.r.pick(list(ctx.z))
    cats = residents(ctx.s)
    subject = ctx.r.pick(cats)["id"] if cats else None
    ctx.log("quiet", room=room, id=subject)


def next_morning(ctx):
    s, r = ctx.s, ctx.r
    ctx.phase("calendar")
    quiet_night(ctx)
    for body in list(s["graveyard"]):
        if body["day"] != s["day"] and r.roll(.25):
            room = body["room"]
            s["graveyard"].remove(body)
            if room in s["rooms"]:
                ctx.waste[room] += 2
            ctx.log("decay", id=body["id"], room=room)
    old_ids = ctx.initial_ids
    for c in s["cats"]:
        if c["frozen"]:
            c.setdefault("frozen_day", s["day"])
        elif c["id"] in old_ids:
            c["age"] += 1
    if ctx.waste and s["options"]["poop_next_morning"]:
        ctx.assume("waste_timing")
        deposit(ctx)
    before = calendar(s["day"])
    s["day"] += 1
    now = calendar(s["day"])
    if before["season"] != now["season"]:
        first = now["year"] == 0 or now["year"] == 1 and now["season"] == "spring"
        ctx.log("season", token="season_"+now["season"]+("_1" if first else "_2"), date=now)
    if "next_layout" in s:
        ctx.assume("layout_timing")
        rare = rare_ids(s)
        if "next_delivery" in s:
            delivery = s.pop("next_delivery")
            stock = Counter(s["inventory"])
            quality = Counter(s.get("rare_furniture",{}))
            stock.update(delivery)
            for room in s["rooms"].values():
                for i,item in enumerate(room["items"]):
                    if item != "poop":
                        (quality if i in room.get("rare_indices",[]) else stock)[item] += 1
            for fid,item,*_ in s["next_layout"]:
                (quality if fid in rare else stock)[item] -= 1
            require(all(n >= 0 for b in (stock,quality) for n in b.values()), "布局超出家具总库存")
            s["inventory"] = dict(+stock)
            if quality:
                s["rare_furniture"] = dict(+quality)
            ctx.log("delivery", items=delivery, stored=sum(stock.values()))
        s["placements"] = s.pop("next_layout")
        for k, room in s["rooms"].items():
            room.pop("anchors",None)
            placed = [p for p in s["placements"] if p[2]==k]
            room["items"] = [p[1] for p in placed]
            room.pop("rare_indices",None)
            if rare:
                room["rare_indices"] = [i for i,p in enumerate(placed) if p[0] in rare]
        ctx.log("layout_update", count=len(s["placements"]))
    for key in s["frank"]["pending"]:
        upgrade(s, key)
        ctx.log("upgrade", key=key)
    s["frank"]["pending"].clear()
    ctx.refresh()
    z = ctx.total()
    from sim.home.campaign.story import morning as chapter_morning
    chapter_morning(ctx)
    refresh(ctx, now["weekday"])
    from sim.home.campaign.bulldozer import demolish
    demolish(ctx,z)
    if s["options"]["visitors"] == "model":
        roster = residents(s)
        invitations(ctx, z)
        place_residents(ctx, roster)
    from sim.home.campaign.quests import unlock
    unlock(ctx)
    # Recorded external retirements at dawn, after last night's resolution.
    if "dawn_retirements" in s:
        ctx.assume("dawn_retirements")
        ctx.phase("dawn_retirements")
        housed = {c["id"]:c for c in residents(s)}
        for ident in s.pop("dawn_retirements"):
            member = housed.get(ident)
            ctx.log("dawn_retire", id=ident, applied=member is not None,
                    before=member["retired"] if member else None)
            if member:
                member["retired"] = True
