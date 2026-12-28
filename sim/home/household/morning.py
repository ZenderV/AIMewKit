"""Morning strays and resident positions. Native RVAs 1F86F0, 2F7730 and 2F79F0."""
from collections import Counter
from math import ceil, comb, ldexp, fsum

from sim.home.core.catalog import catalog
from sim.home.genetics.inheritance import visitor
from sim.home.furniture.layout import plan_layout, recorded_anchors, surface
from sim.home.core.randoms import clamp
from sim.home.core.state import residents, young, require


def special_rate(day, extra=-1):
    return .001*clamp((day-10)*(1/1460))+.01*max(0, extra+1)


def eligible(c, boss):
    # 1F8804 tests the entire byte vector, so even an empty list passes.
    return not young(c) and (not c["retired"] or boss and
            c.get("boss_eligible",all(b>=9 for b in c.get("boss_history",[]))))


def number_odds(available, mercy, trials, minimum):
    """Index n-1 is P(N=n). Compute only the five bins before the cap."""
    weights = [0.]*6
    if mercy:
        weights[min(6,max(minimum,4-available))-1] = 1.
    else:
        for k in range(min(5,trials+1)):
            weights[min(6,max(minimum,k+1))-1] += ldexp(comb(trials,k),-trials)
        weights[5] = max(0.,1-fsum(weights[:5]))
    return weights


def invitation_odds(s,z,*,preview=False):
    # Preview freezes population, food and effects. Actual settlement calls this after feeding.
    day = s["day"]+int(preview)
    boss = s["boss_days"]==0
    if preview:
        boss = s["boss_days"] is not None and (s["boss_days"]==1 or bool(z["FastHouseBossCountdown"]))
    ids = [c["id"] for c in residents(s) if eligible(c,boss)]
    n = len(ids)
    mercy = n<3 and (boss or s["food"]<10 and s.get("mercy_allowed",True))
    trials = 0 if mercy else max(0,ceil(z["ExtraStrayChance"]))
    minimum = s.get("min_strays_tomorrow",1)
    counter = s.get("special_stray_counter",-1)
    p = clamp(z["SpecialStrayChance"]+special_rate(day,counter))
    weights = number_odds(n,mercy,trials,minimum)
    def at_least_one(chance):
        return fsum(w*(1-(1-chance)**(1 if mercy else i)) for i,w in enumerate(weights,1))
    return dict(day=day,eligible=n,eligible_ids=ids,food=s["food"],boss=boss,
                mercy=mercy,trials=trials,minimum=minimum,counter=counter,special=p,
                distribution=weights,expected=fsum(i*w for i,w in enumerate(weights,1)),
                any_special=at_least_one(p),specific_template=at_least_one(p/len(catalog()["visitors"])))


def boss_victory(ctx,command):
    """External victory result only. Do not select a boss or simulate combat."""
    s = ctx.s
    boss = command.get("boss",s.get("house_boss"))
    difficulty = command.get("difficulty",s.get("boss_difficulty",-1))
    ids = command.get("ids",[])
    bosses = catalog()["house_bosses"]
    require(boss in bosses and type(difficulty) is int and -1<=difficulty<=2**31-2,"未知首领或难度")
    cats = {c["id"]:c for c in s["cats"]}
    require(isinstance(ids,list) and all(type(i) is int and i in cats for i in ids)
            and len(set(ids))==len(ids),"参战猫编号无效")
    for i in ids:
        cats[i].setdefault("boss_history",[]).append(bosses.index(boss))
    s["special_stray_counter"] = max(0,difficulty)
    s["boss_days"] = None
    s.pop("house_boss",None)
    s.pop("boss_difficulty",None)
    ctx.assume("boss")
    ctx.log("boss_victory",boss=boss,difficulty=difficulty,ids=ids.copy(),counter=s["special_stray_counter"])


def invitations(ctx, z):
    s, r = ctx.s, ctx.r
    ctx.phase("visitors")
    info = invitation_odds(s,z)
    available,mercy,trials = info["eligible"],info["mercy"],info["trials"]
    hits = sum(r.roll(.5) for _ in range(trials))
    minimum = s.get("min_strays_tomorrow", 1)
    count = min(6, max(minimum, 4-available if mercy else 1+hits))
    s["min_strays_tomorrow"] = 1
    s["generated_mercy_strays_today"] = mercy
    z = z.copy()
    z["SpecialStrayChance"] += special_rate(s["day"], s.get("special_stray_counter", -1))
    s["special_stray_counter"] = -1
    z["GayStrayChance"] += len(ctx.donors)
    ctx.log("invitations",hits=hits,count=count,donor_ids=[c["id"] for c in ctx.donors],
            missing_donors=ctx.missing_donors,**info)
    for i in range(count):
        c = visitor(ctx, Counter() if mercy and i else z)
        if not s.get("auto_admit", False):
            c.update(pending=True, away=True)
    s.pop("stray_donors",None)
    ctx.donors.clear()


def spawn_cells(base, live):
    """Static floor remains valid, even when furniture has covered that cell."""
    return [(x,y) for x,y in sorted(base, key=lambda p:(p[1],p[0]))
            if (base[x,y] == 0 and base.get((x,y-1)) == 2)
            or (live[x,y] not in (2,6,8) and live.get((x,y-1)) == 2)]


def collision(s, key):
    room = s["rooms"][key]
    anchors = room.get("anchors")
    recorded = recorded_anchors(s,key) if anchors is None else None
    if recorded is not None:
        mode = "archive"
        anchors = recorded
    elif not room["items"] and anchors is None:
        mode,anchors = "empty",[]
    else:
        plan = plan_layout(s,key,anchors)
        mode = "partial" if plan["unplaced"] else plan["mode"]
        anchors = plan["anchors"]
    base,grid = surface(s,key,anchors)
    return base,grid,mode


def spawn_plan(s, key):
    base, grid, mode = collision(s, key)
    return spawn_cells(base, grid), mode


def deposit(ctx):
    # 1F804D -> 2F7B90. No static floor override. Exclude occupied waste cells.
    ctx.phase("deposit")
    for key in ctx.z:
        if not ctx.waste[key]:
            continue
        room = ctx.s["rooms"][key]
        _, grid, mode = collision(ctx.s, key)
        used = room.setdefault("waste_cells", [])
        points = sorted([p for p,t in grid.items() if t not in (2,5,6,8)
                         and grid.get((p[0],p[1]-1)) == 2], key=lambda p:(p[1],p[0]))
        for _ in range(ctx.waste[key]):
            if not points or room["waste"] >= 24*24:
                ctx.log("waste_full", room=key)
                break
            cell = list(points.pop(ctx.r.pick(range(len(points)))))
            used.append(cell)
            room["waste"] += 1
            ctx.log("deposit", room=key, cell=cell, mode=mode)



def place_residents(ctx, roster):
    ctx.phase("positions")
    for key in ctx.z:
        cells, mode = spawn_plan(ctx.s, key)
        ctx.r.shuffle(cells)
        positions = []
        for c in roster:
            if c["room"] == key:
                xy = cells[len(positions) % len(cells)]
                c["cell"] = list(xy)
                c["facing"] = 1 if ctx.r.coin() else -1
                positions.append(dict(id=c["id"], cell=list(xy), facing=c["facing"]))
        ctx.log("positions", room=key, cells=len(cells), mode=mode, positions=positions,
                movement_allowed=not ctx.z[key]["PreventMovement"])
