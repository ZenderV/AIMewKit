"""Build the native pureF solver using the HiGHS revision pinned by SciPy 1.16.3."""

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import os
import re
import subprocess
import ziglang

from tools.build import ROOT, WINDOWS_X64, compiler_env
from tools.check_cpu import check

REV = "222cce79a2bca866dbfbcd91b55da11336ae88f4"
ZIG = Path(ziglang.__file__).parent / "zig.exe"
OUT = ROOT / "build/puref"
SRC = ROOT / "build/highs-src"
# Never reuse objects archived by older host-native builds.
OBJ = OUT / "x64-baseline"
LIB = OBJ / "highs.a"


def run(*args, cwd=ROOT):
    if args[0] == ZIG and args[1] in ("cc", "c++"):
        args = (*args[:2], *WINDOWS_X64, *args[2:])
    subprocess.run(args, cwd=cwd, env=ENV, check=True)


ENV = dict(os.environ, **compiler_env())


def solver(offline=False):
    if subprocess.check_output([ZIG, "version"], env=ENV).strip() != b"0.14.1":
        raise ValueError("Expected Zig 0.14.1")
    OBJ.mkdir(parents=True, exist_ok=True)
    if not (SRC / ".git").exists():
        if offline:
            raise FileNotFoundError("Missing pinned HiGHS checkout")
        run("git", "init", "-q", SRC)
    if (
        not offline
        and subprocess.run(
            ["git", "rev-parse", "--verify", "--quiet", "HEAD"], cwd=SRC, stdout=subprocess.DEVNULL
        ).returncode
    ):
        run("git", "fetch", "--depth=1", "https://github.com/ERGO-Code/HiGHS.git", REV, cwd=SRC)
        run("git", "checkout", "-q", REV, cwd=SRC)
    if subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=SRC).decode().strip() != REV:
        raise ValueError("Incorrect HiGHS revision")
    run("git", "diff", "--exit-code", "HEAD", cwd=SRC)
    config = OUT / "HConfig.h"
    text = (SRC / "src/HConfig.h.meson.in").read_text()
    for macro in ("FAST_BUILD", "HIGHS_HAVE_MM_PAUSE", "HIGHS_HAVE_BUILTIN_CLZ"):
        text = text.replace("#mesondefine " + macro, "#define " + macro + " 1")
    text = re.sub(r"#mesondefine \w+", "", text).replace("_HIGHS_GITHASH_", REV)
    for key, value in zip(("MAJOR", "MINOR", "PATCH"), ("1", "8", "0")):
        text = text.replace("@HIGHS_VERSION_" + key + "@", value)
    if not config.exists() or config.read_text() != text:
        config.write_text(text)
    sources = re.findall(
        r"^\s*'([\w./+-]+\.(?:cpp|cc|c))',?",
        (SRC / "src/meson.build").read_text().split("highslib_srcs =")[0],
        re.M,
    )

    def compile_one(src):
        obj = OBJ / (src.replace("/", "_") + ".obj")
        if obj.exists() and obj.stat().st_mtime > max(config.stat().st_mtime, Path(__file__).stat().st_mtime):
            return obj
        args = ["cc"] if src.endswith(".c") else ["c++", "-std=c++17"]
        run(
            ZIG,
            *args,
            "-O2",
            "-fno-sanitize=all",
            "-DNDEBUG",
            "-ffp-contract=off",
            "-I" + str(OUT),
            "-Isrc",
            "-Iextern",
            "-Iextern/pdqsort",
            "-Iextern/filereaderlp",
            "-c",
            "src/" + src,
            "-o",
            obj,
            cwd=SRC,
        )
        return obj

    print("HiGHS", REV, len(sources))
    if not sources or len(sources) != len(set(sources)):
        raise ValueError("Invalid HiGHS source list")
    with ThreadPoolExecutor(8) as pool:
        objects = list(pool.map(compile_one, sources))
    run(ZIG, "ar", "rcs", LIB.name, *(o.name for o in objects), cwd=OBJ)
    print(LIB, LIB.stat().st_size)
    return LIB


def build(destination=OUT, offline=False):
    lib = solver(offline)
    destination.mkdir(parents=True, exist_ok=True)
    notices = [
        "LICENSE.txt",
        "extern/filereaderlp/LICENSE",
        "extern/pdqsort/license.txt",
        "extern/LICENCE_1_0.txt",
    ]
    text = "\n".join(f"{name}\n{(SRC / name).read_text('utf8')}" for name in notices)
    (destination / "HiGHS-notices.txt").write_text(text, encoding="utf8")
    obj = OUT / "puref.obj"
    run(
        ZIG,
        "c++",
        "-std=c++17",
        "-O2",
        "-fno-sanitize=all",
        "-DNDEBUG",
        "-ffp-contract=off",
        "-Ibuild/puref",
        "-Ibuild/highs-src/src",
        "-c",
        "rooms/furniture/puref.cpp",
        "-o",
        obj,
    )
    # Standalone test entry and preview use the same object and static library.
    run(ZIG, "c++", "-shared", "-O2", "-fno-sanitize=all", "-s", obj, lib, "-o", destination / "puref.dll")
    check(destination / 'puref.dll')
    return [obj, lib]


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--offline", action="store_true")
    cli.add_argument("--test", action="store_true")
    args = cli.parse_args()
    build(offline=args.offline)
    if args.test:
        from tests.furniture import verify

        verify(OUT / "puref.dll")
