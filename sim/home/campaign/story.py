"""Home-side chapter consequences. Original data and scope in chapter 23."""
from functools import lru_cache
import struct

from sim.home.core.catalog import fields
from .collars import chapters
from sim.home.core.state import require

# IDs of the speakers, independent of which map triggered the sequence.
SPEAKERS = {"beanies":0,"butch":1,"tink":2,"frank":3,"jack":4,"tracy":5,"organ":6,"steven":7}
TRACK = "_chaptertrack_"


@lru_cache(maxsize=1)
def rules():
    rows = {}
    for f in fields("adventure_progression_unlocks.gon"):
        task,*keys = f.path
        if not keys or not (task.startswith("map_unlock_") or task=="unlock_beanies"):
            continue
        row = rows.setdefault(task,dict(needs=[],later=[]))
        key = keys[0]
        if key in ("complete_chapter","complete_chapters"):
            row["needs"].append(f.value)
        elif key=="trigger_npc_sequence_tomorrow":
            row["later"].append(f.value)
        elif key=="popup" and keys[1:]==["prompt"]:
            row["popup"] = f.value
        elif key in ("trigger_npc_sequence","set_mapgen_flag","set_savefile_flag",
                     "unlock_npc_tomorrow","queue_cutscene_immediate"):
            row[key] = f.value
    return {k:v for k,v in rows.items() if v["needs"]}


@lru_cache(maxsize=1)
def destinations():
    from .beanies import rules as mission_rules
    return tuple(dict.fromkeys([*chapters(),*(k for r in rules().values() for k in r["needs"]),
                                *mission_rules()["destinations"]]))


def blank_story():
    return dict(pending=[],played=[],unlocks=[],popups=[],map_flags=[],flags=[],tomorrow=[],
                visited=[],contacts_tomorrow=[],flags_tomorrow=[],
                tracks={k:[] for k,row in rules().items() if len(row["needs"])>1},
                beanies=dict(unlocked=False,accepting=False,scheduled=False))


def pairs(blob,pos):
    from sim.home.core.strings import string_at
    require(0<=pos<=len(blob)-8,"剧情表头截断")
    count, = struct.unpack_from("<Q",blob,pos)
    pos += 8
    require(count<=(len(blob)-pos)//12,"剧情表长度异常")
    result = []
    for _ in range(count):
        require(pos+12<=len(blob),"剧情条目截断")
        npc, = struct.unpack_from("<i",blob,pos)
        key,pos = string_at(blob,pos+4)
        result.append([npc,key])
    return result,pos


def from_blob(blob,pos,props,records,recovery=None,missions=None):
    """NPC v43/v45, from the end of the collar vector through +8A0."""
    from sim.home.core.strings import names
    story = blank_story()
    abilities,pos = names(blob,pos)
    passives,pos = names(blob,pos)
    if missions is not None:
        missions.update(abilities=abilities,passives=passives)
        if "rng" in records[0]:
            missions["rng"] = records[0]["rng"]
    require(pos+4<=len(blob),"出征损失计数截断")
    if recovery is not None:
        recovery["pending_favor"], = struct.unpack_from("<i",blob,pos)
        recovery["tips"] = props.get("sfunlockcounter_trigger_butch_tips",0)
    pos += 4
    for key in ("pending","played"):
        story[key],pos = pairs(blob,pos)
    for key in ("unlocks","popups"):
        story[key],pos = names(blob,pos)
    story["map_flags"] = sorted(k[8:] for k,v in props.items() if k.startswith("mapflag_") and v)
    story["flags"] = sorted({r["set_savefile_flag"] for r in rules().values()
                             if props.get(r.get("set_savefile_flag"))})
    for task in story["tracks"]:
        prefix = task+TRACK
        story["tracks"][task] = sorted(k[len(prefix):] for k,v in props.items() if k.startswith(prefix) and v)
    story["beanies"].update(unlocked=records[0]["unlocked"],accepting=records[0]["accepting"])
    return read_tail(blob,pos,story,recovery,missions)


def skip_stats(blob,pos,strings,ints):
    from sim.home.core.strings import string_at
    require(0<=pos<=len(blob)-8,"章节统计表头截断")
    n, = struct.unpack_from("<Q",blob,pos)
    pos += 8
    require(n<=(len(blob)-pos)//(8*strings+4*ints),"章节统计长度异常")
    for _ in range(n):
        for _ in range(strings):
            _,pos = string_at(blob,pos)
        pos += 4*ints
    return pos


def read_tail(blob,pos,story,recovery=None,missions=None):
    from sim.home.core.strings import names, string_at
    from .shops import tracy_tasks
    pos = skip_stats(blob,pos,1,2)       # +560
    _,pos = names(blob,pos)             # +578
    story["visited"],pos = names(blob,pos)  # +860
    _,pos = names(blob,pos)             # +788
    end = skip_stats(blob,pos,2,5)       # +878
    if missions is not None:
        pos += 8
        while pos<end:
            key,pos = string_at(blob,pos)
            _,pos = string_at(blob,pos)
            count, = struct.unpack_from("<i",blob,pos+8)
            if count>0 and key not in missions["completed"]:
                missions["completed"].append(key)
            pos += 20
    pos = end
    remaining,pos = names(blob,pos)
    issued,pos = names(blob,pos)
    order = remaining+issued[::-1]
    require(not order or sorted(order)==sorted(tracy_tasks()[1]),"存档神像组不完整")
    contacts,pos = names(blob,pos+3)     # +7A0
    story["beanies"]["scheduled"] = "beanies" in contacts
    story["contacts_tomorrow"] = [k for k in contacts if k!="beanies"]
    _,pos = string_at(blob,pos)          # +5B0, never retain the display name
    pos += 2
    history,pos = names(blob,pos)
    active,pos = names(blob,pos)
    if missions is not None:
        missions.update(history=history,active=active)
    _,pos = names(blob,pos)             # +800 day cutscenes
    _,pos = names(blob,pos)             # +7E8 night cutscenes
    require(pos+81<=len(blob),"冒险计数截断")
    adventures, = struct.unpack_from("<i",blob,pos)  # +700
    if recovery is not None:
        recovery["failures"], = struct.unpack_from("<i",blob,pos+4)
    story["tomorrow"],pos = names(blob,pos+81)
    story["flags_tomorrow"],pos = names(blob,pos)
    require(pos+8<=len(blob),"NPC 记录尾段截断")
    n, = struct.unpack_from("<Q",blob,pos)
    require(n<=(len(blob)-pos-8)//8,"来猫来源表截断")
    donors = [i for i, in struct.iter_unpack("<q",blob[pos+8:pos+8+8*n])]
    _,pos = string_at(blob,pos+8+8*n)    # +890 then +590
    _,pos = names(blob,pos)              # +818
    require(pos+4<=len(blob),"特殊来猫计数截断")
    counter, = struct.unpack_from("<i",blob,pos)  # +8A0
    return story,order,adventures,counter,donors


def install(s,story):
    s["story"] = story
    index = {v["sequence"]:k for k,v in chapters().items()}
    s["pending_classes"] = [index[name] for npc,name in story["pending"] if npc==1 and name in index]


def check(s):
    if "story" not in s:
        return
    story = s["story"]
    require(isinstance(story,dict),"剧情记录必须是对象")
    def strings(v):
        return isinstance(v,list) and all(isinstance(x,str) and x for x in v)
    for k in ("pending","played"):
        require(isinstance(story.get(k),list) and all(isinstance(p,list) and len(p)==2 and
                type(p[0]) is int and isinstance(p[1],str) and p[1] for p in story[k]), "对话队列格式无效")
    for k in ("unlocks","popups","map_flags","flags","tomorrow"):
        require(strings(story.get(k)),"剧情列表无效 "+k)
    for k in ("visited","contacts_tomorrow","flags_tomorrow"):
        require(strings(story.get(k,[])),"剧情列表无效 "+k)
    require(isinstance(story.get("tracks"),dict) and story["tracks"].keys()==blank_story()["tracks"].keys()
            and all(strings(v) for v in story["tracks"].values()),"章节记录无效")
    require(isinstance(story.get("beanies"),dict) and all(type(story["beanies"].get(k)) is bool
            for k in ("unlocked","accepting","scheduled")),"比尼斯博士状态无效")


def queue(story,npc,sequence):
    pair = [npc,sequence]
    if pair not in story["pending"] and pair not in story["played"]:
        story["pending"].append(pair)


def record(story,npc,sequence):
    pair = [npc,sequence]
    if pair in story["pending"]:
        story["pending"].remove(pair)
    if pair not in story["played"] and sequence!="organ_rename":
        story["played"].append(pair)


def mark(story,task):
    if task not in story["unlocks"]:
        story["unlocks"].append(task)
        story["unlocks"].sort()


def enqueue(story,sequence):
    npc = SPEAKERS[sequence.split("_",1)[0]]
    queue(story,npc,sequence)


def chapter(ctx,key):
    from .collars import complete
    require(type(key) is str and key in destinations(),"未知通关章节")
    story = ctx.s.setdefault("story",blank_story())
    ctx.assume("chapter")
    if key not in story.setdefault("visited",[]):
        story["visited"].append(key)
    from .beanies import empty
    done = ctx.s.setdefault("sidequests",empty())["completed"]
    if key not in done:
        done.append(key)
    if key in chapters():
        complete(ctx,key)
    triggered = []
    for task,rule in rules().items():
        if task in story["tracks"]:
            seen = story["tracks"][task]
            if key not in seen:
                seen.append(key)
                seen.sort()
            if not set(rule["needs"])<=set(seen):
                continue
        elif key not in rule["needs"]:
            continue
        if task in story["unlocks"]:
            continue
        mark(story,task)
        triggered.append(task)
        for name,field in (("set_mapgen_flag","map_flags"),("set_savefile_flag","flags")):
            if name in rule and rule[name] not in story[field]:
                story[field].append(rule[name])
                story[field].sort()
        if rule.get("unlock_npc_tomorrow")=="beanies":
            story["beanies"]["scheduled"] = True
        if "trigger_npc_sequence" in rule:
            enqueue(story,rule["trigger_npc_sequence"])
        story["tomorrow"].extend(rule["later"])
        if "popup" in rule:
            story["popups"].append(task)
        ctx.log("story_unlock",task=task,chapter=key,rule=rule.copy())
    ctx.log("chapter",chapter=key,triggered=triggered)


@lru_cache(maxsize=1)
def victory_rules():
    rows = {}
    for f in fields("adventure_progression_unlocks.gon"):
        if len(f.path)==2 and f.path[0] in ("unlock_jack","unlock_tracy"):
            rows.setdefault(f.path[0],{})[f.path[1]] = f.value
    return {k:v for k,v in rows.items() if v.get("complete_adventure")=="anywhere"}


def victory(ctx):
    from .gifts import access_for
    story = ctx.s.setdefault("story",blank_story())
    access = access_for(ctx.s)
    ctx.assume("chapter")
    ctx.log("adventure_complete")
    for task,row in victory_rules().items():
        npc = row["unlock_npc_tomorrow"]
        if task in story["unlocks"] or access[npc.capitalize()]["unlocked"]:
            continue
        if not access[row["requires_unlocked_npc"].capitalize()]["unlocked"]:
            continue
        mark(story,task)
        if npc not in story.setdefault("contacts_tomorrow",[]):
            story["contacts_tomorrow"].append(npc)
        if "trigger_npc_sequence" in row:
            enqueue(story,row["trigger_npc_sequence"])
        ctx.log("story_unlock",task=task,rule=row.copy())


def morning(ctx):
    story = ctx.s.get("story")
    if not story:
        return
    for flag in story.get("flags_tomorrow",[]):
        if flag not in story["flags"]:
            story["flags"].append(flag)
    story["flags"].sort()
    story["flags_tomorrow"] = []
    for npc in story.get("contacts_tomorrow",[]):
        from .gifts import access_for
        from .quests import new_tutorial
        access = ctx.s.setdefault("npc_access",access_for(ctx.s))
        if npc.capitalize() in access:
            access[npc.capitalize()]["unlocked"] = True
            if npc=="jack":
                ctx.s.setdefault("jack_tutorial",new_tutorial())["available"] = True
            ctx.log("npc_available",npc=npc.capitalize())
        else:
            ctx.log("unmodeled_contact",npc=npc)
            ctx.assume("chapter")
    story["contacts_tomorrow"] = []
    if story["beanies"]["scheduled"]:
        story["beanies"].update(unlocked=True,scheduled=False)
        ctx.log("npc_available",npc="Beanies")
    for name in story["tomorrow"]:
        if name.split("_",1)[0] in SPEAKERS:
            enqueue(story,name)
            ctx.log("queued_dialog",sequence=name)
        else:
            ctx.log("unmodeled_dialog",sequence=name)
            ctx.assume("chapter")
    story["tomorrow"] = []


def finishable():
    return sorted({"organ_intro","butch_tips_intro"}|{name for rule in rules().values()
                   for name in rule["later"]+[rule.get("trigger_npc_sequence")] if name})


def finish(ctx,command):
    story = ctx.s.get("story")
    require(story,"没有剧情记录")
    if command["op"]=="dismiss_popup":
        task = command["task"]
        require(task in story["popups"],"提示已关闭或不存在")
        story["popups"].remove(task)
        ctx.log("popup_closed",task=task)
        return
    sequence = command["sequence"]
    require(type(sequence) is str and sequence in finishable(),"不支持此对话，请核对剧情类型")
    npc = SPEAKERS[sequence.split("_",1)[0]]
    require([npc,sequence] in story["pending"],"没有这条待播对话")
    if sequence=="organ_intro":
        from .recovery import visit
        visit(ctx)
    if sequence=="beanies_begin_accepting_cats":
        require(story["beanies"]["unlocked"],"尚未到达解锁日")
        story["beanies"]["accepting"] = True
    record(story,npc,sequence)
    ctx.assume("chapter")
    ctx.log("dialog_finished",sequence=sequence,npc=npc)
