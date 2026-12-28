"""Versioned, read-only numeric inputs for the independent home model."""
from collections import defaultdict
import csv
from functools import lru_cache
import json
from pathlib import Path
import struct

from shared.gon import parse
from sim.home.genetics.traits import pools, class_tables

ROOT = Path(__file__).resolve().parents[3]
BUILD = 27561992
BASE = ROOT / f"build/sim-native/{BUILD}"
DATA = BASE / "catalog/data"
EQUIPMENT = ("head", "face", "neck", "weapon", "trinket")
STATS = ("str", "dex", "con", "int", "spd", "cha", "lck")
SLOTS = ("texture", "body", "head", "tail", "legs1", "legs2", "legs3", "legs4",
         "eyes1", "eyes2", "eyebrows1", "eyebrows2", "ears1", "ears2", "mouth")
GROUPS = (("texture",), ("palette",), ("body",), ("head",), ("tail",),
          ("legs1", "legs2"), ("legs3", "legs4"), ("ears1", "ears2"),
          ("eyes1", "eyes2"), ("eyebrows1", "eyebrows2"), ("mouth",))
CHANGE = tuple(GROUPS[i] for i in (2, 3, 4, 5, 6, 8, 9, 7, 10, 0))


# 752A80 writes the two legs before the two arms. These are data keys, not images.
CUSTOM_SLOTS = dict(zip(("texture","body","head","tail","leg1","leg2","arm1","arm2",
                         "lefteye","righteye","lefteyebrow","righteyebrow","leftear","rightear",
                         "mouth","palette"), (*SLOTS,"palette"),strict=True))


def special_visitors(names):
    templates = {}
    for f in fields("special_strays.gon"):
        if f.path[-1] in ("gender","no_breed","catdata","name"):
            templates.setdefault(f.path[0],{})[f.path[-1]] = f.value
    rows = {row["catdata"]:{} for row in templates.values()}
    for f in fields("custom_cats.gon"):
        if len(f.path)==2 and f.path[0] in rows:
            rows[f.path[0]][f.path[1]] = f.value
    allowed = defaultdict(set)
    for row in templates.values():
        v = rows[row["catdata"]]
        row["name"] = names.get(row["name"].strip('"'),row["catdata"]).replace("\u200b","")
        parts = {slot:int(v[k]) for k,slot in CUSTOM_SLOTS.items()}
        row.update(parts=parts,voice=v["voice"],pitch=float(v["pitch"]),
                   claws=int(v["claws"]),default_frame=int(v["default_frame"]))
        # Inheritance can transfer both paired sides. Cosmetic IDs do not extend mutation pools.
        for slot,value in parts.items():
            allowed[kind(slot)].add(value)
    return templates,dict(allowed)


def kind(slot):
    return slot.rstrip("1234")


MULTIPLIERS = {
    "EquipmentPassiveMultiplierBonus": "all", "EquipmentSetBonusBonus": "credit",
    "TrinketPassiveMultiplierBonus": "trinket", "WeaponPassiveMultiplierBonus": "weapon",
    "HeadArmorPassiveMultiplierBonus": "head", "FaceArmorPassiveMultiplierBonus": "face",
    "NeckArmorPassiveMultiplierBonus": "neck",
}


def add_multiplier(rec, key, value):
    dest = rec.setdefault("multipliers", {})
    name = MULTIPLIERS[key]
    dest[name] = dest.get(name, 0) + int(value)


def set_bonuses():
    result = {}
    for f in fields("item_setbonuses.gon"):
        key, *path = f.path
        rec = result.setdefault(key, {"stats":[0]*7})
        if path == ["pieces_required"]:
            rec["required"] = int(f.value)
        elif path == ["hidden"]:
            rec["hidden"] = f.value == "true"
        elif len(path) == 1 and path[0] in STATS:
            rec["stats"][STATS.index(path[0])] = int(f.value)
        elif len(path) == 2 and path[0] == "passives" and path[1] in MULTIPLIERS:
            add_multiplier(rec, path[1], f.value)
    return result


def fields(name):
    return parse((DATA / name).read_text("utf-8-sig"))


def shapes():
    raw = (DATA / "furniture_info.data").read_bytes()
    version, count = struct.unpack_from("<II", raw)
    if version != 1:
        raise ValueError("家具模型版本不支持")
    pos, result = 8, {}
    for _ in range(count):
        length, = struct.unpack_from("<Q", raw, pos)
        pos += 8
        key = raw[pos:pos+length].decode()
        pos += length
        _, grid = struct.unpack_from("<I576s", raw, pos)
        pos += 580
        result[key] = [(i % 24, i // 24, v) for i, v in enumerate(grid) if v]
    if pos != len(raw):
        raise ValueError("家具几何表长度不匹配")
    return result


@lru_cache(maxsize=1)
def verify():
    from .inputs import verify_inputs
    verify_inputs(BASE / "catalog")


def effects_record():
    return {"stats": [0]*7, "tags": [], "food": 1, "room": {}, "permanent": False}


def add_field(rec, path, value):
    if path and path[:-1] in ((), ("stats",)) and path[-1] in STATS:
        rec["stats"][STATS.index(path[-1])] += int(value)
    if path == ("tag",):
        rec["tags"].append(value)
    if path[-1] == "HouseFoodRequirementMultiplier":
        rec["food"] *= float(value)
    if path[-1] == "PermanentKitten":
        rec["permanent"] = bool(int(value))
    if "FurnitureStats" in path:
        rec["room"][path[-1]] = float(value)


@lru_cache(maxsize=1)
def catalog():
    verify()
    items, rooms, rules, upgrades = {}, {}, {}, {}
    models = shapes()
    names = {}
    for file in sorted((DATA / "text").glob("*.csv")):
        with file.open(encoding="utf-8-sig", newline="") as f:
            names.update({r["KEY"]: r["zh-cn"] for r in csv.DictReader(f)
                          if r.get("KEY", "").startswith(("FURNITURE_NAME_","SPECIAL_STRAY_")) or r.get("KEY","").endswith("_NAME")})
    for field in fields("furniture_effects.gon"):
        item, key = field.path
        rec = items.setdefault(item, {"effects": {}, "name": item, "model": item in models})
        v = field.value
        if key == "name":
            rec["name"] = names.get(v) or item
        elif key in ("special", "can_be_rare", "removed"):
            rec[key] = v == "true"
        elif key == "set":
            rec[key] = v
        elif key != "desc":
            rec["effects"][key] = float(v)
    for f in fields("house.gon"):
        p, v = f.path, f.value
        if p[0] == "houses" and p[2] == "kitten_limits":
            rules.setdefault(p[1], {})[p[3]] = int(v)
        elif p[0] == "upgrades":
            upgrades.setdefault(p[1], {})[p[2]] = v
        elif p[0] == "rooms" and p[2] in ("width", "height"):
            rooms.setdefault(p[1], {})[p[2]] = int(v)
    frank = {}
    for f in fields("npc_favor_unlocks.gon"):
        p = f.path
        if p[0] == "Frank" and p[1].startswith("house_upgrade_"):
            task = frank.setdefault(p[1], {"upgrades": [], "id": p[1]})
            if p[2] == "favor":
                task["cost"] = int(f.value)
            if p[2] == "house_upgrade":
                task["upgrades"].append(f.value)
    parts, traits = {}, {}
    for file in sorted((DATA / "mutations").glob("*.gon")):
        for f in fields("mutations/"+file.name):
            name, idx, *path = f.path
            rec = parts.setdefault(name, {}).setdefault(int(idx), effects_record())
            add_field(rec, tuple(path), f.value)
    condition_rules, loadout_rules = {}, {}
    for f in fields("passives/disorders.gon"):
        rec = traits.setdefault(f.path[0].upper(), effects_record())
        add_field(rec, f.path[1:], f.value)
        name = f.path[0].upper()
        if len(f.path) == 3 and f.path[1] == "passives" and f.path[2] in MULTIPLIERS:
            add_multiplier(loadout_rules.setdefault(name,{}).setdefault("1",{}), f.path[2], f.value)
        if f.path[1:3] == ("lock_item_slot","slot"):
            condition_rules.setdefault(name,{}).setdefault("locks",[]).append(f.value)
        if f.path[1:] == ("grant_ability",):
            condition_rules.setdefault(name,{})["grant"] = f.value.upper()
    equipment = {}
    variants = {}
    for file in sorted((DATA/"items").glob("*.gon")):
        for f in fields("items/"+file.name):
            name, *path = f.path
            rec = equipment.setdefault(name, {"stats": [0]*7})
            if path==["name"] and names.get(f.value.strip('"')):
                rec["label"] = names[f.value.strip('"')].replace("\u200b","").strip()
            elif path==["variant_of"]:
                variants[name] = f.value
            elif path and path[0] == "durability":
                rec.setdefault("durability", []).append(int(f.value))
            elif path and path[0] == "set":
                rec.setdefault("sets", []).append(f.value)
            elif path in (["weightless"], ["str_aux_is_copy_item_passive"], ["str_aux_is_copy_passive"]):
                rec[path[0]] = f.value == "true"
            elif len(path) == 2 and path[0] == "passives" and path[1] in MULTIPLIERS:
                add_multiplier(rec, path[1], f.value)
            elif path[:2] == ["passives","RandomSeededStatModifier"]:
                rec.setdefault("seeded", []).append(int(f.value))
            elif path == ["aux"]:
                rec["aux"] = int(f.value)
            elif path in (["reset_aux_on_store"],["reset_durability_on_store"]):
                rec[path[0]] = int(f.value)
            elif path in (["on_store"],["reset_str_aux_on_store"]):
                rec[path[0]] = f.value
            elif path == ["degrade_after_adventure"]:
                rec[path[0]] = f.value == "true"
            elif path in (["quest_item"],["parasite"],["legacy_quest"],["sticky"],
                          ["force_sticky"],["cursed"]) and f.value == "true":
                rec[path[0]] = True
            elif path == ["kind"]:
                rec["kind"] = f.value
            elif len(path) == 1 and path[0] in STATS:
                if f.value == "aux":
                    rec["dynamic"] = True
                    rec.setdefault("aux_indices", []).append(STATS.index(path[0]))
                else:
                    rec["stats"][STATS.index(path[0])] = int(f.value)
            elif path in (["passives", "InjuryImmunity"], ["passives", "PreventSpecificInjury"]):
                rec[path[1]] = f.value
    equipment = {k:v for k,v in equipment.items() if v.get("kind") in EQUIPMENT}
    for name,parent in variants.items():
        if name in equipment and equipment.get(parent,{}).get("label"):
            equipment[name].setdefault("label",equipment[parent]["label"])
    injuries = []
    for f in fields("injuries.gon"):
        if f.path[0] == "fade":  # visual-only sentinel, id -1
            continue
        if f.path[1:] == ("id",):
            assert int(f.value) == len(injuries)
            injuries.append(dict(key=f.path[0], stats=[0]*7, scars={}))
        elif f.path[1] == "scars":
            injuries[-1]["scars"].setdefault(f.path[2], []).append(int(f.value))
        elif f.path[1] == "stats":
            assert injuries[-1]["key"] == f.path[0]
            injuries[-1]["stats"][STATS.index(f.path[2])] = int(f.value)
    injury_rules = {}
    passive_stats = {}
    for file in sorted((DATA/"passives").glob("*.gon")):
        if file.name == "disorders.gon":
            continue
        for f in fields("passives/"+file.name):
            path = f.path
            if len(path) == 4 and path[1] in ("1", "2"):
                if path[2] == "passives" and path[3] in MULTIPLIERS:
                    rule = loadout_rules.setdefault(path[0].upper(), {}).setdefault(path[1], {})
                    add_multiplier(rule, path[3], f.value)
                if path[2] == "empty_armor_scaled_stats" and path[3] in STATS:
                    rule = loadout_rules.setdefault(path[0].upper(), {}).setdefault(path[1], {})
                    rule.setdefault("per_empty", [0]*7)[STATS.index(path[3])] += int(f.value)
            if len(path) == 4 and path[2] == "passives" and path[3] in ("ForceSpecificInjury", "InjuryImmunity"):
                injury_rules.setdefault(path[0].upper(), {})[path[1]] = f.value
            if len(path) == 4 and path[1] in ("1", "2") and path[2] == "stats" and path[3] in STATS:
                vec = passive_stats.setdefault(path[0].upper(), {}).setdefault(path[1], [0]*7)
                vec[STATS.index(path[3])] += int(f.value)
    diseases = defaultdict(list)
    for f in fields("passive_pools.gon"):
        diseases[f.path[0]].append(f.value.upper())
    _, active, classed, locked = pools(DATA)
    classes, unlocks = class_tables(DATA)
    jobs = {"Colorless":[0]*7}
    for f in (*fields("classes/classes.gon"), *fields("classes/advanced_classes.gon")):
        vector = jobs.setdefault(f.path[0], [0]*7)
        if len(f.path) == 3 and f.path[1] == "stat_mods" and f.path[2] in STATS:
            vector[STATS.index(f.path[2])] += int(f.value)
    chances = defaultdict(dict)
    for f in fields("house_weather.gon"):
        if f.path[0] == "Forecast":
            chances[f.path[1]][f.path[2]] = int(f.value)
    trait_labels = {}
    for slot,prefix in (("active","ABILITY_"),("passive","PASSIVE_"),("diseases","DISORDER_")):
        trait_labels[slot] = {k[len(prefix):-5]:v.replace("\u200b","").strip() for k,v in names.items()
                              if k.startswith(prefix) and k.endswith("_NAME") and v}
    visitors, visitor_ids = special_visitors(names)
    bosses = list(dict.fromkeys(f.path[0] for f in fields("house_boss_info.gon")))
    return dict(trait_labels=trait_labels,loadout_rules=loadout_rules, sets=set_bonuses(), equipment=equipment, injuries=injuries, injury_rules=injury_rules, build=BUILD, furniture=items, shapes=models, rooms=rooms, limits=rules,
                upgrades=upgrades, frank=list(frank.values()), parts=parts, disorders=traits,
                diseases=dict(diseases), condition_rules=condition_rules, abilities=active, classed=set(classed), locked=locked,
                passive_stats=passive_stats, jobs=jobs, classes=classes, unlocks=set(unlocks), weather=dict(chances), visitors=visitors, visitor_ids=visitor_ids, house_bosses=bosses)


@lru_cache(maxsize=1)
def voice_meta():
    verify()
    flags = json.loads((DATA.parent / "voices.json").read_bytes())
    # Selection is positional. Match catgen.gon insertion order even in a sorted JSON cache.
    return {f.path[1]: flags[f.path[1]] for f in fields("catgen.gon") if f.path[0] == "voice_sets"}


def public_catalog():
    data = catalog()
    out = {k: data[k] for k in ("build", "furniture", "rooms", "limits", "upgrades",
                                "frank", "diseases", "condition_rules", "jobs", "equipment", "sets", "loadout_rules", "injuries", "injury_rules", "passive_stats", "weather", "visitors", "house_bosses")}
    out["parts"] = {name: {str(i): rec["tags"] for i, rec in records.items()}
                    for name, records in data["parts"].items()}
    from sim.home.campaign.quests import tasks
    from sim.home.campaign.beanies import rules as beanies_rules
    out["beanies"] = beanies_rules()
    out["quests"] = tasks()
    from sim.home.campaign.collars import chapters
    out["class_chapters"] = chapters()
    from sim.home.campaign.story import destinations, finishable, rules as story_rules
    out["chapters"] = list(destinations())
    out["story_dialogs"] = finishable()
    out["story_rules"] = story_rules()
    out["slots"] = SLOTS
    out["grant_diseases"] = sorted(set(data["disorders"]) | set(data["diseases"]["all_disorders"]))
    out["skills"] = {k: sorted({v[2:] for (_, prefix), names in data["classes"].items()
                               if prefix == k for v in names}) for k in ("A/", "P/")}
    return out
