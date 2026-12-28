"""python -m sim.home --help"""
import argparse
import json
from pathlib import Path
import sys

from . import __version__, apply, demo, layout, retention, public_catalog, run, batch, pair_report, inspect, reseed
from sim.home.api.server import serve


def main():
    parser = argparse.ArgumentParser(description="MewKit 局外养成模拟器")
    parser.add_argument("--version", action="version", version=f"MewKit 家园推演 {__version__}")
    parser.add_argument("command", choices=("serve", "demo", "catalog", "inspect", "trip", "layout", "retention", "pair", "apply", "step", "run", "batch"))
    parser.add_argument("--port", type=int, default=8786)
    parser.add_argument("--open", action="store_true")
    parser.add_argument("--input", "-i", help="JSON 初态或前一次结果。- 表示 stdin")
    parser.add_argument("--output", "-o", type=Path)
    parser.add_argument("--seed", type=int)
    parser.add_argument("--aux-seed", type=int, help="指定独立次流初始种子")
    parser.add_argument("--stream", choices=("main", "aux"), default="main", help="批量改变哪条随机流")
    parser.add_argument("--nights", "-n", type=int, default=1)
    parser.add_argument("--count", type=int, default=10)
    parser.add_argument("--candidates", type=int, help="留存试算的全屋候选幼猫数")
    parser.add_argument("--exempt", type=int, help="其中来自豁免房间的数量")
    parser.add_argument("--room", help="覆盖输入的 room，缺省为 Floor1_Large")
    parser.add_argument("--ids", type=int, nargs=2, help="覆盖输入的 first、second，缺省为 1 2")
    parser.add_argument("--trace", action="store_true")
    parser.add_argument("--summary", action="store_true")
    a = parser.parse_args()
    from .core.catalog import verify
    try:
        verify()
    except ValueError as exc:
        parser.error(str(exc))
    if a.command == "serve":
        return serve(a.port, a.open)
    immediate = None
    request = {}
    if a.input:
        raw = sys.stdin.buffer.read() if a.input == "-" else Path(a.input).read_bytes()
        data = json.loads(raw.decode("utf-8-sig"))
        if not isinstance(data,dict):
            parser.error("输入应为场景或包含 state 的对象")
        if "state" in data:
            request = data
        s = data.get("state", data)
        if "state" in data and "actions" in data and a.command in ("apply","step","run"):
            immediate = data["actions"]
            if not isinstance(immediate,list) or not all(isinstance(x,dict) for x in immediate):
                parser.error("外层 actions 必须为行动对象数组")
    else:
        s = demo()
    s = reseed(s, seed=a.seed, aux_seed=a.aux_seed)
    if a.command == "demo":
        result = s
    elif a.command == "apply":
        if immediate is None:
            parser.error("apply 需要 -i 指定包含 state、actions 的 JSON")
        result = apply(s, immediate)
    elif a.command == "trip":
        from sim.home.household.trips import plan_trip
        if not a.input:
            parser.error("trip 需要 -i 指定包含 state、day、members 的 JSON")
        result = plan_trip(s,data["day"],data["members"],loot=data.get("loot"),adventures=data.get("adventures"),
                           chapters=data.get("chapters"),victory=data.get("victory",False),
                           failure=data.get("failure"),casualties=data.get("casualties"),
                           final_chapter=data.get("final_chapter"))
    elif a.command == "catalog":
        result = public_catalog()
    elif a.command == "inspect":
        result = inspect(s)
    elif a.command == "layout":
        room = a.room if a.room is not None else request.get("room", "Floor1_Large")
        result = layout(s, room, request.get("anchors"))
    elif a.command == "retention":
        candidates = a.candidates if a.candidates is not None else request.get("candidates")
        exempt = a.exempt if a.exempt is not None else request.get("exempt", 0)
        if candidates is None:
            parser.error("retention 需要 --candidates 或 JSON 中的 candidates")
        result = retention(s, candidates, exempt)
    elif a.command == "pair":
        ids = a.ids
        if ids is None:
            if ("first" in request) != ("second" in request):
                parser.error("pair 需要同时指定 first 和 second")
            ids = [request.get("first",1),request.get("second",2)]
        result = pair_report(s, *ids, study=request.get("study"))
    elif a.command == "batch":
        start = a.seed if a.stream == "main" else a.aux_seed
        start = 42 if start is None else start
        result = batch(s, range(start, start+a.count), a.nights, stream=a.stream)
    else:
        result = run(s, 1 if a.command == "step" else a.nights, actions=immediate or (),
                     trace=a.trace, detail=not a.summary)
    text = json.dumps(result, ensure_ascii=False, indent=2, allow_nan=False)+"\n"
    if a.output:
        if a.output.suffix.lower() != ".json" or (a.input and a.input != "-" and
                a.output.resolve() == Path(a.input).resolve()):
            parser.error("输出仅支持另存为 JSON 文件")
        a.output.write_text(text, encoding="utf-8")
    else:
        sys.stdout.buffer.write(text.encode("utf-8"))


if __name__ == "__main__":
    main()
