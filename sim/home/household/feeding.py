"""House feeding. The native order and hunger flags are documented in chapter 18."""
from math import floor, prod

from sim.home.furniture.furnishings import detach
from sim.home.core.state import modifiers, residents


def requirement(cat):
    return floor(cat["food_multiplier"]*prod(t["food"] for t in modifiers(cat))+.5)


def house_list(s):
    # B4730 returns a copy including dead residents. Imported IDs approximate runtime order.
    living = residents(s)
    if not s["graveyard"]:
        return living
    return sorted(living+s["graveyard"], key=lambda c:c["id"])


def waste_list(s):
    result = []
    for key, room in s["rooms"].items():
        result.extend((key,"items",i) for i,v in enumerate(room["items"]) if v == "poop")
        result.extend((key,"waste",i) for i in range(room["waste"]))
    return result


def pop_same_room(entries, key):
    for i, item in enumerate(entries):
        if item[0] == key:
            # 1FBAE0 replaces the chosen index with the tail.
            entries[i] = entries[-1]
            entries.pop()
            return item
    return None


def remove_waste(s, entries, key):
    _, field, index = pop_same_room(entries,key)
    room = s["rooms"][key]
    cell = None
    if field == "waste":
        room["waste"] -= 1
        points = room.get("waste_cells",[])
        if index < len(points):
            cell = points.pop(index)
    else:
        positions = s.get("placements",s.get("source",{}).get("placements_at_import",[]))
        hits = [i for i,p in enumerate(positions) if p[1] == "poop" and p[2] == key]
        if len(hits) == room["items"].count("poop"):
            positions = list(positions)
            _,_,_,x,y,_ = positions.pop(hits[room["items"][:index].count("poop")])
            s["placements"] = positions
            cell = [x+12,y+12]
        detach(room,index,keep_anchors=True)
    # Indices in the room arrays shifted. Keep the shuffled selection order intact.
    for j,(k,f,i) in enumerate(entries):
        if (k,f) == (key,field) and i > index:
            entries[j] = (k,f,i-1)
    return cell


def feed(ctx):
    s, r = ctx.s, ctx.r
    ctx.phase("feeding")
    order = r.shuffle(house_list(s))
    waste = r.shuffle(waste_list(s))
    dead = {id(body) for body in s["graveyard"]}
    remains = r.shuffle([(c["room"],c) for c in order if id(c) in dead])
    if waste or remains:
        ctx.assume("substitutes")
    capacity = max(0, s["base_storage"]+int(ctx.total()["FoodStorage"]))
    if s["food"] > capacity:
        ctx.log("storage", excess=s["food"]-capacity)
        s["food"] = capacity
    budget = {k: max(0, floor(z["AutoFeedCat"]+.5)) for k,z in ctx.z.items()}
    starved, hungry, eaten, scavenged = [], [], [], []
    for c in order:
        if id(c) in dead:
            continue
        key, before = c["room"], c["hungry"]
        need = requirement(c)
        use = paid = 0
        substitute = None
        info = {}
        if max(budget[key], s["food"]) >= need:
            use = min(budget[key], need)
            budget[key] -= use
            paid = need-use
            s["food"] -= paid
            c["hungry"] = False
        elif not before:
            c["hungry"] = True
            hungry.append(c["id"])
        elif any(v[0] == key for v in waste):
            substitute = "waste"
            info["cell"] = remove_waste(s,waste,key)
            eaten.append(c["id"])
        else:
            found = next((body for room,body in remains if room == key),None)
            if found is None:
                ctx.death(c,"starvation")
                starved.append(c["id"])
                remains.append((key,s["graveyard"][-1]))
            else:
                substitute = "corpse"
                info.update(body=found["id"],removed=r.roll(.25))
                scavenged.append([c["id"],found["id"]])
                if info["removed"]:
                    pop_same_room(remains,key)
                    s["graveyard"].remove(found)
        ctx.log("feed", room=key, id=c["id"], need=need, paid=paid, auto=use,
                hungry=c["hungry"], was_hungry=before, substitute=substitute,
                starved=bool(starved and c["id"] == starved[-1]), **info)

    # Messages have priority rules separate from the actual feeding records.
    for i in starved:
        ctx.log("food_notice", id=i, kind="starve")
    if hungry and not starved:
        ctx.log("food_notice", id=hungry[0], kind="hungry")
    if scavenged:
        ctx.log("food_notice", ids=scavenged[0], kind="eatCat")
    elif eaten:
        ctx.log("food_notice", id=eaten[0], kind="eatPoop")
