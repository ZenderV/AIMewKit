"""Compile and run the synthetic home fixture against the dev player headers."""

from pathlib import Path
import os
import sys
import subprocess
from tempfile import TemporaryDirectory

import ziglang
from tools.build import compiler_env, ROOT as root
from distribution.versions import RELEASE, DEVELOPMENT, PREVIEW
live = "--shared-player" in sys.argv or "--release" in sys.argv
version = RELEASE if "--release" in sys.argv else DEVELOPMENT if live else PREVIEW
overlay = root / f"build/beta-27561992/player-{version}/overlay"


def fixture_headers(work):
    """Exercise the host's actual checks without linking the native action queue."""
    def source(name):
        path = root / "rooms/house" / name
        raw = (overlay / path.name).read_text("utf8")
        if raw != path.read_text("utf8"):
            raise RuntimeError(f"Rebuild the live player before testing {name}")
        return raw

    batch = source("daily/batch.inl")
    surplus = source("delivery/surplus.inl")
    build = batch[:batch.index('#include "player_arrival.inl"')]
    checked = batch[batch.index("bool mkChecked("):batch.index("#ifdef MK_PLAYER\nvoid playerTransferDone();")]
    candidates = surplus[:surplus.index("struct FightPreview")] + "}\n"
    consent = surplus[surplus.index("bool mkGiveConsent("):surplus.index("#endif\nbool mkSurplus(")]
    (work / "player_checks.inl").write_text(build + checked + candidates + consent, encoding="utf8")


def main():
    from tests.furniture import verify
    verify(overlay.parent/"puref.dll")
    assert b"aimewkit_puref\0" in (overlay.parent/"RoomCatList.dll").read_bytes()
    for source in [*(root / "rooms/decision").glob("px*"), *(root / "rooms/player").glob("player_px_*")]:
        if source.read_text("utf8") != (overlay / source.name).read_text("utf8"):
            raise RuntimeError(f"Rebuild the shared preview before testing {source.name}")
    if live:
        from tests.player_pf import verify as verify_pf
        verify_pf(overlay)
    with TemporaryDirectory(dir=root / "build") as work:
        if live:
            fixture_headers(Path(work))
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
                *(["-DMK_PX_LIVE","-DMK_PF_LIVE"] if live else []),
                "-fms-extensions",
                "-DIMGUI_USE_WCHAR32",
                "-I" + str(overlay),
                "-I" + str(work),
                root / "tests/preview.cpp",
                "-o",
                exe,
            ],
            env=dict(os.environ, **compiler_env()),
            cwd=work,
            check=True,
        )
        subprocess.run([exe], cwd=work, env=dict(os.environ, TEMP=work, TMP=work), check=True, timeout=60)


if __name__ == "__main__":
    main()
