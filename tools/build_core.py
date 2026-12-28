"""Build and test the real shared planner without installing a plugin."""

import argparse
from hashlib import file_digest
import os
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

from distribution.dev_game import GAME
from tools.build import compiler_env
from rooms.source_tree import include_args
from sim.home.core.catalog import DATA, ROOT, catalog
from tools.prepare_sim import PACK_HASH, prepare

REVISION = "66292cf741f69efed7a7c9a1f694b21981cbff67"
ORIGIN = "https://github.com/ether-zhang/Mewgenics-RoomCatList.git"
OUT = ROOT / "build/core"


def host_headers(host, output):
    if host is None:
        host = OUT / "host.git"
        if not host.exists():
            subprocess.run(["git", "init", "--bare", "-q", host], check=True)
        if subprocess.run(
            ["git", "-C", host, "cat-file", "-e", REVISION], capture_output=True
        ).returncode:
            subprocess.run(
                ["git", "-C", host, "fetch", "--no-tags", "--depth=1", ORIGIN, REVISION], check=True
            )
    # Take only these declarations from the pinned tree. No upstream scripts are run.
    for name in ("cat_moves.hpp", "game_reader.hpp", "cat_details.hpp", "localization.hpp"):
        blob = subprocess.check_output(
            ["git", "--no-replace-objects", "-C", host, "show", f"{REVISION}:src/{name}"]
        )
        (output / name).write_bytes(blob)


def tables(game, output):
    # The isolated generator process never touches the plugin's legacy input tree.
    from rooms.generators import skills

    skills.data = DATA
    from rooms.generators import routes, traits

    routes.DEFAULT = game / "resources.gpak"

    def emit(name, content):
        (output / name).write_text(content, encoding="utf8", newline="\n")

    records = traits.catalog()
    expected = {f"M/{slot}/{n}" for slot, parts in catalog()["parts"].items() for n in parts}
    if set(records) != expected or len(records) != 761:
        raise ValueError("Mutation keys do not match the simulator")
    traits.emit_values(records, emit)
    skills.generate(emit)
    routes.generate(emit)


def compiler(zig):
    if zig:
        return [str(zig.resolve())]
    if shutil.which("zig"):
        return ["zig"]
    import importlib.util

    if importlib.util.find_spec("ziglang"):
        return [sys.executable, "-m", "ziglang"]
    raise ValueError("需要 Zig，运行 python -m pip install ziglang==0.14.1 或指定 --zig")


def build(game, host, zig, rules_only=False):
    if not __debug__:
        raise ValueError("Please enable Python assertions")
    os.environ.update(compiler_env())
    cmd = compiler(zig)
    if rules_only:
        OUT.mkdir(exist_ok=True, parents=True)
        exe = OUT / ("rules.exe" if os.name == "nt" else "rules")
        subprocess.run(
            [
                *cmd,
                "c++", "-mcpu=baseline",
                "-std=c++17",
                "-O1",
                "-UNDEBUG",
                *include_args(),
                ROOT / "tests/rules.cpp",
                "-o",
                exe,
            ],
            cwd=OUT,
            check=True,
        )
        subprocess.run([exe], cwd=OUT, check=True, timeout=60)
        return
    pack = game / "resources.gpak"
    prepare(game)
    with pack.open("rb") as stream:
        if file_digest(stream, "sha256").hexdigest() != PACK_HASH:
            raise ValueError("Expected game build 27561992")
    OUT.mkdir(exist_ok=True, parents=True)
    exe = OUT / ("preview.exe" if os.name == "nt" else "preview")
    with TemporaryDirectory(dir=OUT) as tmp:
        headers = Path(tmp)
        host_headers(host, headers)
        tables(game, headers)
        subprocess.run(
            [
                *cmd,
                "c++", "-mcpu=baseline",
                "-std=c++17",
                "-O1",
                "-DNDEBUG",
                "-fno-sanitize=all",
                "-DNOMINMAX",
                "-DMK_BETA_PURE",
                "-DMK_PLAYER",
                "-DMK_PX_SHARED",
                "-DMK_PX_PREVIEW",
                "-fms-extensions",
                "-DIMGUI_USE_WCHAR32",
                *include_args(),
                "-I" + tmp,
                ROOT / "tests/preview.cpp",
                "-o",
                exe,
            ],
            cwd=OUT,
            check=True,
        )
    subprocess.run([exe], cwd=OUT, check=True, timeout=60)
    print("Shared planner compiled and tested locally.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=GAME)
    parser.add_argument(
        "--host", type=Path, help="Use an existing upstream Git checkout instead of fetching"
    )
    parser.add_argument("--zig", type=Path)
    parser.add_argument(
        "--rules-only", action="store_true", help="Test stock and party rules without game files"
    )
    args = parser.parse_args()
    try:
        build(args.game.resolve(), args.host, args.zig, args.rules_only)
    except (ValueError, OSError, subprocess.CalledProcessError) as exc:
        parser.error(str(exc))
