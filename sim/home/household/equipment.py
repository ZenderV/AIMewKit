"""Home stat adjustments and injury effects from equipment. Native evidence in chapter 17."""
from collections import Counter

from sim.home.core.catalog import catalog, EQUIPMENT
from sim.home.core.randoms import initial, MASK, Stream


def _add(dst, source, repeat=1):
    for i, n in enumerate(source):
        dst[i] += n*repeat


def _instance(item, instance, db, issues):
    """Use the wearer's instance fields even when its stat source is another item."""
    key = instance.get("str_aux", "")
    source = item
    if item.get("str_aux_is_copy_item_passive"):
        source = db["equipment"].get(key)
        if source is None:
            issues.append("缺少复制装备的名称")
            return [0]*7, {}, None
    delta = source["stats"].copy()
    for i in source.get("aux_indices", ()):
        delta[i] = instance.get("aux", item.get("aux", 0))
    if "seeded" in source:
        if key.isascii() and key.isdecimal() and len(key) <= 20 and int(key) <= MASK:
            # 7CAE80..7CB008. Restart this private stream on each stat query.
            order = Stream(initial(int(key))).shuffle(list(range(7)))
            for i, n in zip(order, source["seeded"]):
                delta[i] += n
        else:
            issues.append("缺少有效的装备属性种子")
    passive = None
    if item.get("str_aux_is_copy_passive"):
        passive = key.upper()
        if passive in db["passive_stats"]:
            _add(delta, db["passive_stats"][passive].get("1", ()))
        elif not passive or not any("P/"+passive in names for names in db["classes"].values()):
            issues.append("缺少可识别的复制被动")
    return delta, source, passive


def loadout(cat):
    """Return independent JSON data. Recompute after changes to gear, levels or diseases."""
    db = catalog()
    gear = {k:db["equipment"][cat["equipment"][k]] for k in EQUIPMENT if k in cat.get("equipment",{})}
    empty = [k for k in ("head","face","neck") if k not in gear or gear[k].get("weightless")]
    bonus, counts = Counter(), Counter()
    per_empty, total = [0]*7, [0]*7
    force, prevent, immune = [], [], False

    def injury(name, level, repeat=1):
        nonlocal immune
        key = db["injury_rules"].get(name,{}).get(level)
        if key == "1":
            immune = True
        elif key:
            force.extend([key]*repeat)

    for name in cat["passive"]+cat["diseases"]:
        level = str(cat["levels"].get(name,1)) if name in cat["passive"] else "1"
        rule = db["loadout_rules"].get(name,{}).get(level,{})
        bonus.update(rule.get("multipliers",{}))
        _add(per_empty, rule.get("per_empty",()))
        injury(name, level)
    _add(total, per_empty, len(empty))

    wild = 0
    for item in gear.values():
        bonus.update(item.get("multipliers",{}))
        labels = item.get("sets",())
        # CD49C. A wildcard contributes once even to its own named sets.
        star = int("*" in labels)
        wild += star
        for label in labels:
            if label != "*":
                counts[label] += 1-star
    sets = {}
    for name, n in counts.items():
        rule = db["sets"][name]
        credit = 0 if rule.get("hidden") else bonus["credit"]
        active = n+wild+credit >= rule["required"]
        if active:
            bonus.update(rule.get("multipliers",{}))
        sets[name] = dict(pieces=n+wild, credit=credit, required=rule["required"], active=active)
    repeats = 1+bonus["all"]
    for name, result in sets.items():
        delta = db["sets"][name]["stats"]
        result["delta"] = [x*repeats if result["active"] else 0 for x in delta]
        _add(total, result["delta"])

    items, issues = {}, []
    for slot, item in gear.items():
        count = repeats+bonus[slot]
        record = cat.get("equipped_items",{}).get(slot,{})
        notes = []
        values, source, passive = _instance(item, record, db, notes)
        if source.get("InjuryImmunity"):
            immune = True
        if source.get("PreventSpecificInjury"):
            prevent.append(source["PreventSpecificInjury"])
        if passive:
            injury(passive, "1", count)
        _add(total, values, count)
        items[slot] = dict(name=cat["equipment"][slot], repeat=count, delta=[x*count for x in values])
        issues.extend(f"{cat['equipment'][slot]} · {msg}" for msg in notes)
    return dict(delta=total, items=items, sets=sets, set_repeat=repeats, empty=empty,
                per_empty=per_empty, immune=immune, force=force, prevent=prevent, issues=issues)
