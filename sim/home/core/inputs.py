"""Verify an exact, locally generated simulation catalogue. No save files needed."""

from hashlib import sha256
from pathlib import Path

DATA_HASH = "3191ac2e547a098d8f82063e87d10e640d0521d49749e854d6b03dfb759c2c88"
VOICE_HASH = "1f8e42208e77605c9a57dace38edba441c4858d8220a574299e95e45c3b9c605"


def verify_inputs(folder: Path):
    root = folder / "data"
    data = sha256()
    count = 0
    if not root.is_dir():
        raise ValueError('请先运行 python -m tools.prepare_sim --game "游戏目录"')
    for path in sorted(root.rglob("*"), key=Path.as_posix):
        if path.is_symlink() or path.is_junction():
            raise ValueError("模拟器数据目录不能包含链接")
        if path.is_file():
            count += 1
            data.update(
                path.relative_to(root).as_posix().encode() + b"\0" + sha256(path.read_bytes()).digest()
            )
    meta = folder / "voices.json"
    if (
        count != 238
        or data.hexdigest() != DATA_HASH
        or not meta.is_file()
        or meta.is_symlink()
        or sha256(meta.read_bytes()).hexdigest() != VOICE_HASH
    ):
        raise ValueError("本机数据与 Build 27561992 不符，请移走旧 catalog 目录后重新准备")
