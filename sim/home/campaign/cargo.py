"""Ordinary adventure settlement, upstream of storage and OrganGrinder. See chapter 33."""
from copy import deepcopy
from sim.home.core.catalog import catalog, EQUIPMENT
from sim.home.core.state import require, validate
from .storage import empty, store, capacity, quest_item
from .recovery import equipment
from sim.home.furniture.furnishings import bag
from .beanies import sample


def instance(raw):
    item = equipment(raw)
    if isinstance(raw,str) or "aux" not in raw:
        item["aux"] = catalog()["equipment"][item["name"]].get("aux",0)
    return item


def wear(ctx,item,forced,**source):
    data = catalog()["equipment"][item["name"]]
    before = item.copy()
    for field in ("aux","str_aux","durability"):
        key = "reset_"+field+"_on_store"
        if key in data:
            item[field] = data[key]
    flags = item.get("item_flags",0)
    old = item["status"]
    legacy = data.get("quest_item") and data.get("legacy_quest")
    if not flags&0x800 and data.get("degrade_after_adventure",not legacy):
        if old==3:
            if forced or ctx.r.roll(.5):
                item["status"] = 5
        else:
            item["status"] = {0:1,1:3,2:3,4:5}.get(old,old)
    if "item_flags" in item:
        item["item_flags"] &= ~0x1800
    ctx.log("cargo_wear",item=item["name"],before=before,after=item.copy(),forced=forced,**source)


def locked(c,item):
    data = catalog()["equipment"][item["name"]]
    flags = item.get("item_flags",0)
    if flags&8 or data.get("force_sticky"):
        return True
    if flags&0x4000 and not flags&16:
        return False
    if data.get("parasite") and "HOST" in c["passive"]:
        return False
    cursed = data.get("cursed") or flags&16
    if cursed and (c["parts"].get("tail")==329 or "BLESSINGOFGLORG" in c["diseases"]
                   or c.get("equipment",{}).get("head")=="BlackCandle"):
        return False
    return bool(cursed or data.get("sticky") or flags&256)


def furniture(ctx,source,rare):
    data = catalog()["furniture"]
    key = sample(ctx.r,list(data),{k for k,v in data.items() if v.get("special")})
    target = bag(ctx.s,rare)
    target[key] = target.get(key,0)+1
    ctx.log("cargo_stored",item=source,destination="furniture",furniture=key,rare=rare)


def deposit(ctx,box,item):
    name = item["name"]
    rule = catalog()["equipment"][name].get("on_store")
    if rule=="become_aux_coins":
        ctx.s["coins"] += item["aux"]
        ctx.log("cargo_stored",item=name,destination="coins",amount=item["aux"])
    elif rule in ("become_furniture","become_rare_furniture"):
        furniture(ctx,name,rule=="become_rare_furniture")
    elif quest_item(item) or len(box["slots"])<capacity(box):
        index = store(box,item)
        ctx.log("cargo_stored",item=name,destination="quest" if quest_item(item) else "storage",index=index)
    else:
        stock = ctx.s.setdefault("supplies",{})
        stock[name] = stock.get(name,0)+1
        ctx.s.setdefault("supply_items",[]).append(item)
        ctx.log("cargo_stored",item=name,destination="supply")


def groups(s,cmd):
    ids = cmd.get("members",[])
    reserve = cmd.get("reserve",[])
    final = cmd.get("exits",[])
    known = {c["id"]:c for c in s["cats"] if not c.get("pending")}
    require(isinstance(ids,list) and all(type(i) is int and i in known for i in ids)
            and len(set(ids))==len(ids),"收尾成员无效或重复")
    require(isinstance(reserve,list) and all(type(i) is int and i in ids for i in reserve)
            and len(set(reserve))==len(reserve),"后备成员无效或重复")
    require(isinstance(final,list),"收尾离队表无效")
    exits = {}
    for row in final:
        require(isinstance(row,dict) and row.keys()<={"id","exit","observed"} and type(row.get("id")) is int
                and row["id"] in ids and row["id"] not in exits and row.get("exit") in ("fled_final","dead_final"),
                "收尾离队成员无效或重复")
        c = known[row["id"]]
        patch = row.get("observed",{})
        require(isinstance(patch,dict) and patch.keys()<={"equipment","equipped_items"}
                and all(isinstance(v,dict) for v in patch.values()),"收尾离队只支持装备与实例观测")
        if "equipment" in patch and "equipped_items" not in patch:
            c["equipped_items"] = {k:v for k,v in c.get("equipped_items",{}).items()
                                   if patch["equipment"].get(k)==v["name"]}
        c.update(deepcopy(patch))
        exits[row["id"]] = row["exit"]
    require(all(known[i]["away"]==(i in exits) for i in ids),"收尾离队成员应仍在外，其余成员需先回家")
    if exits:
        validate(s)
    return [(known[i],i in reserve,exits.get(i)) for i in sorted(ids,key=lambda k:k in reserve)]


def unload(ctx,worn,success,observed_loss):
    items = []
    for c,slot,item,reason in worn:
        # CE580 on ordinary victory and on living escapees at failure only.
        move = success and not reason or not success and reason=="fled_final"
        if not move:
            target = "departed" if reason else "equipped"
        elif success and item.get("item_flags",0)&1:
            # D7B70 -> CE000 clears temporary equipment before successful unloading.
            target = "excluded"
        elif locked(c,item) and not quest_item(item):
            target = "departed" if reason else "equipped"
        elif item.get("item_flags",0)&9:
            target = "excluded"
        elif observed_loss:
            target = "observed_loss"
        else:
            items.append(item)
            target = "backpack" if success else "recovery_pool"
        if target!="equipped":
            del c["equipment"][slot], c["equipped_items"][slot]
        if target!="backpack":
            ctx.log("cargo_stored",item=item["name"],id=c["id"],destination=target)
    return items


def settle(ctx,cmd,success):
    """An explicit failure.items is already the final loss list, before the NPC draw."""
    s = validate(ctx.s)
    box = s.setdefault("locker",empty())
    roster = groups(s,cmd)
    chapter = cmd.get("final_chapter",0)
    require(type(chapter) is int and 0<=chapter<=127,"最终章节无效")
    count = cmd.get("random_furniture",0)
    require(type(count) is int and 0<=count<=1000,"随机家具数量无效")
    require(success or not {"backpack","random_furniture"}.intersection(cmd),"失败不能带回物资")
    if not success:
        require(isinstance(cmd.get("failure"),dict),"出征失败记录无效")
    observed_loss = not success and "items" in cmd["failure"]
    raw = [] if observed_loss else cmd.get("backpack",box["backpack"])
    require(isinstance(raw,list) and len(raw)<=10000,"背包需要装备数组")
    pack = [instance(v) for v in raw]
    worn = []
    for c,reserve,reason in roster:
        for slot in EQUIPMENT:
            if slot in c.get("equipment",{}):
                items = c.setdefault("equipped_items",{})
                item = items[slot] = instance(items.get(slot,c["equipment"][slot]))
                if not reserve:
                    wear(ctx,item,chapter>=4,id=c["id"],slot=slot)
                worn.append((c,slot,item,reason))
    for j,item in enumerate(pack):
        wear(ctx,item,chapter>=4,index=j)
    box["backpack"] = []
    ctx.assume("cargo")
    if success:
        for _ in range(count):
            furniture(ctx,"adventure",False)
    pack.extend(unload(ctx,worn,success,observed_loss))
    if not success:
        if observed_loss:
            return cmd
        return {**cmd,"failure":{**cmd["failure"],"items":pack}}
    for item in pack:
        deposit(ctx,box,item)
