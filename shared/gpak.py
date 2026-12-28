"""Read the GPAK directory and export game data only, preserving source bytes."""

import csv
import hashlib
import os
import struct
import zlib
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEFAULT = ROOT.parent / "本体文件" / "resources.gpak"


@dataclass(frozen=True)
class Entry:
    path: str
    offset: int
    size: int


def exact(stream, n):
    block = stream.read(n)
    if len(block) != n:
        raise ValueError("GPAK 意外结束")
    return block


def directory(stream):
    stream.seek(0)
    (count,) = struct.unpack("<I", exact(stream, 4))
    if not 0 < count <= 2_000_000:
        raise ValueError("GPAK 条目数量异常")
    rows = []
    seen = set()
    for _ in range(count):
        (length,) = struct.unpack("<H", exact(stream, 2))
        if not 0 < length <= 4096:
            raise ValueError("GPAK 路径长度异常")
        path = exact(stream, length).decode("utf-8")
        (size,) = struct.unpack("<I", exact(stream, 4))
        if (
            any(c in path for c in '\\:*?"<>|')
            or any(ord(c) < 32 for c in path)
            or any(
                not part
                or part.endswith((".", " "))
                or getattr(os.path, "isreserved", lambda s: False)(part)
                for part in path.split("/")
            )
            or path.casefold() in seen
        ):
            raise ValueError(f"无效或重复路径 {path!r}")
        seen.add(path.casefold())
        rows.append((path, size))
    offset = stream.tell()
    result = []
    for path, size in rows:
        result.append(Entry(path, offset, size))
        offset += size
    if offset != stream.seek(0, 2):
        raise ValueError("GPAK 长度与目录不符")
    return result


def data_hash(entries):
    crc = 0
    for e in entries:
        if e.path.startswith("data/"):
            crc = zlib.crc32(f"{e.path}\n{e.size}\n".encode(), crc)
    return f"{crc:x}"


def extract(source, dest):
    with source.open("rb") as stream:
        entries = directory(stream)
        data = [e for e in entries if e.path.startswith("data/")]
        if not data:
            raise ValueError("缺少 data/ 目录")
        dest.mkdir(parents=True, exist_ok=False)
        with (dest / "index.csv").open("x", encoding="utf-8-sig", newline="") as out:
            table = csv.writer(out)
            table.writerow(["资源路径", "偏移量", "字节数", "已解包文件 SHA256"])
            for e in entries:
                digest = ""
                if e.path.startswith("data/"):
                    path = dest / e.path
                    path.parent.mkdir(parents=True, exist_ok=True)
                    stream.seek(e.offset)
                    raw = exact(stream, e.size)
                    with path.open("xb") as f:
                        f.write(raw)
                    digest = hashlib.sha256(raw).hexdigest()
                table.writerow([e.path, e.offset, e.size, digest])
        print(
            f"{len(entries)} entries, extracted {len(data)} files, {sum(e.size for e in data)} bytes, dataHash={data_hash(data)}"
        )


if __name__ == "__main__":
    import argparse

    parser = argparse.ArgumentParser(description="只读解包 GPAK 数值目录")
    parser.add_argument("source", nargs="?", type=Path, default=DEFAULT)
    parser.add_argument("--out", type=Path, default=ROOT / "local")
    args = parser.parse_args()
    extract(args.source, args.out)
