"""Class unlocks and blank collars. NPC +710 holds the current extra collars."""
from functools import lru_cache

from sim.home.core.catalog import catalog, fields
from sim.home.core.state import require


@lru_cache(maxsize=1)
def chapters():
    scripts = {f.path[1]:f.value for f in fields("npc_scripts/butch_progression.gon")
               if len(f.path)==3 and f.path[0]=="sequences" and f.path[2]=="unlock_class"}
    rules = {}
    for f in fields("adventure_progression_unlocks.gon"):
        if f.path[0].startswith("class_unlock_") and len(f.path)==2:
            rules.setdefault(f.path[0],{})[f.path[1]] = f.value
    result = {}
    for task, values in rules.items():
        if "complete_chapter" not in values or "trigger_npc_sequence" not in values:
            continue
        sequence = values["trigger_npc_sequence"]
        result[values["complete_chapter"]] = dict(task=task,sequence=sequence,job=scripts[sequence])
    return result


def pool(classes):
    # 23D9D0 with R8B=0. Jester is moved to the end, Colorless is omitted.
    return [k for k in classes if k not in ("Jester","Colorless")] + (["Jester"] if "Jester" in classes else [])


def count(s):
    return s.get("blank_collars",(s.get("shops") or {}).get("class_count",0))


def check(s):
    jobs = catalog()["jobs"]
    base = s["classes"]
    require(isinstance(base,list) and all(type(k) is str and k in jobs for k in base)
            and len(set(base))==len(base),"已解锁职业列表无效或重复")
    n = count(s)
    require(type(n) is int and 0<=n<=2048,"空白项圈数量无效")
    extra = s.get("collar_classes",[])
    require(isinstance(extra,list) and len(extra)<=n and all(k=="" or type(k) is str and k in jobs
            and k!="Colorless" for k in extra),"空白项圈职业列表无效")
    pending = s.get("pending_classes",[])
    require(isinstance(pending,list) and all(type(k) is str and k in chapters() for k in pending)
            and len(set(pending))==len(pending),"职业解锁对话列表无效")


def complete(ctx,chapter):
    require(type(chapter) is str and chapter in chapters(),"未识别的职业解锁章节")
    row = chapters()[chapter]
    todo = ctx.s.setdefault("pending_classes",[])
    new = row["job"] not in ctx.s["classes"] and chapter not in todo
    if new:
        from .story import blank_story, mark, queue
        story = ctx.s.setdefault("story",blank_story())
        if [1,row["sequence"]] in story["played"]:
            new = False
        else:
            todo.append(chapter)
            mark(story,row["task"])
            queue(story,1,row["sequence"])
    ctx.assume("chapter")
    ctx.log("class_chapter",chapter=chapter,queued=new,**row)


def unlock(ctx,chapter):
    require(type(chapter) is str and chapter in ctx.s.get("pending_classes",[]),"尚无此职业解锁对话")
    row = chapters()[chapter]
    ctx.s["pending_classes"].remove(chapter)
    from .story import blank_story, record
    record(ctx.s.setdefault("story",blank_story()),1,row["sequence"])
    if row["job"] not in ctx.s["classes"]:
        ctx.s["classes"].append(row["job"])
    ctx.assume("chapter")
    ctx.log("class_unlock",chapter=chapter,**row)


def add(ctx):
    s = ctx.s
    n = count(s)
    require(n<2048,"空白项圈数量超出范围")
    s["blank_collars"] = n+1
    options = pool(s["classes"])
    job = ctx.r.pick(options) if options else ""
    existing = s.setdefault("collar_classes",[])
    existing.extend([""]*(n-len(existing)))
    existing.append(job)
    ctx.assume("collar")
    ctx.log("collar_buy",job=job,count=n+1)


def refresh(ctx):
    ctx.phase("class_roll")
    s = ctx.s
    n = count(s)
    options = pool(s["classes"])
    start = ctx.r.draws
    shared = ctx.r.roll(.1)
    # The shared branch selects a class before the loop tests the collar count.
    choices = [ctx.r.pick(options) if options else "" for _ in range(1 if shared else n)]
    extra = choices*n if shared else choices.copy()
    s["collar_classes"] = extra
    if n or not options:
        ctx.assume("collar")
    ctx.log("class_roll",shared=shared,count=n,choices=choices,assigned=extra,
            draws=ctx.r.draws-start)


def report(s):
    base = pool(s["classes"])
    n = count(s)
    m = len(base)
    p = .1/m+.9*(1-(1-1/m)**n) if n and m else 0.
    extra = list(s.get("collar_classes",[]))
    return dict(count=n,base=base,extra=extra,available=base+extra,unknown=n-len(extra)+extra.count(""),
                next_extra_probability=p,expected_draws=1+(.1+.9*n if m else 0.) if s.get("shops") else None,
                pending={k:chapters()[k] for k in s.get("pending_classes",[])})
