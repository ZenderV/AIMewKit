"""Compile and run the synthetic home fixture against the dev player headers."""

from pathlib import Path
import os
import subprocess
from tempfile import TemporaryDirectory

import ziglang
from tools.build import compiler_env, ROOT as root
overlay = root / "build/beta-27561992/player-0.2.0-dev.3.1/overlay"


def main():
    from tests.furniture import verify
    verify(overlay.parent/"puref.dll")
    assert b"aimewkit_puref\0" in (overlay.parent/"RoomCatList.dll").read_bytes()
    for source in [*(root / "rooms/decision").glob("px_*"), *(root / "rooms/player").glob("player_px_*")]:
        if source.read_text("utf8") != (overlay / source.name).read_text("utf8"):
            raise RuntimeError(f"Rebuild the shared preview before testing {source.name}")
    with TemporaryDirectory(dir=root / "build") as work:
        exe = Path(work) / "preview.exe"
        subprocess.run(
            [
                Path(ziglang.__file__).parent / "zig.exe",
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
                "-I" + str(overlay),
                root / "tests/preview.cpp",
                "-o",
                exe,
            ],
            env=dict(os.environ, **compiler_env()),
            cwd=work,
            check=True,
        )
        subprocess.run([exe], cwd=work, check=True, timeout=60)


if __name__ == "__main__":
    main()
