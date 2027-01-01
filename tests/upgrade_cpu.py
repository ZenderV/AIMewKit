"""Upgrade regressions using the original v0.1.11 and v0.1.12 player archives."""

import os
import shutil
import subprocess
import zipfile
from tempfile import TemporaryDirectory
from pathlib import Path
from unittest.mock import patch

from distribution import package_portable as pkg
from tools.check_cpu import check, verify


def main():
    archive = pkg.root / "releases/AIMewKit-v0.1.11.zip"
    assert (
        __debug__
        and pkg.sha(archive.read_bytes())
        == "4c6501526e8d26a239f41a8432704f7cbd46c618d1d3baf167c42911f810d4fd"
    )
    check(pkg.archive)
    with TemporaryDirectory(dir=pkg.build) as folder:
        temp = Path(folder)
        target = temp / "本地测试"
        target.mkdir()
        game = target / "Mewgenics.exe"
        shutil.copyfile(pkg.game / game.name, game)
        os.link(pkg.game / "resources.gpak", target / "resources.gpak")
        with zipfile.ZipFile(archive) as z:
            z.extractall(temp)
        with zipfile.ZipFile(pkg.archive) as z:
            z.extractall(temp)
        old = temp / "AIMewKit-v0.1.11"
        new = temp / pkg.name
        subprocess.run([old / "安装养猫助手.exe", game], check=True, timeout=60)
        dll = target / pkg.room / "RoomCatList.dll"
        pantry = target / pkg.pantry
        plugins = (dll, pantry)
        before = [p.read_bytes() for p in plugins]
        for path in plugins:
            try:
                verify(path.name, path.read_bytes())
            except ValueError as e:
                assert "AVX512F" in str(e), e
            else:
                raise AssertionError("Old binary unexpectedly passed")
            # Repackaging stale objects cannot bypass the binary check.
            bad = temp / "bad"
            bad.mkdir(exist_ok=True)
            for d in plugins:
                shutil.copyfile(d if d == path else pkg.build / d.name, bad / d.name)
            shutil.copyfile(pkg.build / "sidebar.json", bad / "sidebar.json")
            with patch.object(pkg, "build", bad), patch.object(pkg, "archive", temp / "blocked.zip"):
                try:
                    pkg.assemble()
                except ValueError as e:
                    assert "AVX512F" in str(e), e
                else:
                    raise AssertionError("Old plugin packaged")
                assert not pkg.archive.exists()
        prefs = dll.parent / "keep-settings.txt"
        prefs.write_text("unchanged")

        def upgrade(ok):
            p = subprocess.run([new / "安装养猫助手.exe", game], capture_output=True, timeout=60)
            assert p.returncode == (0 if ok else 1), p.stderr
            assert prefs.read_text() == "unchanged"

        with pantry.open("rb"):
            upgrade(False)
        assert [p.read_bytes() for p in plugins] == before
        assert not list(target.rglob("*.tmp")) and not list(target.rglob("*.bak"))
        upgrade(True)
        upgrade(True)
        for d, data in zip(plugins, before):
            assert d.read_bytes() == (new / "files" / d.relative_to(target)).read_bytes()
            backups = list(d.parent.glob(d.name + ".before-020-*.bak"))
            assert len(backups) == 1 and backups[0].read_bytes() == data
        subprocess.run([new / "卸载养猫助手.exe", "--uninstall", game], check=True, timeout=60)
        assert not any(d.exists() for d in plugins)
        assert len(list(target.rglob("*.bak"))) == 2 and prefs.read_text() == "unchanged"
    print("Old DLL rejection, locked second DLL rollback, upgrade, reinstall, backups and uninstall OK")


def upgrade_0112():
    archive = pkg.root / "releases/AIMewKit-v0.1.12.zip"
    assert __debug__ and pkg.sha(archive.read_bytes()) == (
        "d5c6a9442d34c6dc499e1895aa47568851d86ab3032257526c3dd4671c6f1555"
    )
    with TemporaryDirectory(dir=pkg.build) as folder:
        temp = Path(folder)
        target = temp / "升级测试"
        target.mkdir()
        game = target / "Mewgenics.exe"
        shutil.copyfile(pkg.game / game.name, game)
        os.link(pkg.game / "resources.gpak", target / "resources.gpak")
        for path in (archive, pkg.archive):
            with zipfile.ZipFile(path) as z:
                z.extractall(temp)
        old = temp / "AIMewKit-v0.1.12"
        new = temp / pkg.name
        subprocess.run([old / "安装养猫助手.exe", game], check=True, timeout=60)
        room = target / pkg.room
        dll = room / "RoomCatList.dll"
        before = dll.read_bytes()
        keep = room / "player-settings.txt"
        keep.write_text("unchanged")
        for _ in range(2):
            subprocess.run([new / "安装养猫助手.exe", game], check=True, timeout=60)
        assert dll.read_bytes() == (pkg.build / dll.name).read_bytes()
        assert (room / "licenses/HiGHS-notices.txt").read_bytes() == (pkg.build / "HiGHS-notices.txt").read_bytes()
        backups = list(target.rglob("*.bak"))
        assert len(backups) == 1 and backups[0].read_bytes() == before
        subprocess.run([new / "卸载养猫助手.exe", "--uninstall", game], check=True, timeout=60)
        assert keep.read_text() == "unchanged" and backups[0].read_bytes() == before
        assert not dll.exists() and not (target / pkg.pantry).exists()
    print("v0.1.12 upgrade, reinstall, single backup and uninstall OK")


if __name__ == "__main__":
    main()
    upgrade_0112()
