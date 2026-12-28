"""Fail closed on optional CPU features in executable sections of our x64 DLLs."""

from collections import Counter
from pathlib import Path
import sys
from zipfile import ZipFile

import iced_x86 as ix
import pefile

# Zig's x86_64 baseline. Allow only the CPU families used by the pinned toolchain.
BASE = frozenset(
    """
    INTEL8086 INTEL186 INTEL286 INTEL386 INTEL486 PENTIUM P6 X64 CMOV CPUID
    FPU FPU387 MMX SSE SSE2 MULTIBYTENOP PAUSE
""".split()
)
FEATURES = {v: k for k, v in vars(ix.CpuidFeature).items() if isinstance(v, int)}
PLUGINS = ("RoomCatList.dll", "MewKitPantry.dll")


def inspect_code(data, rva=0):
    counts = Counter()
    first = {}
    for inst in ix.Decoder(64, data, ip=rva):
        flags = {FEATURES[f] for f in inst.cpuid_features()} - BASE
        # LLVM emits REP BSF in baseline code. Decoders call it TZCNT, but on
        # pre-BMI1 x86 the prefix is ignored. No other BMI instruction is allowed.
        if inst.mnemonic == ix.Mnemonic.TZCNT:
            flags.discard("BMI1")
        if inst.is_invalid:
            flags.add("INVALID")
        if inst.encoding != ix.EncodingKind.LEGACY:
            flags.add("NON_LEGACY")
        for feature in flags:
            counts[feature] += 1
            if feature not in first:
                first[feature] = (inst.ip, str(inst))
    return counts, first


def verify(name, data):
    pe = pefile.PE(data=data, fast_load=True)
    if pe.FILE_HEADER.Machine != 0x8664 or pe.OPTIONAL_HEADER.Magic != 0x20B:
        raise ValueError(f"{name} is not x86-64")
    total = 0
    for section in pe.sections:
        if not section.Characteristics & 0x20000000:
            continue
        raw = section.get_data()
        size = min(section.SizeOfRawData, section.Misc_VirtualSize or section.SizeOfRawData)
        if not size or len(raw) < size:
            raise ValueError(f"{name} has incomplete executable code")
        total += size
        counts, first = inspect_code(raw[:size], section.VirtualAddress)
        if counts:
            feature = min(first, key=lambda k: first[k][0])
            ip, text = first[feature]
            raise ValueError(f"{name} violates x64 baseline at RVA {ip:#x} ({text}): {dict(counts)}")
    if not total:
        raise ValueError(f"{name} has no executable sections")
    print(f"{name}: x64 baseline OK ({total} executable bytes)")


def check(path):
    if path.suffix.lower() == ".zip":
        with ZipFile(path) as z:
            for name in PLUGINS:
                entries = [i for i in z.infolist() if i.filename.endswith("/" + name)]
                if len(entries) != 1:
                    raise ValueError(f"Expected one {name} in archive")
                verify(name, z.read(entries[0]))
    else:
        verify(path.name, path.read_bytes())


if __name__ == "__main__":
    if not sys.argv[1:]:
        raise SystemExit("Supply the player ZIP or compiled DLL paths")
    for path in sys.argv[1:]:
        check(Path(path))
