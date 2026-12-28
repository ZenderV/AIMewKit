"""Ordinary expedition loss and OrganGrinder. No battle model. Chapter 30."""
from copy import deepcopy
from math import ceil
from struct import pack, unpack

from sim.home.core.catalog import catalog
from sim.home.core.state import require

NPC = "OrganGrinder"
TIPS = "trigger_butch_tips"
RARITIES = ("none","consumable_common","common","consumable_uncommon","uncommon",
            "consumable_rare","rare","consumable_very_rare","very_rare","sidequest",
            "consumable_legendary","legendary")


def empty():
    return dict(level=0,stock=[],fresh=False,pending_favor=0,failures=0,tips=0,needles=[])


def valid_count(n):
    return type(n) is int and 0<=n<2**31


def check(s):
    box = s.get("recovery",empty())
    require(isinstance(box,dict) and box.keys()==empty().keys()
            and all(valid_count(box[k]) for k in ("level","pending_favor","failures","tips"))
            and box["level"]<=7 and type(box["fresh"]) is bool, "回收记录无效")
    require(isinstance(box["needles"],list) and all(isinstance(k,str)
            and k in catalog()["diseases"]["all_disorders"] for k in box["needles"]), "针剂内容无效")
    require(isinstance(box["stock"],list) and len(box["stock"])<=5, "回收货架长度无效")
    for row in box["stock"]:
        require(isinstance(row,dict) and row.get("kind") in ("item","food","coins")
                and type(row.get("sold")) is bool and valid_count(row.get("cost"))
                and valid_count(row.get("amount")) and row["amount"]>0
                and type(row.get("name")) is str, "回收货架项目无效")
        if row["kind"]=="item":
            require(row["amount"]==1, "回收装备必须逐件记录")
            equipment({k:row[k] for k in ("name","aux","str_aux","durability","status") if k in row})


def f(x):
    return unpack("<f",pack("<f",x))[0]


def mix(t,a,b):
    return int(f(f(f(1-t)*a)+f(t*b)))


def rates(level):
    # 1D0163 multiplies by rounded 1/6, B9380 divides by 6 only on fallback.
    t = max(0.,min(1.,f((level-1)*f(1/6))))
    q = max(0.,min(1.,f((level-1)/6)))
    return dict(level=level,fraction=.2*f(1-t)+f(.5*t),
                minimum=dict(coins=mix(t,5,20),food=mix(t,10,30)),
                fallback=dict(coins=mix(q,5,20),food=mix(q,10,30)),
                slots=1+(level>=2)+(level>=5),picks=ceil(1+18*t))


def equipment(item):
    if isinstance(item,str):
        item = {"name":item}
    require(isinstance(item,dict) and item.keys()<={"name","durability","aux","str_aux","status","item_flags","chapter_id"}
            and type(item.get("name")) is str and item["name"] in catalog()["equipment"]
            and type(item.get("durability",-1)) is int and type(item.get("aux",0)) is int
            and type(item.get("item_flags",0)) is int and 0<=item.get("item_flags",0)<2**32
            and type(item.get("chapter_id",-1)) is int and -1<=item.get("chapter_id",-1)<=127
            and type(item.get("str_aux","")) is str and valid_count(item.get("status",0)) and item.get("status",0)<=255, "遗失装备实例无效")
    return dict(**{k:item[k] for k in ("item_flags","chapter_id") if k in item},
                name=item["name"],durability=item.get("durability",-1),aux=item.get("aux",0),
                str_aux=item.get("str_aux",""),status=item.get("status",0))


def rank(name):
    from .shops import rules
    rarity = rules()[0][name].get("rarity")
    return RARITIES.index(rarity) if rarity in RARITIES else 0


def select(ctx,items,r):
    """Stable filtering, replacement within a contest, swap-pop between winners."""
    candidates = [(i,v,rank(v["name"])) for i,v in enumerate(items)
                  if not catalog()["equipment"][v["name"]].get("quest_item") and v["status"]!=5]
    winners = []
    for _ in range(min(len(candidates),r["slots"])):
        attempts = [ctx.r.pick(range(len(candidates))) for _ in range(r["picks"])]
        pos = max(attempts,key=lambda j:candidates[j][2])
        index,item,rarity = candidates[pos]
        ctx.log("recovery_pick",indices=[candidates[j][0] for j in attempts],
                winner=index,item=item["name"],rank=rarity)
        winners.append({k:v for k,v in item.items() if k!="status" or v})
        candidates[pos] = candidates[-1]
        candidates.pop()
    return winners


def record_losses(ctx,box,cmd):
    n = cmd.get("casualties",0)
    require(valid_count(n),"出征损失计数无效")
    box["pending_favor"] += n
    ctx.assume("recovery")


def settle(ctx,box,success):
    from .quests import new_quests,tasks
    n = box["pending_favor"]
    box["pending_favor"] = 0
    if n and (not success or box["level"]>=1):
        rec = ctx.s.setdefault("quests",{}).setdefault(NPC,new_quests()[NPC])
        target = tasks()[NPC][rec["task"]]["favor"]
        rec["favor"] += n
        rec["ready"] = rec["favor"]>=target
        ctx.log("quest_favor",npc=NPC,task=rec["task"],favor=rec["favor"],
                target=target,source="expedition",amount=n)


def victory(ctx,cmd):
    box = ctx.s.setdefault("recovery",empty())
    record_losses(ctx,box,cmd)
    box.update(stock=[],fresh=False)
    count = cmd.get("adventures",ctx.s["adventures"]+1)
    require(type(count) is int and ctx.s["adventures"]<=count<=10**6, "累计冒险次数无效")
    ctx.s["adventures"] = count
    settle(ctx,box,True)


def failure(ctx,cmd):
    from .story import blank_story, queue, mark
    from .gifts import access_for, defaults
    from .shops import offer
    loss = cmd["failure"]
    require(isinstance(loss,dict) and loss.keys()<={"coins","food","items"}
            and all(valid_count(loss.get(k,0)) for k in ("coins","food"))
            and isinstance(loss.get("items",[]),list), "出征失败需给出整队遗失的金币、食物与装备")
    items = [equipment(v) for v in loss.get("items",[])]
    s = ctx.s
    box = s.setdefault("recovery",empty())
    story = s.setdefault("story",blank_story())
    access = s.setdefault("npc_access",access_for(s))
    contact = access.setdefault(NPC,defaults()[NPC])
    record_losses(ctx,box,cmd)
    box["failures"] += 1
    stock = box["stock"] = []
    r = rates(box["level"])
    first = not contact["unlocked"]
    if access["Frank"]["unlocked"]:
        for k in ("coins","food"):
            total = loss.get(k,0)
            n = ceil(total*r["fraction"])
            if n<r["minimum"][k]:
                n = min(total,r["fallback"][k])
            if first:
                n = max(n,1)
            if n:
                stock.append(offer(k,"",0,n))
        for v in select(ctx,items,r):
            stock.append({**offer("item",v["name"],0),**v})
        if first:
            contact["unlocked"] = True
            queue(story,6,"organ_intro")
            ctx.log("npc_available",npc=NPC)
        else:
            settle(ctx,box,False)
        box["fresh"] = True
    if TIPS not in story["unlocks"]:
        box["tips"] += 1
        if box["tips"]>=2:
            mark(story,TIPS)
            queue(story,1,"butch_tips_intro")
            ctx.log("story_unlock",task=TIPS)
    ctx.log("adventure_failed",rules=r,offers=deepcopy(stock),failures=box["failures"],
            pending_favor=box["pending_favor"],unlocked=contact["unlocked"])


def visit(ctx):
    from .gifts import access_for, open_counter
    from .quests import award
    info = access_for(ctx.s)[NPC]
    box = ctx.s.setdefault("recovery",empty())
    require(info["unlocked"],"回收处尚未解锁")
    if not info["accepting"]:
        open_counter(ctx,NPC)
        sequence = "organ_intro"
    else:
        require(box["fresh"],"没有新的回收对话")
        sequence = "collected_new_items" if any(not row["sold"] for row in box["stock"]) else "collected_nothing"
        if ctx.s.get("quests",{}).get(NPC,{}).get("ready"):
            award(ctx,NPC)
    box["fresh"] = False
    ctx.assume("recovery")
    ctx.log("recovery_visit",sequence=sequence)


def collect(ctx,index):
    from .gifts import access_for
    s = ctx.s
    box = s.setdefault("recovery",empty())
    info = access_for(s)[NPC]
    require(info["unlocked"] and info["accepting"] and not box["fresh"], "请先完成回收对话")
    require(type(index) is int and 0<=index<len(box["stock"]), "回收编号无效")
    row = box["stock"][index]
    require(not row["sold"] and s["coins"]>=row["cost"],"已取走或金币不足")
    row["sold"] = True
    s["coins"] -= row["cost"]
    if row["kind"]=="item":
        items = s.setdefault("supplies",{})
        items[row["name"]] = items.get(row["name"],0)+1
        s.setdefault("supply_items",[]).append({k:row[k] for k in ("name","durability","aux","str_aux","status","item_flags","chapter_id") if k in row})
    else:
        s[row["kind"]] += row["amount"]
    ctx.assume("recovery")
    ctx.log("recovery_collect",index=index,kind=row["kind"],item=row["name"],amount=row["amount"])


def reward(ctx,row,name):
    box = ctx.s.setdefault("recovery",empty())
    if row.get("dialogs"):
        ctx.log("dialog_choice",task=name,index=ctx.r.pick(range(1,len(row["dialogs"])+1)))
    box["level"] += row.get("shop_level_up",0)
    if row.get("gift_item")=="disorder_needle":
        key = ctx.r.pick(catalog()["diseases"]["all_disorders"])
        box["needles"].append(key)
        ctx.log("modifier_reward",item="LearnDisorder",str_aux=key)
    ctx.assume("recovery")
