"""JSON state. IDs increase across births, discarded candidates and visitors."""
from collections import Counter
from math import isfinite
from functools import lru_cache

from .catalog import BUILD, SLOTS, catalog, kind
from .randoms import initial
from sim.home.household.equipment import loadout

SCHEMA = "mewkit.home/1"
MAIN = "Floor1_Large"
OPTIONS = {"grant_on_return": False, "visitors": "off", "weather": False,
           "poop_next_morning": True, "bulldozer": True, "boss_speed": 0}
EXTRA = {"AutoFeedCat", "GayStrayChance", "SpecialStrayChance", "GuaranteeInheritAbility",
         "NoBirthDefects"} | {"Inherit"+name for name in (
             "StatFavorMom", "StatFavorDad", "StatFavorBest", "AbilityFavorMom",
             "AbilityFavorDad", "AbilityFavorClass", "PassiveFavorMom", "PassiveFavorDad",
             "PassiveFavorClass", "AbilityChance", "SecondAbilityChance", "PassiveChance",
             "DisorderChance", "PieceFavorMutation")}


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def number(x, lo=-10000, hi=10000):
    return type(x) in (int, float) and lo <= x <= hi and isfinite(x)


def blank(seed=42):
    from sim.home.campaign.quests import new_quests, new_tutorial
    from sim.home.campaign.gifts import defaults
    from sim.home.campaign.recovery import empty as empty_recovery
    from sim.home.campaign.storage import empty
    from sim.home.campaign.story import blank_story
    return {"schema": SCHEMA, "build": BUILD, "day": 1, "adventures": 0, "rng": initial(seed),
            "house": "House1", "upgrades": ["Default"], "rooms": {MAIN: room()},
            "food": 30, "base_storage": 100, "coins": 0, "inventory": {},
            "frank": {"index": 0, "favor": 0, "pending": []}, "npc": {},
            "recovery":empty_recovery(), "locker":empty(), "story":blank_story(),"npc_access":defaults(), "quests":new_quests(), "catinfo_flags":[], "jack_tutorial":new_tutorial(),
            "cats": [], "pedigree": {}, "last_id": 0, "graveyard": [],
            "actions": [], "options": OPTIONS.copy(), "unlocked": [], "classes": [],
            "mercy_allowed": True, "min_strays_tomorrow": 1, "special_stray_counter": -1,
            "generated_mercy_strays_today": False,
            "weather": "None", "boss_days": None, "census": None}


def room():
    return {"items": [], "effects": {}, "waste": 0}


def add_cat(s, *, parents=(), name=None, **values):
    s["last_id"] += 1
    i = s["last_id"]
    cat = {"id": i, "name": name or f"猫 {i}", "room": MAIN, "age": 3, "frozen": False,
           "stage": 0, "sex": 0, "pref": values.get("sex", 0), "libido": .5, "orientation": .05,
           "fertility": 1., "aggression": .25, "lover": -1, "bond": 0., "rival": -1,
           "hostility": 0., "hungry": False, "food_multiplier": 1., "injuries": [0]*16,
           "stats": [5]*7, "bonus": [0]*7, "parts": {}, "scars": {}, "equipment": {}, "equipped_items": {}, "active": [], "passive": [],
           "diseases": [], "levels": {}, "retired": False, "blocked": False,
           "job": "Colorless", "expedition_level": 0, "voice": None, "pitch": 1., "f": 0., "away": False, "effects": {}}
    require(not {"id", "parents"}.intersection(values), "不能覆盖个体编号")
    cat.update(values)
    s["pedigree"][str(i)] = list(parents)
    s["cats"].append(cat)
    return cat


def upgrade(s, key):
    definition = catalog()["upgrades"][key]
    if key in s["upgrades"]:
        return
    require(definition.get("prereq") in s["upgrades"], "扩建前置条件不满足")
    if "set_house" in definition:
        s["house"] = definition["set_house"]
    if "unlock_room" in definition:
        s["rooms"][definition["unlock_room"]] = room()
    s["upgrades"].append(key)


def demo(seed=42):
    s = blank(seed)
    from sim.home.campaign.shops import offer
    s.update(classes=["Fighter","Hunter","Mage","Tank","Medic","Thief"],
             day=11, food=88, auto_admit=True, coins=120,
             shops=dict(jack=[], tracy=[], tracy_level=1, tracy_task="tracy_blankcollar1",
                        special_serial=1, specials=[dict(offer("furniture","special_foodbox",100),serial=1)]))
    s["options"]["visitors"] = "model"
    s["options"]["weather"] = True
    upgrade(s, "SmallHouse_Attic")
    s["frank"]["index"] = 1
    s["rooms"][MAIN]["items"] = ["special_stimulationidol", "special_comfortidol",
                                  "special_stimulationidol", "special_litterbox"]
    s["rooms"]["Attic"]["items"] = ["special_healthidol", "special_evolutionidol",
                                    "special_appealidol"]
    s["inventory"] = {"special_sexed": 1, "special_bottlecap": 1, "special_foodbox": 1}
    names = ["麦芽", "阿栗", "薄荷", "豆包", "琥珀", "小葱", "梅子", "青团"]
    for i, name in enumerate(names):
        c = add_cat(s, name=name, room=MAIN if i < 4 else "Attic", sex=i % 2,
                    age=3+i, libido=.76+i*.02, fertility=1.1, aggression=.14,
                    stats=[7 if (i+j) % 2 else 4+(i*j)%4 for j in range(7)],
                    active=[["BLOCK", "BRACE", "REST", "ROLL"][i%4]])
        c["stats"][5] = 7 if i < 4 else 6
    s["cats"][0]["parts"] = {"head": 759}
    s["cats"][4]["diseases"] = ["OCD"]
    s["cats"][5]["injuries"][0] = 1
    return s


def kinship(s):
    family = s["pedigree"]

    @lru_cache(None)
    def phi(a, b):
        if a > b:
            return phi(b, a)
        p = family.get(str(b), [])
        if a == b:
            return (1+phi(*p))/2 if p else .5
        return (phi(a, p[0])+phi(a, p[1]))/2 if p else 0.
    return phi


def modifiers(cat):
    data = catalog()
    traits = [data["disorders"].get(k) for k in cat["diseases"]]
    unique = {(kind(k), v) for k, v in cat["parts"].items() if k != "palette"}
    traits += [data["parts"][k].get(v) for k, v in sorted(unique)]
    return [t for t in traits if t]


def injury_stats(slots):
    delta = [0]*7
    for count, injury in zip(slots, catalog()["injuries"]):
        if count:
            delta = [a+count*b for a,b in zip(delta, injury["stats"])]
    return delta


def stats(cat, *, gear=None):
    job = catalog()["jobs"][cat.get("job", "Colorless")]
    values = [a+b+c for a, b, c in zip(cat["stats"], cat["bonus"], job, strict=True)]
    if gear is not None or cat.get("equipment") or any(k in catalog()["loadout_rules"] for k in cat["passive"]):
        values = [a+b for a,b in zip(values, (gear or loadout(cat))["delta"])]
    penalty = 2*young(cat) + int(cat["hungry"])
    if penalty:
        values = [x-penalty for x in values]
    if any(cat["injuries"]):
        values = [a+b for a,b in zip(values, injury_stats(cat["injuries"]))]
    for mod in modifiers(cat):
        values = [a+b for a, b in zip(values, mod["stats"])]
    for name in cat["passive"]:
        level = str(cat["levels"].get(name, 1))
        change = catalog()["passive_stats"].get(name, {}).get(level)
        if change:
            values = [a+b for a,b in zip(values, change)]
    if "BAREMINIMUM" in cat["passive"]:
        floor = 7 if cat["levels"].get("BAREMINIMUM") == 2 else 5
        values = [max(floor, x) for x in values]
    return values


def young(cat):
    return cat["age"] <= 1 or any(m["permanent"] for m in modifiers(cat))


def room_order(s):
    # Historical runs agree best with upstairs rooms before the attic.
    return sorted(s["rooms"], key=lambda k: (k == "Attic", k.startswith("Basement"), k))


def residents(s, room_id=None):
    return [c for c in s["cats"] if not c["away"] and (not room_id or c["room"] == room_id)]


def effects(s, room_id):
    r, data = s["rooms"][room_id], catalog()
    rare = set(r.get("rare_indices", []))
    rows = []
    for i,k in enumerate(r["items"]):
        values = data["furniture"][k]["effects"]
        if i in rare:
            rows.append(("rare", k, {field:2*v for field,v in values.items()}))
        else:
            rows.append(("item", k, values))
    if r["waste"]:
        rows.append(("waste", "poop", {k: v*r["waste"] for k, v in data["furniture"]["poop"]["effects"].items()}))
    rows.append(("override", room_id, r["effects"]))
    cats = residents(s, room_id)
    for c in cats:
        for item in [c["effects"], *(m["room"] for m in modifiers(c))]:
            if item:
                rows.append(("cat", c["id"], item))
    z = Counter()
    for _, _, e in rows:
        z.update(e)
        z["H+"] += max(0, e.get("Health", 0))
        z["H-"] += max(0, -e.get("Health", 0))
        z["Guarantees"] += int("GuaranteeInheritAbility" in e)
        z["NoDefectRoll"] += int("NoBirthDefects" in e)
    # +6C counts the attached room objects, even before an old body decays.
    z["bodies"] = sum(g["room"] == room_id for g in s["graveyard"])
    z["count"] = len(cats) + z["bodies"]
    crowding = max(0, z["count"]-4)
    z["net"] = z["Comfort"]-crowding
    z["k"] = 1-.1*crowding+.1*z["Comfort"]
    return z, rows


def validate(s):
    d = catalog()
    require(s["schema"] == SCHEMA and s["build"] == BUILD, "场景版本不匹配")
    from .randoms import Stream
    require(type(s["rng"]["draws"]) is int and s["rng"]["draws"] >= 0, "随机游标无效")
    Stream(s["rng"])
    require(type(s.get("aux_derived", False)) is bool and
            (not s.get("aux_derived") or "rng_aux" in s), "次流来源标记无效")
    if "rng_aux" in s:
        require(type(s["rng_aux"]["draws"]) is int and s["rng_aux"]["draws"] >= 0, "次游标无效")
        Stream(s["rng_aux"])
    require(type(s["adventures"]) is int and 0 <= s["adventures"] <= 10**6, "冒险次数无效")
    require(s["boss_days"] is None or type(s["boss_days"]) is int and s["boss_days"] >= 0, "倒计时无效")
    require(type(s.get("boss_difficulty",-1)) is int and -1<=s.get("boss_difficulty",-1)<=2**31-2,"首领难度无效")
    require(s.get("interstitials","off") in ("off","on","shuffle"), "过场选项无效")
    require(type(s.get("auto_admit", False)) is bool, "接纳选项无效")
    require(isinstance(s.get("stray_donors",[]),list) and
            all(type(i) is int and i>0 for i in s.get("stray_donors",[])),"来猫来源编号无效")
    for k in ("mercy_allowed", "generated_mercy_strays_today"):
        require(type(s.get(k, False)) is bool, "来猫保底开关无效")
    for k, low in (("min_strays_tomorrow", 0), ("special_stray_counter", -1)):
        require(type(s.get(k, low)) is int and low <= s.get(k, low) <= 2**31-1, "来猫计数无效")
    bodies = s["graveyard"]
    require(isinstance(bodies,list) and all(isinstance(g,dict) and type(g.get("id")) is int
            and g["id"] > 0 and type(g.get("day")) is int and type(g.get("room")) is str
            and g["room"] in s["rooms"] for g in bodies)
            and len({g["id"] for g in bodies}) == len(bodies), "遗体编号、日期或房间无效")
    returns = s.get("dawn_retirements", [])
    require(isinstance(returns,list) and len(returns) <= 1000 and all(type(i) is int and i>0 for i in returns)
            and len(set(returns)) == len(returns), "次晨归队编号无效")
    history = s.get("name_history", [])
    require(isinstance(history, list) and len(history) <= 500 and
            all(type(i) is int and i >= 0 for i in history), "姓名历史无效")
    require(type(s.get("morning_prefix", False)) is bool, "晨档开关类型错误")
    require(type(s["weather"]) is str and 0 <= s["options"]["boss_speed"] <= 100, "日期规则无效")
    require(isinstance(s["actions"], list) and all(isinstance(a, dict) and
            type(a["day"]) is int and a["day"] >= s["day"] and type(a["op"]) is str
            for a in s["actions"]), "行动表必须包含未过期的整数 day 和操作 op")
    require(all(k in d["upgrades"] for k in s["upgrades"]), "未识别的扩建 ID")
    require(type(s["frank"]["index"]) is int and 0 <= s["frank"]["index"] <= len(d["frank"])
            and type(s["frank"]["favor"]) is int and s["frank"]["favor"] >= 0, "Frank 进度无效")
    require(isinstance(s["frank"]["pending"],list) and all(
        isinstance(key,str) and key in d["upgrades"] for key in s["frank"]["pending"]), "待扩建列表无效")
    require(s["house"] in d["limits"] and MAIN in s["rooms"], "房型或主房无效")
    require(type(s["day"]) is int and s["day"] >= 0, "日号无效")
    require(all(type(s[k]) is int and 0 <= s[k] <= 10**9 for k in
                ("last_id", "coins", "food", "base_storage")), "数量无效")
    require(s["census"] is None or type(s["census"]) is int and s["census"] >= 0, "居民计数无效")
    require(set(s["options"]) == set(OPTIONS) and s["options"]["visitors"] in ("off", "model"),
            "场景参数不支持")
    for k, v in OPTIONS.items():
        require(type(s["options"][k]) is type(v), "开关类型错误 "+k)
    keys = EXTRA | {k for item in d["furniture"].values() for k in item["effects"]}
    def check_effects(e):
        require(e.keys() <= keys and all(number(v, -1000, 1000) for v in e.values()), "非法房效")
    for k, r in s["rooms"].items():
        require(k in ({"Attic"} | (set(d["rooms"])-{"SmallAttic", "LargeAttic"})), "未知房间")
        check_effects(r["effects"])
        require(type(r["waste"]) is int and 0 <= r["waste"] <= 24*24, "排便计数无效")
        require(len(r["items"]) <= 512 and all(i in d["furniture"] and not
                d["furniture"][i].get("removed") for i in r["items"]), "未知、已删除或过多家具")
        rare = r.get("rare_indices", [])
        require(isinstance(rare,list) and all(type(i) is int and 0 <= i < len(r["items"])
                and d["furniture"][r["items"][i]].get("can_be_rare",True) for i in rare)
                and len(set(rare))==len(rare), "稀有家具编号无效")
        cells = r.get("waste_cells",[])
        require(isinstance(cells,list) and len(cells)<=r["waste"] and all(isinstance(p,list)
                and len(p)==2 and all(type(v) is int for v in p) for p in cells), "排便坐标无效")
        if "anchors" in r:
            from sim.home.furniture.layout import plan_layout
            require(r["anchors"] is not None and plan_layout(s, k, r["anchors"])["fits"], "房间坐标不满足支撑条件")
    if s.get("progress") is not None:
        from sim.home.campaign.progress import check_progress
        check_progress(s["progress"])
    if s.get("shops") is not None:
        from sim.home.campaign.shops import validate_shops
        validate_shops(s["shops"])
    from sim.home.campaign.collars import check as check_collars
    check_collars(s)
    for key in ("supplies","rare_furniture"):
        storage = s.get(key,{})
        require(isinstance(storage,dict) and all(type(v) is int and v >= 0 for v in storage.values()),
                "商品库存无效")
    require(all(i in d["furniture"] and d["furniture"][i].get("can_be_rare", True)
                for i in s.get("rare_furniture", {})), "未识别或不可稀有化的家具")
    def valid_item(rec):
        return (isinstance(rec,dict) and type(rec.get("name")) is str and rec["name"] in d["equipment"]
                and type(rec.get("durability",-1)) is int and type(rec.get("aux",0)) is int
                and type(rec.get("str_aux","")) is str
                and type(rec.get("status",0)) is int and 0<=rec.get("status",0)<=255
                and type(rec.get("item_flags",0)) is int and 0<=rec.get("item_flags",0)<2**32
                and type(rec.get("chapter_id",-1)) is int and -1<=rec.get("chapter_id",-1)<=127)
    from sim.home.campaign.storage import check as check_locker, check_record
    check_locker(s,valid_item)
    bag = s.get("supply_items", [])
    require(isinstance(bag,list) and all(map(valid_item,bag)) and all(
        count <= s.get("supplies",{}).get(name,0) for name,count in Counter(v["name"] for v in bag).items()),
        "补给实例与库存计数不符")
    source = s.get("source", {})
    require(isinstance(source, dict), "场景来源格式错误")
    if "next_delivery" in s:
        items = s["next_delivery"]
        require("next_layout" in s and isinstance(items,list) and all(type(i) is str
                and i in d["furniture"] and not d["furniture"][i].get("removed") for i in items),
                "新增家具清单或布局无效")
    from sim.home.campaign.story import check as check_story
    check_story(s)
    from sim.home.campaign.quests import check
    check(s)
    require(type(s.get("jack_gift_claimed",False)) is bool, "杰克领奖标志无效")
    for placed in (source.get("placements_at_import", []), s.get("placements",[]), s.get("next_layout",[])):
        require(isinstance(placed,list) and all(isinstance(p,list) and len(p)==6
                and type(p[1]) is str and p[1] in d["furniture"] and not d["furniture"][p[1]].get("removed")
                and type(p[2]) is str and p[2] in s["rooms"] and type(p[3]) is int and type(p[4]) is int
                for p in placed), "家具坐标或房间异常")
    for k, n in s["inventory"].items():
        require(k in d["furniture"] and type(n) is int and n >= 0, "家具库存无效")
    require(len(s["cats"]) <= 1000 and len(s["actions"]) <= 10000, "场景过大")
    ids = {g["id"] for g in bodies}
    for key, parents in s["pedigree"].items():
        require(0 < int(key) <= s["last_id"] and len(parents) in (0, 2) and
                all(0 < p < int(key) and str(p) in s["pedigree"] for p in parents), "谱系不完整或循环")
    for c in s["cats"]:
        require(isinstance(c.get("boss_history",[]),list) and all(type(i) is int and 0<=i<=255
                for i in c.get("boss_history",[])), "首领履历无效")
        if "best_run" in c:
            check_record(c["best_run"])
        require(type(c.get("boss_eligible", False)) is bool, "首领日资格无效")
        i = c["id"]
        require(type(c.get("pending", False)) is bool and (not c.get("pending") or c["away"]), "访客状态无效")
        require(type(i) is int and str(i) in s["pedigree"] and i not in ids, "个体编号无效或重复")
        ids.add(i)
        require(isinstance(c["name"], str) and all(type(c[k]) is bool for k in
                ("frozen", "blocked", "retired", "hungry", "away")), "个体标志无效")
        if "frozen_day" in c:
            require(c["frozen"] and type(c["frozen_day"]) is int and
                    c["frozen_day"] != -1 and c["frozen_day"] <= s["day"], "冻结日无效")
        require(all(type(c[k]) is int for k in ("lover", "rival")), "关系编号无效")
        require(c.get("job", "Colorless") in d["jobs"], "未知职业")
        require(type(c.get("expedition_level",0)) is int and 0<=c.get("expedition_level",0)<2**31,
                "出征等级无效")
        require(isinstance(c.get("equipment", {}), dict) and all(
            isinstance(item, str) and item in d["equipment"] and d["equipment"][item]["kind"] == slot
            for slot,item in c.get("equipment", {}).items()), "未知装备或槽位不符")
        require(isinstance(c.get("equipped_items",{}),dict) and all(valid_item(v) and
                c.get("equipment",{}).get(k)==v["name"] for k,v in c.get("equipped_items",{}).items()),
                "装备实例与槽位不符")
        if "cell" in c:
            require(isinstance(c["cell"],list) and len(c["cell"])==2 and
                    all(type(n) is int for n in c["cell"]), "位置须为整数格坐标")
        require(type(c.get("facing",1)) is int and c.get("facing",1) in (-1,1), "朝向必须为 -1 或 1")
        require(c["room"] in s["rooms"], "猫的房间不存在")
        require(c["sex"] in (0, 1, 2) and c["pref"] in (0, 1, 2) and
                c["stage"] in (0, 1, 2) and type(c["age"]) is int and c["age"] >= 0, "基础状态无效")
        require(len(c["stats"]) == 7 and all(type(v) is int and 1 <= v <= 7 for v in c["stats"]),
                "遗传底值需要七个 1–7 整数")
        require(len(c["bonus"]) == 7 and all(number(v) for v in c["bonus"]), "属性增量无效")
        for k in ("orientation", "bond", "hostility", "aggression", "f", "libido", "fertility", "food_multiplier"):
            require(number(c[k], 0, 100 if k in ("libido", "fertility", "food_multiplier") else 1), "数值越界 "+k)
        require(len(c["injuries"]) == 16 and all(type(v) is int and v >= 0 for v in c["injuries"]), "伤病槽无效")
        for k, cap in (("active", 4), ("passive", 2), ("diseases", 2)):
            require(len(c[k]) <= cap and all(isinstance(v, str) and v and v == v.upper() for v in c[k]),
                    "槽位超出上限或名称未大写 "+k)
        require(type(c.get("disease_gap", False)) is bool and
                (not c.get("disease_gap") or len(c["diseases"]) == 1), "疾病槽空位标记无效")
        require(isinstance(c.get("scars", {}), dict) and all(
            k in SLOTS[1:] and type(v) is int and v > 0 for k,v in c.get("scars", {}).items()), "疤痕部位或编号无效")
        for slot, v in c["parts"].items():
            require(type(v) is int and (slot == "palette" and 0 <= v <= 49 or
                    slot in (*SLOTS,"palette") and v in d["visitor_ids"].get(kind(slot),()) or
                    slot in SLOTS and (-2 <= v <= 250 or v in d["parts"][kind(slot)])), "未知部位或编号")
        check_effects(c["effects"])
    if s.get("sidequests",{}).get("active"):
        from sim.home.campaign.beanies import copies, instance, target_of
        for key in s["sidequests"]["active"]:
            for ref in copies(s,key):
                target_of(s["sidequests"],key,instance(ref))
    return s
