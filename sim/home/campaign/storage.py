"""Butch, personal expedition records and the equipment locker. See chapter 29."""
import struct
from sim.home.core.state import require
from sim.home.core.catalog import catalog


def quest_item(item):
    return catalog()["equipment"].get(item["name"],{}).get("quest_item",False)


def empty():
    return dict(upgrades=0,extra=0,slots={},backpack=[],quest=[],trash=[])


def close_drawer(ctx):
    items = ctx.s.get("locker",{}).get("trash",[])
    if items:
        ctx.log("trash_cleared",count=len(items),items=[v["name"] for v in items])
        items.clear()


def capacity(box):
    return min(400,(3+box["upgrades"])**2+box["extra"])


def summary(s):
    box = s.get("locker",empty())
    limit = capacity(box)
    used = len(box["slots"])
    return dict(capacity=limit,used=used,free=limit-used,upgrades=box["upgrades"],
                extra=box["extra"],backpack=len(box["backpack"]),quest=len(box.get("quest",[])))


def check(s,valid_item):
    box = s.get("locker",empty())
    require(isinstance(box,dict) and empty().keys()-{"quest","trash"}<=box.keys()<=empty().keys()
            and type(box["upgrades"]) is int and 0<=box["upgrades"]<=7
            and type(box["extra"]) is int and 0<=box["extra"]<=2**31-101,
            "仓库升级数据无效")
    slots = box["slots"]
    require(isinstance(slots,dict) and all(type(k) is str and k.isascii() and k.isdigit()
            and len(k)<=3 and 0<=int(k)<capacity(box) and str(int(k))==k and valid_item(item) and not quest_item(item)
            for k,item in slots.items()),"仓库格号或物品无效")
    require(isinstance(box.get("quest",[]),list) and all(valid_item(v) and quest_item(v)
            for v in box.get("quest",[])), "任务物品无效")
    require(isinstance(box.get("trash",[]),list) and all(map(valid_item,box.get("trash",[]))),
            "暂存弃置装备无效")
    require(isinstance(box["backpack"],list) and all(map(valid_item,box["backpack"])),
            "背包物品无效")


def read(tables,record):
    from .shops import read_item
    box = empty()
    box.update(upgrades=tables["properties"].get("house_storage_upgrades",0),extra=record["rep"])
    for src in ("storage","backpack","trash"):
        b = tables["files"].get("inventory_"+src,bytes(4))
        require(len(b)>=4,"库存表截断")
        n, = struct.unpack_from("<I",b)
        require(n<=(len(b)-4)//5,"库存表长度异常")
        ordered = []
        pos = 4
        for _ in range(n):
            item,pos = read_item(b,pos)
            require(pos<=len(b),"库存物品截断")
            if item is None:
                continue
            if src!="storage":
                box[src].append(item)
            else:
                address, = struct.unpack_from("<i",b,pos-6)
                ordered.append((address,item))
        # D11 contains sparse sort keys up to 1016 despite 16 slots. The next
        # snapshot numbers these same items consecutively in ascending key order.
        if ordered:
            for _,item in sorted(ordered,key=lambda x:x[0]):
                if quest_item(item):
                    box["quest"].append(item)
                else:
                    box["slots"][str(len(box["slots"]))] = item
        require(pos==len(b),"库存表尾部异常")
    return box


def store(box,item,slot=None):
    if quest_item(item):
        require(slot is None,"任务物品不占普通格")
        shelf = box.setdefault("quest",[])
        shelf.append(item)
        return len(shelf)-1
    slots = box["slots"]
    if slot is None:
        slot = next((j for j in range(capacity(box)) if str(j) not in slots),None)
    require(slot is not None,"仓库已满")
    require(type(slot) is int and 0<=slot<capacity(box),"仓库格号越界")
    require(str(slot) not in slots,"仓库格已占用")
    slots[str(slot)] = item
    return slot


def discard(ctx,cmd):
    # 21F340. The trash drawer is still part of the inventory, separate from Steven.
    box = ctx.s.setdefault("locker",empty())
    trash = box.setdefault("trash",[])
    op = cmd["op"]
    if op=="restore_item":
        i = cmd.get("index")
        require(type(i) is int and 0<=i<len(trash),"弃置栏编号无效")
        item = trash[i]
        require(item.get("status")!=5,"状态 5 的物品不能取回")
        store(box,item)
        trash.pop(i)
    else:
        require(("slot" in cmd)!=("index" in cmd),"请指定一个普通格或任务索引")
        if "slot" in cmd:
            i = cmd["slot"]
            require(type(i) is int and str(i) in box["slots"],"仓库格为空")
            item = box["slots"].pop(str(i))
        else:
            i = cmd["index"]
            shelf = box.get("quest",[])
            require(type(i) is int and 0<=i<len(shelf),"任务索引无效")
            item = shelf.pop(i)
            require(not catalog()["equipment"][item["name"]].get("legacy_quest"),"传承任务物品不可弃置")
            require(not item.get("item_flags",0)&0x2000,"已完成的任务装备不可弃置")
        trash.append(item)
    ctx.assume("locker")
    ctx.log("locker_transfer",operation=op,position=i,item=item["name"],trash=len(trash),**summary(ctx.s))


def transfer(ctx,cmd):
    s = ctx.s
    box = s.setdefault("locker",empty())
    slots = box["slots"]
    bag = s.setdefault("supply_items",[])
    stock = s.setdefault("supplies",{})
    op = cmd["op"]
    if op in ("unpack","withdraw_quest"):
        items = box["backpack"] if op=="unpack" else box.get("quest",[])
        i = cmd.get("index")
        require(type(i) is int and 0<=i<len(items),"背包或任务栏索引无效")
        item = items.pop(i)
    elif op=="stash":
        index = cmd.get("index")
        require(type(index) is int and 0<=index<len(bag),"补给索引无效")
        item = bag[index]
        require("slot" not in cmd or type(cmd["slot"]) is int,"仓库格号无效")
        i = store(box,item,cmd.get("slot"))
        bag.pop(index)
        stock[item["name"]] -= 1
    else:
        i = cmd.get("slot")
        require(type(i) is int and 0<=i<capacity(box),"仓库格号越界")
        require(str(i) in slots,"仓库格为空")
        item = slots.pop(str(i))
    if op!="stash":
        bag.append(item)
        stock[item["name"]] = stock.get(item["name"],0)+1
    ctx.log("locker_transfer",operation=op,position=i,item=item["name"],**summary(s))
    ctx.assume("locker")


def award(ctx,row):
    box = ctx.s.setdefault("locker",empty())
    before = capacity(box)
    box["upgrades"] += int("storage_expansion" in row)
    box["extra"] += row.get("rep_reward_count",0)
    ctx.log("locker_upgrade",before=before,**summary(ctx.s))
    ctx.assume("locker")


def check_record(record):
    require(isinstance(record,list) and len(record)==3 and
            all(type(v) is int and 0<=v<=127 for v in record),"幕、章节和难度应为三个非负有符号字节")


def journey(ctx,c,record):
    check_record(record)
    previous = c.get("best_run",[0,0,0])
    # 3CCF80. A harder replay of the same chapter never replaces the old record.
    if record[:2]>previous[:2]:
        c["best_run"] = list(record)
    ctx.log("journey",id=c["id"],previous=previous,observed=record,best=c.get("best_run",previous))
