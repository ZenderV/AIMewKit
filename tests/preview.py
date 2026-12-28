"""Compile and run the synthetic home fixture against the dev player headers."""

import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

root = Path(__file__).resolve().parents[1]
dev = root / "build/dev"
overlay = root / "build/beta-27561992/player-0.2.0-dev.1/overlay"


def main():
    for source in [*(root / "rooms/decision").glob("px_*"), root / "rooms/player/player_px_preview.inl"]:
        if source.read_text("utf8") != (overlay / source.name).read_text("utf8"):
            raise RuntimeError(f"Rebuild the shared preview before testing {source.name}")
    env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(dev / "cache"), ZIG_LOCAL_CACHE_DIR=str(dev / "obj"))
    with TemporaryDirectory(dir=root / "build") as work:
        exe = Path(work) / "preview.exe"
        subprocess.run(
            [
                dev / "zigcompiler/ziglang/zig.exe",
                "c++",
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
                "-I" + str(overlay),
                root / "tests/preview.cpp",
                "-o",
                exe,
            ],
            env=env,
            cwd=work,
            check=True,
        )
        subprocess.run([exe], cwd=work, check=True, timeout=60)


if __name__ == "__main__":
    main()
