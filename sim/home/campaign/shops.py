"""House shops. Independent stock projection from ordered GON definitions."""
from collections import Counter, defaultdict
from copy import deepcopy
from functools import lru_cache
from math import floor
import re
import struct

from sim.home.core.catalog import DATA, STATS, catalog, fields
from sim.home.core.state import require

SLOTS = ("weapon", "head", "face", "neck", "trinket")
KINDS = {1:"item", 15:"furniture", 16:"food", 18:"collar"}


@lru_cache(maxsize=1)
def rules():
    catalog()  # verify the extracted files before use
    items = defaultdict(dict)
    for p in sorted((DATA/"items").glob("*.gon")):
        for f in fields("items/"+p.name):
            if len(f.path) == 2 and f.path[1] in ("kind","rarity","str_aux_initialize"):
                items[f.path[0]][f.path[1]] = f.value
    locked = {f.value for f in fields("locked_content.gon") if f.path[0] == "locked_items"}
    pools = defaultdict(list)
    even = set()
    for file in ("general_pools","scaffolding"):
        for f in fields("item_pools/"+file+".gon"):
            if len(f.path) != 2:
                continue
            key, name = f.path
            if "!autorarity" in key:
                if f.value not in locked:
                    group = key.replace("!autorarity", items[f.value]["rarity"])
                    pools[group].append((f.value,1))
                    even.add(group)
            elif isinstance(name, int):
                pools[key].append((f.value,1))
                even.add(key)
            elif f.value == "auto":
                # The house has no combat chapter. Keep the weighted draw for a singleton.
                if name.startswith("general_"):
                    pools[key].append((name,len(pools[name])))
            elif re.fullmatch(r"[0-9.]+", f.value):
                pools[key].append((name,float(f.value)))
    shops = {}
    for f in fields("shops/tracy_house_shop.gon"):
        shop, section, *path = f.path
        table = shops.setdefault(shop, {"prices":{}, "groups":{}, "counts":defaultdict(list)})
        if section == "item_rarity_costs":
            table["prices"][path[0]] = int(f.value)
        elif section == "item_groups":
            group, kind, field = path
            table["groups"].setdefault(group,{}).setdefault(kind,{})[field] = f.value
        elif section.startswith("breakdown"):
            table["counts"][section].extend([path[0]]*int(f.value))
    return dict(items), dict(pools), even, shops


def offer(kind, name, cost, amount=1, *, rare=False):
    return dict(kind=kind, name=name, cost=cost, amount=amount, rare=rare, sold=False)


def furniture_cost(name, rare=False):
    data = catalog()
    z = data["furniture"][name]["effects"]
    weights = [z.get(k,0) for k in ("Comfort","Stimulation","Appeal","Health")]
    weights.append(4*z.get("Evolution",0))
    cells = Counter(t for _,_,t in data["shapes"][name])
    value = sum(60*max(x,0)+30*min(x,0) for x in weights)
    normal = 2*max(5,floor(1.25*int(value/(3+cells[1]+cells[2])+5*cells[2])+.5))
    return normal*2+100 if rare else normal


def jack(ctx, shop):
    data = catalog()["furniture"]
    names = list(data)
    stock = []
    for _ in range(6):
        for _ in range(21):
            ctx.r.word()  # mandatory group
            candidates = names.copy()
            for j in range(len(candidates)):
                i = ctx.r.pick(range(j,len(candidates)))
                candidates[j], candidates[i] = candidates[i], candidates[j]
                item = candidates[j]
                if not data[item].get("special"):
                    break
            rare = ctx.r.roll(1-.99**shop.get("jack_rare_level",0))
            if not any(o["name"] == item for o in stock):
                break
        stock.append(offer("furniture", item, furniture_cost(item,rare), rare=rare))
    return stock[:2+shop.get("jack_level",0)]


def pool_pick(r, pool, luck):
    _, pools, even, _ = rules()
    while pool in pools:
        entries = pools[pool]
        if pool in even or not luck:
            pool = r.weighted(entries)
        else:
            # 96E980. The first value is drawn even with integer luck.
            first = r.u()
            use_first = r.roll(luck%1)
            value = max(first if use_first else 0., r.u()**(1/(1+floor(luck))))
            left = value*sum(w for _,w in entries)
            for pool, weight in entries:
                left -= weight
                if left <= 0:
                    break
    return pool


def item_instance(ctx, name):
    item = catalog()["equipment"][name]
    bounds = item.get("durability", [-1])
    durability = bounds[0] if len(bounds) == 1 else ctx.r.pick(range(bounds[0], bounds[1]+1))
    mode = rules()[0][name].get("str_aux_initialize")
    value = ""
    if mode == "random_seed":
        value = str(ctx.r.word())
    elif mode == "random_stat":
        value = ctx.r.pick(STATS)
    elif mode:
        ctx.assume("item_aux")
    return dict(durability=durability, aux=item.get("aux",0), str_aux=value)


def read_item(blob, pos):
    from sim.home.core.strings import string_at
    require(0<=pos<=len(blob)-5,"装备记录头截断")
    version, present = struct.unpack_from("<IB", blob, pos)
    require(version == 5 and present in (0,1), "不支持的装备记录")
    pos += 5
    if not present:
        return None, pos
    name, pos = string_at(blob, pos)
    tag, pos = string_at(blob, pos)
    require(pos+18<=len(blob),"装备实例尾部截断")
    durability,aux,flags,_,chapter,status = struct.unpack_from("<iiIibB",blob,pos)
    item = dict(name=name,durability=durability,aux=aux,str_aux=tag)
    if catalog()["equipment"].get(name,{}).get("quest_item"):
        item.update(item_flags=flags,chapter_id=chapter,status=status)
    else:
        if status:
            item["status"] = status
        if flags & ~6:
            item["item_flags"] = flags
    return item,pos+18


def tracy(ctx, shop, weekday):
    level = tracy_level(shop)
    items, _, _, tables = rules()
    key = "TracyHouseShop"+("SpecialDay" if weekday == 6 else "")
    table = tables[key]
    breakdown = ("breakdown","breakdown2","breakdown3","breakdown4")[min(3,level//5)]
    luck = min(5.,level*.25)
    stock, r = [], ctx.r
    for group in table["counts"][breakdown]:
        choices = table["groups"][group]
        for attempt in range(21):
            kind = r.weighted((k,float(v.get("weight",1))) for k,v in choices.items())
            config = choices[kind]
            if kind == "Food":
                row = offer("food","",int(config["cost"]),int(config["amount"]))
                break
            slot = r.pick(SLOTS)
            for i in range(23):
                name = pool_pick(r,config["pool"],luck)
                if items[name]["kind"] == slot:
                    break
            row = offer("item", name, table["prices"][items[name]["rarity"]])
            row.update(item_instance(ctx, name))
            ctx.log("shop_roll", group=group, slot=slot, attempts=i+1, item=name, retry=attempt)
            if all(o["name"] != name for o in stock):
                break
        stock.append(row)
    extras = shop["specials"]
    r.shuffle(extras)
    if extras:
        stock = stock[:5]
        stock.append(dict(extras[-1],sold=False))
    return stock


def refresh(ctx, weekday):
    shop = ctx.s.get("shops")
    if not shop:
        return
    ctx.assume("shops")
    if weekday == 0 or len(shop["jack"]) != 2+shop.get("jack_level",0):
        ctx.phase("jack")
        shop["jack"] = jack(ctx, shop)
        ctx.log("stock", shop="jack", offers=deepcopy(shop["jack"]))
    ctx.phase("tracy")
    shop["tracy"] = tracy(ctx, shop, weekday)
    ctx.log("stock", shop="tracy", offers=deepcopy(shop["tracy"]), level=tracy_level(shop))
    from .collars import refresh as roll_collars
    roll_collars(ctx)


def buy(ctx, command):
    s = ctx.s
    store = command["shop"]
    index = command["index"]
    require(s.get("shops") and store in ("tracy","jack"), "未启用此商店")
    stock = s["shops"][store]
    require(type(index) is int and 0 <= index < len(stock), "货架编号无效")
    row = stock[index]
    require(not row["sold"] and s["coins"] >= row["cost"], "已售出或金币不足")
    s["coins"] -= row["cost"]
    row["sold"] = True
    if store=="tracy" and row.get("serial"):
        pool = s["shops"]["specials"]
        pool[:] = [x for x in pool if x.get("serial") != row["serial"]]
    if row["kind"] == "food":
        s["food"] += row["amount"]
    elif row["kind"] == "collar":
        from .collars import add
        add(ctx)
    else:
        bag = s["inventory"] if row["kind"] == "furniture" else s.setdefault("supplies",{})
        if row["rare"]:
            bag = s.setdefault("rare_furniture",{})
        bag[row["name"]] = bag.get(row["name"],0)+1
        if row["kind"] == "item":
            s.setdefault("supply_items", []).append({k:row[k] for k in ("name","durability","aux","str_aux","status","item_flags","chapter_id") if k in row})


@lru_cache(maxsize=1)
def tracy_tasks():
    tasks = defaultdict(dict)
    idols = []
    for f in fields("npc_favor_unlocks.gon"):
        if f.path[0] == "tracy_idols":
            idols.append(f.value)
        if f.path[0] == "Tracy":
            tasks[f.path[1]][f.path[-1]] = f.value
    return [dict(id=k,kind=v["type"],cost=int(v["cost"]),age=int(v["required_age"]),
                 target=int(v["favor"]),upgrade=int(v.get("shop_level_up",0))) for k,v in tasks.items() if "type" in v], idols


def tracy_level(shop):
    # Old JSON lacked an explicit level. Preserve the legacy initial estimate once.
    return shop.get("tracy_level",min(20,len(shop["specials"])))


def tracy_index(shop):
    tasks = tracy_tasks()[0]
    if "tracy_task" not in shop:
        return min(len(tasks)-1,len(shop["specials"]))
    return next(i for i,t in enumerate(tasks) if t["id"]==shop["tracy_task"])


@lru_cache(maxsize=1)
def tracy_dialogs():
    return tuple(f.value for f in fields("npc_scripts/tracy_progression.gon")
                 if f.path[:3]==("sequences","tracy_max_repeating","do_random_sequence"))


def reward(ctx, cat=None, *, recorded=False):
    shop = ctx.s.get("shops")
    require(shop, "未开启商店")
    tasks, idols = tracy_tasks()
    i = tracy_index(shop)
    task = tasks[i]
    if cat is not None:
        require(cat["age"] >= task["age"], "未达到特蕾茜的任务年龄")
    if cat is not None or recorded:
        shop["favor"] = shop.get("favor",0)+1
        if shop["favor"] < task["target"]:
            return
    shop["favor"] = 0
    name = task["kind"]
    if task["id"]=="tracy_max_repeating":
        ctx.log("dialog_choice",task=task["id"],index=ctx.r.pick(range(1,len(tracy_dialogs())+1)))
    if name=="bonus_rare_item":
        item = pool_pick(ctx.r,"tracy_houseshop_bonusrare",0.)
        row = offer("item",item,task["cost"])
        row.update(item_instance(ctx,item),bonus_rare=True)
        ctx.assume("tracy_max")
    else:
        if name=="random_unique_idol":
            if not shop.get("idols"):
                shop["idols"] = ctx.r.shuffle(idols.copy())
            taken = sum(t["kind"]=="random_unique_idol" for t in tasks[:i])
            name = shop["idols"][-1-taken]
        row = offer("collar","",task["cost"]) if name=="blankcollar" else offer("furniture",name,task["cost"])
    shop["tracy_level"] = tracy_level(shop)+task["upgrade"]
    shop["tracy_task"] = tasks[min(i+1,len(tasks)-1)]["id"]
    extras = shop["specials"]
    shop["special_serial"] = shop.get("special_serial",max((x.get("serial",0) for x in extras),default=0))+1
    row["serial"] = shop["special_serial"]
    previous = next((j for j,x in enumerate(extras) if x.get("bonus_rare")),None)
    if row.get("bonus_rare") and previous is not None:
        extras[previous] = row
    else:
        extras.append(row)
    from .progress import advance
    advance(ctx,task=task["id"])
    ctx.log("tracy_reward",task=task["id"],offer=deepcopy(row))


def validate_shops(shop):
    require(isinstance(shop,dict), "商店格式无效")
    require(type(shop.get("favor",0)) is int and 0<=shop.get("favor",0)<=10000, "特蕾茜进度无效")
    if "tracy_task" in shop:
        require(shop["tracy_task"] in {v["id"] for v in tracy_tasks()[0]}, "未知补给店任务")
    if "idols" in shop:
        order = shop["idols"]
        require(isinstance(order,list) and all(type(k) is str for k in order)
                and sorted(order)==sorted(tracy_tasks()[1]), "神像候选顺序无效")
    for key, cap in (("tracy_level",20),("special_serial",2**31-1),("jack_level",4),("jack_rare_level",10000),("class_count",100)):
        require(type(shop.get(key,0)) is int and 0 <= shop.get(key,0) <= cap, "商店等级超范围")
    for k in ("jack","tracy","specials"):
        rows = shop[k]
        require(isinstance(rows,list) and len(rows) <= (100 if k=="specials" else 6), "货架超出容量")
        for row in rows:
            require(isinstance(row,dict) and row["kind"] in KINDS.values() and type(row["name"]) is str
                    and type(row["rare"]) is bool and type(row["sold"]) is bool and
                    all(type(row[j]) is int and 0 <= row[j] <= 10**6 for j in ("cost","amount")),
                    "商品格式无效")
            if "serial" in row:
                require(type(row["serial"]) is int and 0<row["serial"]<=shop.get("special_serial",2**31-1),
                        "特别商品编号异常")
            if row["kind"] == "furniture":
                require(row["name"] in catalog()["furniture"], "未识别的商店家具")


def read_stock(blob, pos, *, recovery=False):
    """v4 product vectors in NPC v43/v45. Keep the ID shared by the shelf and pool."""
    from sim.home.core.strings import string_at
    require(pos+8 <= len(blob),"货架长度截断")
    count, = struct.unpack_from("<Q",blob,pos)
    pos += 8
    require(count<=100, "货架商品数异常")
    rows = []
    for _ in range(count):
        require(pos+20 <= len(blob),"商品记录截断")
        version, kind, index, cost, left = struct.unpack_from("<5i",blob,pos)
        require(version==4 and (kind in (1,16,17) if recovery else kind in KINDS) and left in (0,1),"商品版本或类型异常")
        name, pos = string_at(blob,pos+20)
        require(pos+9<=len(blob),"商品数值截断")
        value, = struct.unpack_from("<i",blob,pos)
        item, pos = read_item(blob,pos+4)
        require(pos+6<=len(blob),"商品编号截断")
        serial, = struct.unpack_from("<i",blob,pos+2)
        pos += 6
        row = offer("coins" if kind==17 else KINDS[kind],name,cost,value if kind in (16,17) else 1,rare=kind==15 and bool(value))
        if kind==1:
            require(item and item["name"]==name,"货架与物品记录不符")
            row.update(item)
            if value==-101:
                row["bonus_rare"] = True
        if serial:
            row["serial"] = serial
        row["sold"] = not left
        rows.append(row)
    return rows,pos


def import_shops(blob, prefix=None, *, story_state=None):
    from .quests import decode_prefix
    records,pos = prefix or decode_prefix(blob)
    jack_rows,pos = read_stock(blob,pos)
    tracy_rows,pos = read_stock(blob,pos)
    recovered,pos = read_stock(blob,pos,recovery=True)
    specials,pos = read_stock(blob,pos)
    require(pos+5<=len(blob),"特别商品计数截断")
    serial, = struct.unpack_from("<i",blob,pos+1)
    from sim.home.core.strings import names
    extra, next_pos = names(blob,pos+5)
    order = []
    if story_state is not None or next_pos<len(blob):
        from .story import from_blob, install
        state,props = story_state or (None,{})
        from .recovery import empty
        box = empty()
        require(blob[pos] in (0,1),"回收对话标记无效")
        box.update(level=records[6]["upgrades"],stock=recovered,fresh=bool(blob[pos]))
        from .beanies import empty as new_missions
        missions = new_missions()
        story,order,adventures,counter,donors = from_blob(blob,next_pos,props,records,box,missions)
        if state is not None:
            install(state,story)
            state["sidequests"] = missions
            state["recovery"] = box
            state["adventures"] = adventures
            state["special_stray_counter"] = counter
            if donors:
                state["stray_donors"] = donors
    return dict(collar_classes=extra,jack=jack_rows,jack_level=records[4]["upgrades"],tracy=tracy_rows,
                favor=records[5]["favor"],tracy_level=records[5]["upgrades"],tracy_task=records[5]["task"],
                specials=specials,special_serial=serial,**({"idols":order} if order else {}))
