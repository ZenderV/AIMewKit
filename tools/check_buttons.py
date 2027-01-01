"""Build the standalone, read-only Windows v0.1.11 support utility."""

from pathlib import Path
import argparse
import hashlib
import os
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "distribution/support/CheckButtons.cs"
OUT = ROOT / "build/support"
CSC = Path(os.environ["WINDIR"]) / "Microsoft.NET/Framework64/v4.0.30319/csc.exe"
ARCHIVE = ROOT / "releases/AIMewKit-v0.1.11.zip"
NAME = "AIMewKit-v0.1.11-按钮检测"


def compile_app(dest, harness=None):
    flags = ["/target:winexe"] if not harness else ["/target:exe", "/main:Test", harness]
    subprocess.run(
        [
            CSC,
            "/nologo",
            "/codepage:65001",
            "/platform:x64",
            "/optimize+",
            "/r:System.Windows.Forms.dll",
            "/r:System.Drawing.dll",
            "/out:" + str(dest),
            *flags,
            SRC,
        ],
        check=True,
        cwd=dest.parent,
    )


def test(archive, game):
    if (
        hashlib.sha256(archive.read_bytes()).hexdigest()
        != "4c6501526e8d26a239f41a8432704f7cbd46c618d1d3baf167c42911f810d4fd"
    ):
        raise ValueError("Use the original v0.1.11 Release ZIP for this test")
    with tempfile.TemporaryDirectory(dir=OUT) as folder:
        temp = Path(folder)
        target = temp / "测试目录 Private-Path"
        target.mkdir()
        harness = temp / "Test.cs"
        harness.write_text(
            r"""
using System;
using System.IO;
using System.Collections.Generic;
class Test {
    static void Main(string[] args) {
        string dir=args[0], state=args[1];
        var set=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        if (state=="other") set.Add(Path.Combine(dir,@"other\version.dll"));
        if (state=="loader" || state=="plugin") set.Add(Path.Combine(dir,"VERSION.DLL"));
        if (state=="plugin") set.Add(Path.Combine(dir,@"mods\RoomCatList\RoomCatList.dll"));
        string report=CheckButtons.Report(dir,state=="offline"?null:set,DateTime.UtcNow.AddMinutes(-2),"test");
        if (report.Contains("Private-Path") || report.Contains("private-log") || !report.Contains(args[2]+"  "))
            throw new Exception(report);
        Console.WriteLine("OK "+args[2]);
    }
}
""",
            encoding="utf-8-sig",
        )
        exe = temp / "test.exe"
        compile_app(exe, harness)

        def check(state, code):
            before = [(p, p.stat().st_mtime_ns) for p in target.rglob("*")]
            subprocess.run([exe, target, state, code], check=True, timeout=20)
            assert before == [(p, p.stat().st_mtime_ns) for p in target.rglob("*")]

        check("offline", "G1")
        for filename in ("Mewgenics.exe", "resources.gpak"):
            os.link(game / filename, target / filename)
        check("offline", "F1")
        with zipfile.ZipFile(archive) as z:
            z.extractall(temp)
        subprocess.run(
            [temp / "AIMewKit-v0.1.11/安装养猫助手.exe", target / "Mewgenics.exe"], check=True, timeout=60
        )
        check("offline", "D0")
        check("other", "L1")
        check("loader", "L2")
        check("plugin", "H1")
        log = target / "mods/RoomCatList/MewKit-daily-temp.log"
        log.write_text("private-log")
        os.utime(log, (1000000000, 1000000000))
        check("plugin", "H1")
        log.touch()
        check("plugin", "H2")
        (target / "mods/RoomCatList/RoomCatList.dll").unlink()
        check("loader", "F2")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--test", action="store_true")
    cli.add_argument("--game", type=Path)
    cli.add_argument("--archive", type=Path, default=ARCHIVE)
    args = cli.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)
    exe = OUT / "家园按钮检测.exe"
    compile_app(exe)
    if args.test:
        if not args.game:
            cli.error("--test requires --game on the same drive")
        test(args.archive, args.game.resolve())
    package = OUT / (NAME + ".zip")
    with zipfile.ZipFile(package, "w", zipfile.ZIP_DEFLATED) as z:
        z.write(exe, exe.name)
        z.write(SRC, SRC.name)
        z.writestr("使用说明.txt", (ROOT / "docs/BUTTONS.md").read_text("utf8").encode("utf-8-sig"))
    digest = hashlib.sha256(package.read_bytes()).hexdigest()
    package.with_suffix(".zip.sha256").write_text(digest + "  " + package.name + "\n", encoding="utf8")
    print(package.name, digest)


if __name__ == "__main__":
    main()
