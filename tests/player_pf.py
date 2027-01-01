"""Offline player-side pureF checks, optionally with local numbered PF2 replays."""

import argparse
import math
import os
import re
from pathlib import Path
from shutil import copyfile
import subprocess
from tempfile import TemporaryDirectory

import ziglang
from tools.build import compiler_env, ROOT as root


def compare(name, actual, expected):
    for i, (a, b) in enumerate(zip(actual.split(), expected.split(), strict=True)):
        if a != b and (max(len(a), len(b)) > 64 or not math.isclose(float(a), float(b), abs_tol=1e-11, rel_tol=1e-11)):
            raise AssertionError(f"{name} token {i}: {a!r} != {b!r}")


def simulator(work, binary):
    from sim.home import demo
    from sim.home.furniture.observations import definition, packet
    from sim.home.furniture.native import entry

    table = (binary.parent/"overlay/pf_catalog.generated.inl").read_text("utf8").splitlines()
    if not table:
        raise AssertionError("Missing furniture definitions")
    for row in table:
        name, raw = re.findall(r'"([^"]+)"', row)
        compare(name, raw, definition(name))
    print(f"{len(table)} furniture definitions matched the simulator")
    s = demo()
    s["cats"] = s["cats"][:2]
    for room in s["rooms"].values():
        room.update(items=[], anchors=[])
    for c in s["cats"]:
        c.update(stats=[7]*7, orientation=.1, libido=.75)
    s["cats"][0].update(rival=2, hostility=.3)
    s["inventory"] = {"set_spider_candelabra": 3}
    expected = packet(s, "single", {"Floor1_Large": "main"}, [("Floor1_Large", 1, 2)], ["set_spider_candelabra"]*3)
    compare("PF2", (work/"player.packet").read_text(), expected)
    compare("solver", (work/"player.answer").read_text(), entry(binary)(expected.encode()).decode())
    print("Synthetic player and simulator PF2 observations and solver output matched")


def host_fixture(overlay, work):
    """Use the actual click, player loop and batch setup. Replace native IO in the fixture."""
    def host(name):
        path = root/"rooms/house/daily"/name
        text = (overlay/name).read_text("utf8")
        if text != path.read_text("utf8"):
            raise RuntimeError(f"Stale host fixture {name}")
        return text

    control = host("control.inl")
    cycle = host("cycle.inl")
    batch = host("batch.inl")
    panel = (root/"rooms/ui/panel.inl").read_text("utf8")
    arrival = panel[panel.index("        const auto& t=mk.history.back();"):panel.index("        mkJournal.add(mk.day,\"移动 #")]
    click = control[control.index("mewkit::workflow::Recent mkRecent;"):control.index("bool mkKeepLiveHouse")]
    ready = cycle[cycle.index("bool mkPlayerReady"):cycle.index("#endif\nvoid mkCycle")]
    body = cycle[cycle.index("#ifdef MK_PLAYER\n    if(clickRun.starting"):cycle.index("#else\n    if(ctl.rooms&&ctl.roomDay")]
    setup = batch[batch.index("    expected=std::move(sources);"):batch.index('    Log("MK_BEGIN ')]
    finish = batch[batch.index("#ifdef MK_PLAYER\n    if(ok&&clickRun.mode==PlayerClick::Arrange&&executing==MKBatch::Admit)"):batch.index("}\nstd::string mkFingerprint(){")]
    build = batch[:batch.index('#include "player_arrival.inl"')]
    for name, source in {"arrival":arrival, "click": "#ifdef MK_PX_LIVE\n"+click, "ready":ready, "cycle":body+"#endif\n",
                         "batch":build, "setup":setup, "finish":finish}.items():
        (work/f"fixture_{name}.inl").write_text(source, encoding="utf8")


def verify(overlay, archive=None, compare_sim=False):
    for source in [root/"rooms/house/care/remains.inl", root/"rooms/player/player_house.inl",
                   root/"rooms/player/player_status.hpp", root/"rooms/player/player_workflow.hpp",
                   *(root/"rooms/player").glob("player_pf*"),
                   *((root/"rooms/furniture"/f"pf_{key}.hpp") for key in ("input","model","grid","pack"))]:
        if source.read_text("utf8") != (overlay/source.name).read_text("utf8"):
            raise RuntimeError(f"Rebuild --shared-player before testing {source.name}")
    with TemporaryDirectory(dir=root / "build") as folder:
        work = Path(folder)
        host_fixture(overlay, work)
        exe = work / "pf_live.exe"
        binary = overlay.parent/"puref.dll"
        copyfile(binary, work/"puref.dll")
        flags = "NDEBUG NOMINMAX MK_BETA_PURE MK_PLAYER MK_PX_SHARED MK_PX_PREVIEW MK_PX_LIVE MK_PF_LIVE IMGUI_USE_WCHAR32"
        subprocess.run([
            Path(ziglang.__file__).parent / "zig.exe", "c++", "-std=c++17", "-O0", "-mcpu=baseline",
            "-fno-sanitize=all", "-fms-extensions", *("-D"+x for x in flags.split()), "-I"+str(overlay), "-I"+str(work),
            root/"tests/pf_live.cpp", "-o", exe,
        ], cwd=work, env=dict(os.environ, **compiler_env()), check=True)
        subprocess.run([exe], cwd=work, check=True, timeout=60)
        if compare_sim:
            simulator(work, binary)
        if archive:
            count = len(list(archive.glob("*.in")))
            if not count:
                raise ValueError("Empty PF2 archive")
            subprocess.run([exe, str(count)], cwd=archive, check=True, timeout=240)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path)
    parser.add_argument("--sim", action="store_true")
    args = parser.parse_args()
    from distribution.versions import DEVELOPMENT
    verify(root / f"build/beta-27561992/player-{DEVELOPMENT}/overlay", args.archive, args.sim)
