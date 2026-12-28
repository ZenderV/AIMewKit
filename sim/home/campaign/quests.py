"""NPC progress and the furniture tutorial. Static evidence in chapter 19."""
from functools import lru_cache
import struct

from sim.home.core.catalog import fields
from sim.home.core.state import require

JACK = "combat_tutorial.gon.jack_introduction"
TAIL = struct.Struct("<iiiBiBB32si")


def decode(blob):
    return decode_prefix(blob)[0]


def decode_prefix(blob):
    """1DCA80. Read only the eight records at the front of NPC versions 43 and 45."""
    from sim.home.core.strings import string_at
    require(len(blob) >= 4 and struct.unpack_from("<I",blob)[0] in (43,45), "NPC 进度版本未验证")
    pos, result = 4, []
    for i in range(8):
        require(pos+8 <= len(blob), "NPC 任务表截断")
        count, = struct.unpack_from("<Q",blob,pos)
        pos += 8
        require(count <= (len(blob)-pos)//12, "NPC 任务表长度异常")
        history = {}
        for _ in range(count):
            name, pos = string_at(blob,pos)
            require(pos+4 <= len(blob), "NPC 任务计数截断")
            history[name], = struct.unpack_from("<i",blob,pos)
            pos += 4
        task, pos = string_at(blob,pos)
        require(pos+TAIL.size <= len(blob), "NPC 状态截断")
        repeats, favor, age, ready, upgrades, unlocked, accepting, seed, rep = TAIL.unpack_from(blob,pos)
        require(max(ready,unlocked,accepting) <= 1, "NPC 标记异常")
        result.append(dict(task=task, history=history, repeats=repeats, favor=favor, age=age,
                           ready=bool(ready), upgrades=upgrades, unlocked=bool(unlocked),
                           accepting=bool(accepting), rep=rep))
        if i==0 and any(seed):
            result[-1]["rng"] = dict(words=[f"{v:016x}" for v in struct.unpack("<4Q",seed)],draws=0)
        pos += TAIL.size
    return result,pos


@lru_cache(maxsize=1)
def tasks():
    table = {"Beanies":{}, "Butch":{}, "Tink":{}, "Jack":{}, "OrganGrinder":{}, "Steven":{}}
    for f in fields("npc_favor_unlocks.gon"):
        if f.path[0] not in table or len(f.path) != 3:
            continue
        npc, name, key = f.path
        row = table[npc].setdefault(name,dict(repeat=1))
        if key in ("favor","coins","shop_level_up","rep_reward_count","storage_expansion",
                   "required_act","required_chapter","required_difficulty"):
            row[key] = int(f.value)
        elif key == "repeat":
            # The normal Tink loop declares both 'infinite' and '10'. The final 10 wins.
            row[key] = None if f.value == "infinite" else int(f.value)
        elif key in ("set_savefile_flag","gift_item","generate_beanies_quest"):
            row[key] = f.value
    for npc, rows in table.items():
        script = "organ" if npc=="OrganGrinder" else npc.lower()
        for f in fields(f"npc_scripts/{script}_progression.gon"):
            if len(f.path)==4 and f.path[1] in rows and f.path[2]=="do_random_sequence":
                rows[f.path[1]].setdefault("dialogs",[]).append(f.value)
    return table


def new_quests():
    return {npc:dict(task=next(iter(rows)),favor=0,repeats=0,ready=False)
            for npc,rows in tasks().items()}


def new_tutorial():
    return dict(available=False,registered=False,through=0,opened=False)


def read_progress(s, tables, records):
    from sim.home.core.strings import names
    from .gifts import read_access
    s["npc_access"] = read_access(records)
    token_data = tables["files"]["tutorial_tokens"]
    tokens, end = names(token_data,0)
    require(end == len(token_data), "教程记录长度不符")
    registered = JACK in tokens
    s["jack_tutorial"] = dict(available=records[4]["unlocked"], registered=registered,
                              through=None if registered else 0, opened=False)
    s["quests"] = {name:{field:records[i][field] for field in ("task","favor","repeats","ready")}
                   for name,i in (("Beanies",0),("Butch",1),("Tink",2),("Jack",4),("OrganGrinder",6),("Steven",7))}
    s["catinfo_flags"] = sorted(k for k,v in tables["properties"].items() if k.startswith("catinfo_unlock_") and v)
    if s.get("shops"):
        s["shops"]["favor"] = records[5]["favor"]
        s["shops"]["jack_level"] = records[4]["upgrades"]
        if records[4]["rep"]:
            s["shops"]["jack_rare_level"] = records[4]["rep"]


def check(s):
    from .gifts import check_access
    check_access(s)
    from .beanies import check as check_beanies
    check_beanies(s)
    from .recovery import check as check_recovery
    check_recovery(s)
    q = s.get("quests",{})
    require(isinstance(q,dict) and q.keys() <= tasks().keys(), "NPC 任务对象无效")
    for npc,rec in q.items():
        require(isinstance(rec,dict) and type(rec.get("task")) is str and rec["task"] in tasks()[npc],
                "任务与 NPC 不匹配")
        row = tasks()[npc][rec["task"]]
        require(type(rec.get("ready")) is bool and type(rec.get("favor")) is int and rec["favor"]>=0
                and rec["ready"] == (rec["favor"]>=row["favor"]), "NPC 好感与待领奖标记冲突")
        require(type(rec.get("repeats")) is int and 0<=rec["repeats"]<(row["repeat"] or 1), "任务完成次数无效")
    flags = s.get("catinfo_flags",[])
    require(isinstance(flags,list) and all(type(k) is str and k.startswith("catinfo_unlock_") for k in flags),
            "档案解锁列表无效")
    if "jack_tutorial" in s:
        t = s["jack_tutorial"]
        require(isinstance(t,dict) and all(type(t.get(k)) is bool for k in ("available","registered","opened"))
                and "through" in t, "杰克教程标记无效")
        n = t["through"]
        require((n is None and t["registered"]) or (type(n) is int and 0 <= n <= 8
                and (n == 0 or t["registered"]) and (n < 4 or s.get("jack_gift_claimed"))
                and (n < 8 or t["opened"])), "杰克对话进度无效")


def register(ctx):
    t = ctx.s.get("jack_tutorial")
    if t and t["available"] and not t["registered"]:
        t["registered"] = True
        ctx.assume("jack_dialog")
        ctx.log("jack_registered")


def unlock(ctx):
    s = ctx.s
    t = s.setdefault("jack_tutorial",new_tutorial())
    if not t["available"] and (any(s["inventory"].values()) or any(s.get("rare_furniture",{}).values())):
        t["available"] = True
        if "npc_access" in s:
            s["npc_access"]["Jack"]["unlocked"] = True
        ctx.log("jack_available")


def dialogue(ctx, command):
    from .progress import claim
    s = ctx.s
    t = s.setdefault("jack_tutorial",new_tutorial())
    require(t["available"], "尚未解锁杰克教程")
    register(ctx)
    if t["through"] is None:
        already = command.get("previously_claimed")
        require(type(already) is bool, "旧档领奖状态未知，请指定 previously_claimed")
        if already:
            s["jack_gift_claimed"] = True
        t["through"] = 4 if already else 0
    else:
        require("previously_claimed" not in command, "仅对未知进度指定历史领奖状态")
    n, opened = command["through"], command.get("opened",False)
    require(type(n) is int and type(opened) is bool and (t["through"] or 0) <= n <= 8 and n>=1,
            "对话段号必须在 1–8 之间且不能倒退")
    require(n < 8 or opened or t["opened"], "第八段前需打开家具界面")
    require(not opened or n>=7, "第七段才进入打开家具的等待")
    if n>=4 and not s.get("jack_gift_claimed"):
        claim(ctx,"jack_introduction")
    t.update(through=n, opened=opened or t["opened"])
    ctx.assume("jack_dialog")
    ctx.log("jack_dialog",through=n,opened=t["opened"])


def award(ctx,npc):
    """Resolve one ready task. Repeated dialog selection uses the shared daytime stream."""
    from .progress import advance, claim
    s = ctx.s
    rec = s["quests"][npc]
    require(rec["ready"], "任务尚未达到领奖条件")
    table = tasks()[npc]
    name = rec["task"]
    row = table[name]
    if "coins" in row:
        claim(ctx,name)
    if npc=="Beanies":
        from .beanies import issue
        issue(ctx,row["generate_beanies_quest"])
    if npc=="OrganGrinder":
        from .recovery import reward
        reward(ctx,row,name)
    elif "gift_item" in row:
        key = row["gift_item"]
        inv = s.setdefault("supplies",{})
        inv[key] = inv.get(key,0)+1
        s.setdefault("supply_items",[]).append(dict(name=key,durability=-1,aux=0,str_aux=""))
    if "set_savefile_flag" in row:
        s["catinfo_flags"] = sorted(set(s.get("catinfo_flags",[]))|{row["set_savefile_flag"]})
    if npc == "Butch":
        from .storage import award as expand_locker
        if row.get("dialogs"):
            ctx.log("dialog_choice",task=name,index=ctx.r.pick(range(1,len(row["dialogs"])+1)))
        expand_locker(ctx,row)
    if npc == "Jack":
        shop = s.get("shops")
        require(shop, "家具升级需开启商店")
        if row.get("dialogs"):
            ctx.log("dialog_choice",task=name,index=ctx.r.pick(range(1,len(row["dialogs"])+1)))
        for key,attr in (("shop_level_up","jack_level"),("rep_reward_count","jack_rare_level")):
            if key in row:
                shop[attr] = shop.get(attr,0)+row[key]
        ctx.assume("jack_reward")
    advance(ctx,task=name)
    rec.update(favor=0,ready=False)
    if row["repeat"] is not None:
        rec["repeats"] += 1
        if rec["repeats"] == row["repeat"]:
            ids = list(table)
            rec.update(task=ids[ids.index(name)+1],repeats=0)
    ctx.log("quest_reward",npc=npc,task=name,next_task=rec["task"],repeats=rec["repeats"],
            reward={k:v for k,v in row.items() if not k.startswith("required_") and k not in ("favor","repeat","dialogs")})


def steven_credit(ctx, ident, source):
    # 282732 returns true before checking death, access or a pending reward.
    rec = ctx.s.setdefault("quests",{}).setdefault("Steven",new_quests()["Steven"])
    target = tasks()["Steven"][rec["task"]]["favor"]
    rec["favor"] += 1
    rec["ready"] = rec["favor"] >= target
    ctx.log("steven_credit",id=ident,source=source,favor=rec["favor"],target=target,
            ready=rec["ready"])


def donate(ctx,npc,auto_claim=True):
    require(type(auto_claim) is bool, "自动领奖开关无效")
    require(npc in ("Beanies","Butch","Tink","Jack","OrganGrinder"), "未知任务对象")
    s = ctx.s
    rec = s.setdefault("quests",{}).setdefault(npc,new_quests()[npc])
    require(not rec["ready"], "请先领取已完成的任务")
    row = tasks()[npc][rec["task"]]
    rec["favor"] += 1
    rec["ready"] = rec["favor"] >= row["favor"]
    ctx.log("quest_favor",npc=npc,task=rec["task"],favor=rec["favor"],target=row["favor"])
    if rec["ready"] and auto_claim:
        award(ctx,npc)
