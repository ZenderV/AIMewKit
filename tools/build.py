"""Build the complete Windows player package or the opt-in preview from a clone."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


# Zig otherwise targets the build machine, including optional SIMD extensions.
# Apply to every compilation AND link, including Zig's implicit runtime objects.
WINDOWS_X64 = ("-target", "x86_64-windows-gnu", "-mcpu=baseline")


def compiler_env():
    temp = ROOT / "build" / "zig-temp"
    temp.mkdir(parents=True, exist_ok=True)
    # Only update build settings. Reassigning empty variables removes them on Windows.
    return dict(TEMP=str(temp), TMP=str(temp), TMPDIR=str(temp),
                ZIG_GLOBAL_CACHE_DIR=str(ROOT/"build/zig-global"),
                ZIG_LOCAL_CACHE_DIR=str(ROOT/"build/zig-local"))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--game", type=Path, required=True, help="包含 Mewgenics.exe 和 resources.gpak 的目录")
    cli.add_argument("--offline", action="store_true", help="使用已校验的本地依赖缓存")
    cli.add_argument("--test", action="store_true", help="测试安装与卸载，预览版则运行合成家园测试")
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument("--shared-preview", action="store_true", help="编译只读对照 DLL")
    mode.add_argument("--shared-player", action="store_true", help="编译实际执行 pureX 分房、出征和 pureF 家具布置的开发 DLL")
    cli.add_argument("--output", type=Path, help="自选 ZIP 路径，目标须不存在")
    args = cli.parse_args()
    if os.name != "nt" or sys.maxsize < 2**32 or sys.version_info < (3, 11) or not __debug__:
        cli.error("请使用 Windows x64 和 Python 3.11+，保持断言开启。")
    if not shutil.which("git"):
        cli.error("请安装 Git。")
    game = args.game.resolve()
    for name in ("Mewgenics.exe", "resources.gpak"):
        if not (game/name).is_file():
            cli.error(f"缺少 {name}")
    development = args.shared_preview or args.shared_player
    if development and args.output:
        cli.error("开发预览不生成玩家包。")
    from distribution.versions import RELEASE
    archive = (args.output or ROOT/f"releases/AIMewKit-v{RELEASE}.zip").resolve()
    if not development:
        if archive.suffix.lower() != ".zip" or archive.exists() or archive.is_relative_to(game):
            cli.error("请用 --output 指定游戏目录外尚不存在的 ZIP 路径。")
        if not (Path(os.environ["WINDIR"])/"Microsoft.NET/Framework64/v4.0.30319/csc.exe").is_file():
            cli.error("缺少 .NET Framework 4.x x64 csc.exe")
    env = dict(os.environ, **compiler_env(), AIMEWKIT_GAME=str(game), AIMEWKIT_ARCHIVE=str(archive))

    def run(module, *options):
        print(">>", module, *options, flush=True)
        subprocess.run([sys.executable, "-B", "-X", "utf8", "-u", "-m", module, *options],
                       cwd=ROOT, env=env, check=True)

    flags = ["--compile"]
    if args.offline:
        flags.append("--offline")
    if args.shared_preview:
        flags.append("--shared-preview")
    if args.shared_player:
        flags.append("--shared-player")
    run("distribution.port", *flags)
    if not development:
        run("distribution.package_portable")
    if args.test:
        run("tests.cpu")
        if development:
            run("tests.preview", *(["--shared-player"] if args.shared_player else []))
        else:
            run("tests.preview", "--release")
            run("tests.installer")


if __name__ == "__main__":
    main()
