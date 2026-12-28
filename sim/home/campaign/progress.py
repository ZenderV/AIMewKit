"""Main save completion and the separate save selector cat. No save writes."""
from functools import lru_cache
import struct

from sim.home.core.catalog import fields, SLOTS
from sim.home.genetics.inheritance import change_part
from sim.home.core.state import require


@lru_cache(maxsize=1)
def task_group():
    rows = [v for v in fields("save_file_percentages.gon")
            if v.path[0] == "main" and v.path[-1] == "max_npc"]
    people = {v.value for v in rows}
    tasks, repeat = {}, set()
    for f in fields("npc_favor_unlocks.gon"):
        if len(f.path) < 3 or f.path[0] not in people:
            continue
        key = f.path[1]
        tasks[key] = f.path[0]
        if f.path[2] == "level_display" and f.value == "max":
            repeat.add(key)
    return int(rows[0].path[1]), {k:v for k,v in tasks.items() if k not in repeat}


@lru_cache(maxsize=1)
def gifts():
    money = {v.path[1]: int(v.value) for v in fields("npc_favor_unlocks.gon")
             if len(v.path) == 3 and v.path[0] == "Tink" and v.path[2] == "coins"}
    furniture = [v.value for v in fields("npc_scripts/combat_tutorial.gon")
                 if v.path[:3] == ("sequences", "jack_introduction", "get_random_furniture_piece")]
    return money, furniture


def claim(ctx, task):
    money, pool = gifts()
    s = ctx.s
    if task == "jack_introduction":
        require(not s.get("jack_gift_claimed"), "已领取杰克教程家具")
        key = ctx.r.pick(pool)
        s["inventory"][key] = s["inventory"].get(key, 0)+1
        s["jack_gift_claimed"] = True
        if "jack_tutorial" in s:
            s["jack_tutorial"].update(available=True,registered=True,through=4)
        if "npc_access" in s:
            s["npc_access"]["Jack"]["unlocked"] = True
        ctx.log("tutorial_gift", task=task, item=key)
    else:
        require(task in money, "未知汀可金币任务")
        if task != "tink_max_intro":
            ctx.assume("tink_reward")
            from .quests import tasks
            count = len(tasks()["Tink"][task]["dialogs"])
            ctx.log("dialog_choice", task=task, index=ctx.r.pick(range(1, count+1)))
        s["coins"] += money[task]
        ctx.log("npc_coins", task=task, coins=money[task])


def npc_points(completed):
    weight, tasks = task_group()
    n = len(set(completed) & tasks.keys())
    return weight if n == len(tasks) else min(weight-1, (2*weight*n+len(tasks))//(2*len(tasks)))


def from_tables(t, records=None):
    from sim.home.core.strings import string_at
    props, files = t["properties"], t["files"]
    if "save_file_cat" not in files or "save_file_percent" not in props:
        return None
    raw = files["save_file_cat"]
    require(struct.unpack_from("<I",raw)[0] == 19, "封面猫版本不符")
    _, pos = string_at(raw, 12, 2)
    _, pos = string_at(raw, pos)
    _, pos = string_at(raw, pos+16)
    pos += 68
    parts = dict(zip(("texture","palette"), struct.unpack_from("<ii",raw,pos)))
    for j,k in enumerate(SLOTS[1:]):
        parts[k], = struct.unpack_from("<i",raw,pos+12+20*j)
    if records is None:
        from .quests import decode
        records = decode(files["npc_progress"])
    completed = {key for rec in records for key,n in rec["history"].items() if n and key in task_group()[1]}
    return dict(completed=sorted(completed), percent=props["save_file_percent"],
                threshold=props.get("save_file_next_cat_mutation",10), parts=parts)


def check_progress(p):
    require(isinstance(p,dict) and type(p["percent"]) is int and 0 <= p["percent"] <= 1000
            and type(p["threshold"]) is int and 10 <= p["threshold"] <= 1010
            and p["threshold"] % 10 == 0, "完成度或封面猫门槛无效")
    ids = p["completed"]
    require(isinstance(ids,list) and all(type(k) is str and k in task_group()[1] for k in ids)
            and len(ids)==len(set(ids)), "NPC 完成记录无效")
    require(isinstance(p["parts"],dict) and all(k in (*SLOTS,"palette") and type(n) is int
            for k,n in p["parts"].items()), "封面猫部位无效")


def advance(ctx, *, task=None, percent=None):
    p = ctx.s.get("progress")
    if not p:
        require(percent is None, "此场景未启用完成度")
        return
    if task is not None:
        if task not in task_group()[1] or task in p["completed"]:
            return
        old = npc_points(p["completed"])
        p["completed"].append(task)
        p["completed"].sort()
        percent = min(99, p["percent"] - old + npc_points(p["completed"]))
        percent = max(percent, p["percent"])
    require(type(percent) is int and p["percent"] <= percent <= 1000, "完成度不能倒退或越界")
    p["percent"] = percent
    ctx.assume("progress")
    ctx.log("progress", task=task, percent=percent)
    while p["threshold"] <= percent:
        result = change_part(ctx.r, p, broad=True)
        ctx.log("cover_mutation", threshold=p["threshold"], result=result)
        p["threshold"] += 10
