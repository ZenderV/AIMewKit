"""Bootstrap the simulator from the user's own game. Do not access saves."""

import argparse
from hashlib import file_digest
import json
from pathlib import Path
import re
from tempfile import TemporaryDirectory

from distribution.dev_game import GAME
from shared.gon import parse
from shared.gpak import directory, exact
from sim.home.core.catalog import BASE
from sim.home.core.inputs import verify_inputs

PACK_HASH = "2f45485c6956ff93349a31cdfa819142c3b8d1372469a886d1ee79f9cad24afc"


def voice_flags(stream, entries, data):
    # Read only the voice set metadata, never the recordings.
    keys = {
        f.path[1]
        for f in parse((data / "catgen.gon").read_text("utf-8-sig"))
        if f.path[0] == "voice_sets"
    }
    flags = ("cat_speaks", "cat_swears", "distinctly_male", "distinctly_female")
    result = {}
    for key in sorted(keys):
        entry = entries["audio/voices/" + key + ".gon"]
        stream.seek(entry.offset)
        text = exact(stream, entry.size).decode("utf-8-sig")
        meta = re.search(r"\bMeta\s*\{([^}]*)\}", re.sub(r"//[^\n]*", "", text))
        active = set(re.findall(r"\b(\w+)\s+true\b", meta[1])) if meta else set()
        result[key] = sum(1 << i for i, name in enumerate(flags) if name in active)
    return result


def prepare(game, base=BASE):
    target = base / "catalog"
    if target.exists():
        verify_inputs(target)
        print("已验证当前缓存，无需再次准备。")
        return
    with (game / "resources.gpak").open("rb") as stream:
        if file_digest(stream, "sha256").hexdigest() != PACK_HASH:
            raise ValueError("资源版本不符，需要 Steam Build 27561992。")
        stream.seek(0)
        entries = {e.path: e for e in directory(stream)}
        base.mkdir(parents=True, exist_ok=True)
        with TemporaryDirectory(dir=base) as scratch:
            folder = Path(scratch) / "catalog"
            for name, item in entries.items():
                if name.startswith("data/"):
                    dest = folder / name
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    stream.seek(item.offset)
                    with dest.open("xb") as output:
                        output.write(exact(stream, item.size))
            flags = voice_flags(stream, entries, folder / "data")
            (folder / "voices.json").write_bytes(json.dumps(flags, sort_keys=True).encode())
            verify_inputs(folder)
            folder.rename(target)
    print("模拟器准备完成，已验证 238 份数据和 207 组声音属性。")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--game", type=Path, default=GAME, help="包含 resources.gpak 的游戏目录")
    try:
        prepare(cli.parse_args().game)
    except (OSError, ValueError) as exc:
        cli.error(str(exc))
