"""Beanies' equipment missions. See chapters 31–32 for evidence and limits."""
from functools import lru_cache
from math import floor

from sim.home.core.catalog import catalog, fields, kind
from sim.home.core.randoms import Stream, initial
from sim.home.core.state import require
from .storage import capacity, empty as new_locker, store


@lru_cache(maxsize=1)
def rules():
    out = dict(chapter_ids={f.value:f.path[1] for f in fields("chapter_id_enum.gon")
                            if len(f.path)==2 and f.path[0]=="chapter_id_enum"},destinations={},prereqs={},intro=[],main_pool=[],rewards={},aliases={})
    for f in fields("npc_favor_unlocks.gon"):
        if len(f.path)!=3 or f.path[0]!="beanies_questinfo":
            continue
        _,group,key = f.path
        if group=="destinations":
            out[group][key] = int(f.value)
        elif group=="prereqs":
            out[group][key] = f.value
        elif group in ("intro","main_pool"):
            out[group].append(f.value)
    for f in fields("items/beanies_quest_items.gon"):
        for key,target in (("quest_item_alias","aliases"),("quest_reward_item","rewards")):
            if f.path[1:]==(key,):
                out[target][f.path[0]] = f.value
    return out


def empty():
    return dict(completed=[],history=[],active=[],abilities=[],passives=[],targets={})


def check(s):
    if "sidequests" not in s:
        return
    q = s["sidequests"]
    require(isinstance(q,dict) and empty().keys()<=q.keys()<=empty().keys()|{"rng"},"博士记录格式无效")
    for k in ("completed","history","active","abilities","passives"):
        require(isinstance(q[k],list) and all(type(v) is str and v for v in q[k]),"博士记录列表无效")
    pool = rules()["intro"]+rules()["main_pool"]
    require(len(q["active"])<=5 and len(set(q["active"]))==len(q["active"]) and
            all(k in pool for k in q["active"]+q["history"]),"博士任务道具不合法")
    require(isinstance(q["targets"],dict) and q["targets"].keys()<=set(q["active"]) and
            all(type(k) is str and k in rules()["destinations"] for k in q["targets"].values()),
            "任务目的地无效")
    if "rng" in q:
        r = q["rng"]
        require(isinstance(r,dict) and type(r.get("draws")) is int and r["draws"]>=0
                and isinstance(r.get("words"),list) and all(type(w) is str and len(w)==16 for w in r["words"]),
                "博士随机状态无效")
        Stream(r)


def eligible(c):
    parts = catalog()["parts"]
    return (any(v in parts.get(kind(k),{}) for k,v in c["parts"].items() if k!="palette")
            or bool(c["diseases"])
            or any(catalog()["equipment"][v].get("parasite") for v in c["equipment"].values()))


def remember(ctx,c):
    q = ctx.s.setdefault("sidequests",empty())
    q["abilities"].extend(c["active"][:4])
    q["passives"].extend(c["passive"][:2])
    ctx.assume("beanies")


def destinations(s):
    done = set(s.get("sidequests",{}).get("completed",[]))
    story = s.get("story",{})
    flags = set(story.get("flags",[]))|{"mapflag_"+k for k in story.get("map_flags",[])}
    data = rules()
    return [k for k in data["destinations"] if k in done and
            (k not in data["prereqs"] or data["prereqs"][k] in done|flags)]


def sample(r,pool,blocked):
    # 96FB20 / 96E741. Forward swaps stop on first success. Singleton costs no draw.
    items = pool.copy()
    for i in range(len(items)):
        j = i+floor((len(items)-i)*r.u()) if i+1<len(items) else i
        items[i],items[j] = items[j],items[i]
        if items[i] not in blocked:
            return items[i]


def add_item(ctx,name,chapter=None):
    from .shops import item_instance
    box = ctx.s.setdefault("locker",new_locker())
    item = dict(name=name,**item_instance(ctx,name))
    if chapter:
        item.update(chapter_id=rules()["chapter_ids"][chapter],item_flags=6,status=0)
    if chapter or len(box["slots"])<capacity(box):
        store(box,item)
        return "quest" if chapter else "storage"
    # A forced grant in a full locker has no positive archive sample.
    stock = ctx.s.setdefault("supplies",{})
    stock[name] = stock.get(name,0)+1
    ctx.s.setdefault("supply_items",[]).append(item)
    ctx.log("reward_overflow",item=name)
    return "supply"


def issue(ctx,pool):
    s = ctx.s
    q = s.setdefault("sidequests",empty())
    require(len(q["active"])<5,"博士最多同时保留五件任务道具")
    # Only for sandbox states lacking an NPC seed. Never consume the house stream.
    if "rng" not in q:
        q["rng"] = initial(int(ctx.r.save()["words"][0],16))
    r = Stream(q["rng"])
    start = r.draws
    possible = destinations(s)
    target = r.pick(possible) if possible else "caves"
    choices = rules()[pool]
    name = sample(r,choices,set(q["active"]+q["history"]))
    reset = name is None
    if reset:
        name = sample(r,choices,set(q["active"]))
        q["history"].clear()
    require(name is not None,"任务池无可用道具")
    q["rng"] = r.save()
    q["active"].append(name)
    q["history"].append(name)
    q["targets"][name] = target
    add_item(ctx,name,target)
    ctx.assume("beanies")
    ctx.log("sidequest_issued",item=name,chapter=target,candidates=possible,reset=reset,
            draws=r.draws-start,pool=pool)


def copies(s,key):
    """Locate a quest item even after a transfer, a transformation or equipping it."""
    def match(name):
        return rules()["aliases"].get(name,name)==key
    box = s.get("locker",{})
    for source,items in (("supply",s.get("supply_items",[])),("quest",box.get("quest",[])),
                         ("backpack",box.get("backpack",[])),("trash",box.get("trash",[]))):
        for i,item in enumerate(items):
            if match(item["name"]):
                yield source,items,i,item["name"]
    for cat in s["cats"]:
        for slot,name in cat["equipment"].items():
            if match(name):
                yield "equipped",cat,slot,name


def original(name):
    return rules()["aliases"].get(name,name)


def instance(ref):
    source,obj,index,name = ref
    if source=="equipped":
        return obj.get("equipped_items",{}).get(index,dict(name=name))
    return obj[index]


def target_of(q,key,item):
    number = item.get("chapter_id",-1)
    chapter = q["targets"].get(key)
    if number==-1:
        return chapter
    raw = next((k for k,n in rules()["chapter_ids"].items() if n==number),None)
    require(not chapter or raw==chapter,"任务装备章节与发放记录不符")
    return raw if raw in rules()["destinations"] else None


def import_targets(s):
    q = s["sidequests"]
    for key in q["active"]:
        for ref in copies(s,key):
            target = target_of(q,key,instance(ref))
            if target:
                q["targets"][key] = target


def complete_chapter(ctx,chapter,members):
    """1D12DE. Only an equipped mission item on a listed party member qualifies."""
    s = ctx.s
    roster = {c["id"]:c for c in s["cats"] if not c["away"] and not c.get("pending")}
    require(isinstance(members,list) and all(type(i) is int and i in roster for i in members)
            and len(set(members))==len(members),"请提供已归队且不重复的章节成员编号")
    q = s.get("sidequests",empty())
    for ident in members:
        cat = roster[ident]
        for slot,name in cat.get("equipment",{}).items():
            key = original(name)
            if key not in q["active"]:
                continue
            worn = cat.setdefault("equipped_items",{})
            item = worn.get(slot,{"name":name})
            if target_of(q,key,item)!=chapter:
                continue
            before = item.get("status",0)
            flags = item.get("item_flags",0)
            item.update(item_flags=flags|0x2000,status={5:3,3:2,4:2}.get(before,before),
                        chapter_id=rules()["chapter_ids"][chapter])
            worn[slot] = item
            ctx.assume("beanies")
            ctx.log("sidequest_marked",id=ident,item=key,slot=slot,chapter=chapter,
                    already=bool(flags&0x2000),before=before,status=item["status"])


def report(s):
    q = s.get("sidequests",empty())
    data = rules()
    rows = []
    for key in q["active"]:
        found = list(copies(s,key))
        ref = found[0] if len(found)==1 else None
        item = instance(ref) if ref else {}
        target = target_of(q,key,item)
        completed = bool(item.get("item_flags",0)&0x2000)
        row = dict(item=key,chapter=target,coins=data["destinations"].get(target),
                   reward=data["rewards"][key],locations=[src for src,*_ in found],
                   completed=completed,status=item.get("status"),ready=False)
        if ref and ref[0]=="equipped":
            row.update(carrier=ref[1]["id"],away=ref[1]["away"],slot=ref[2])
        elif ref:
            row["index"] = ref[2]
        rows.append(row)
    # 1D98A0 uses the first flagged storage node. Array order is the simulated shelf order.
    ordered = [v for v in rows if v["locations"]==["quest"] and v["completed"]]
    candidate = min(ordered,key=lambda v:v["index"]) if ordered else next(
        (v for v in rows if not v["locations"]),None)
    if candidate:
        candidate["ready"] = not candidate["completed"] or bool(candidate["chapter"])
    return dict(active=rows,possible=destinations(s),draws=q.get("rng",{}).get("draws",0),
                next=candidate["item"] if candidate else None)


def claim_next(ctx,cmd):
    """Resolve one native-style dialog without taking success or prize as input."""
    require(cmd.keys()<={"op","item","day"},"自动结算不接受指定结果或奖励")
    info = report(ctx.s)
    row = next((v for v in info["active"] if v["ready"]),None)
    require(row and cmd.get("item",row["item"])==row["item"],"尚未轮到此任务或没有可结算的任务")
    settle(ctx,dict(item=row["item"],success=row["completed"]),observed=False)


def settle(ctx,cmd,*,observed=True):
    """The caller supplies the observed mission result, never the prize or coin amount."""
    s = ctx.s
    key = cmd["item"]
    q = s.get("sidequests",empty())
    require(type(key) is str and key in q["active"],"没有此进行中的博士任务")
    success = cmd.get("success")
    require(type(success) is bool,"请指定任务成功或道具丢失")
    found = list(copies(s,key))
    require(len(found)<=1,"存在多份同名任务道具，请先核对状态")
    target = target_of(q,key,instance(found[0]) if found else {})
    if "chapter" in cmd:
        require(not target or target==cmd["chapter"],"目的地与发放记录不符")
        target = cmd["chapter"]
    coins,reward = 0,None
    if success:
        require(found,"缺少返还的任务道具")
        require(type(target) is str and target in rules()["destinations"],"需补录归档中未识别的目的地")
        coins = rules()["destinations"][target]
        reward = rules()["rewards"][found[0][3]]
    if found:
        source,obj,index,name = found[0]
        if source=="equipped":
            require(not obj["away"],"请先登记携带者归队或失联")
            obj["equipment"].pop(index)
            obj.get("equipped_items",{}).pop(index,None)
        else:
            obj.pop(index)
            if source=="supply":
                s["supplies"][name] -= 1
    q["active"].remove(key)
    q["targets"].pop(key,None)
    location = None
    if success:
        s["coins"] += coins
        location = add_item(ctx,reward)
    ctx.assume("beanies")
    ctx.log("sidequest_closed",item=key,chapter=target,success=success,coins=coins,reward=reward,
            observed=observed,location=location)
