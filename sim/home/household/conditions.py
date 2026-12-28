"""Disease slot order, write policy and room-health probabilities. See chapter 16."""
from sim.home.core.catalog import catalog
from sim.home.core.randoms import clamp

HYGIENE = "low_hygeine_in_house_disorders"


def slots(cat):
    """Public disease list remains compact. A cure can leave only slot 3 occupied."""
    items = cat["diseases"]
    if cat.get("disease_gap"):
        return [None, items[0]]
    return items + [None]*(2-len(items))


def _save(cat, cells):
    cat["diseases"] = [v for v in cells if v is not None]
    if cells[0] is None and cells[1] is not None:
        cat["disease_gap"] = True
    else:
        cat.pop("disease_gap", None)


def locked_slots(cat):
    rules = catalog()["condition_rules"]
    locks = {}
    for key in cat["passive"]+cat["diseases"]:
        for slot in rules.get(key,{}).get("locks",()):
            locks.setdefault(slot,[]).append(key)
    return locks


def cure(cat, r):
    cells = slots(cat)
    index = r.pick([i for i,k in enumerate(cells) if k is not None])
    name, cells[index] = cells[index], None
    _save(cat,cells)
    return name, index+2


def write(cat, name, *, replace_rng=None):
    """C8490. No RNG on rejection. C88D0 side effects apply only on a new write."""
    if name in ("NONE", "None", None) or name in cat["passive"]+cat["diseases"]:
        return {"reason":"duplicate" if name in cat["passive"]+cat["diseases"] else "empty"}
    cells = slots(cat)
    if None in cells:
        index = cells.index(None)
    elif replace_rng is None:
        return {"reason":"full"}
    else:
        index = replace_rng.pick(range(2))
    change = {"slot":index+2, "replaced":cells[index]}
    cells[index] = name
    _save(cat,cells)
    rule = catalog()["condition_rules"].get(name,{})
    for slot in rule.get("locks",()):
        gear = cat.get("equipment",{})
        if slot not in gear:
            continue
        key = gear[slot]
        if catalog()["equipment"][key].get("quest_item"):
            change.setdefault("protected",[]).append(slot)
            continue
        del gear[slot]
        removed = cat.get("equipped_items",{}).pop(slot,{"name":key})
        change.setdefault("unequipped",{})[slot] = removed
    ability = rule.get("grant")
    if ability and len(cat["active"]) < 4 and not any(
            k.rstrip("0123456789")==ability for k in cat["active"]):
        cat["active"].append(ability)
        change["granted"] = ability
    return change


def hygiene(cat, r):
    """1F758F and 1F7652. The 25th redraw reaches C8490 even if still duplicate."""
    pool = catalog()["diseases"][HYGIENE]
    occupied = set(cat["passive"]+cat["diseases"])
    for attempt in range(1,27):
        key = r.pick(pool)
        if key not in occupied:
            break
    return dict(disease=key, attempts=attempt, **write(cat,key))


def rates(z):
    return clamp(.01*z["H+"]), clamp(.01*z["H+"]-.1), clamp(.01*z["H-"])


def report(cat,z):
    """Conditional on this cat reaching aftercare with unchanged injuries and effects."""
    heal, cure_chance, illness = rates(z)
    a = heal if any(cat["injuries"]) else 0.
    b = cure_chance if cat["diseases"] else 0.
    attempt = (1-a)*(1-b)*illness
    pool = catalog()["diseases"][HYGIENE]
    occupied = set(cat["passive"]+cat["diseases"])
    q = sum(k in occupied for k in pool)/len(pool)
    full = len(cat["diseases"]) == 2
    return dict(slots=slots(cat), locked=locked_slots(cat), heal_attempt=a, cure=(1-a)*b,
                illness_attempt=attempt, illness=0. if full else attempt*(1-q**26),
                full=full, duplicate_rate=q, expected_picks=attempt*sum(q**i for i in range(26)))
