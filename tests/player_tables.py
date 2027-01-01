"""Check pinned player inputs and every native mutation without storing any game tables."""
from hashlib import sha256
import re

TABLES = """active_upgrades combat_skills destinations diseases equipment favor fittings grids
locks part_values reward_info rewards roles routes skills stray_names stray_parts training_classes
training_pools""".split()
QUOTED = re.compile(r'"(?:[^"\\]|\\.)*"')


def digest(overlay):
    result = sha256()
    for name in [s+'.inl' for s in TABLES]+['trait_catalog.generated.hpp']:
        text = (overlay/name).read_text('utf8')
        for line in text.splitlines():
            # Preserve keys, order, numerical values, shape encodings and flags.
            if name in ('skills.inl', 'equipment.inl', 'fittings.inl'):
                matches = list(QUOTED.finditer(line))
                line = line[:matches[1].start()] + line[matches[1].end():]
            elif name == 'trait_catalog.generated.hpp':
                others = list(QUOTED.finditer(line))[1:]
                for field in reversed(others):
                    line = line[:field.start()] + line[field.end():]
            result.update((line+'\n').encode())
        result.update(b'\0')
    return result.hexdigest()


def verify(overlay):
    from rooms.generators.traits import catalog
    expected = set(catalog())
    reader = (overlay/'trait_catalog.generated.hpp').read_text('utf8')
    readable = {f'M/{part}/{n}' for part,n in re.findall(r'\{"(\w+)", (-?\d+), (?:false|true), "', reader)}
    values = set(re.findall(r'"(M/[^"]+)"', (overlay/'part_values.inl').read_text('utf8')))
    if expected != readable or expected != values:
        raise ValueError("Player tables omit or add native mutations")
    actual = digest(overlay)
    if actual != "cf505bae0d76a5ccc66316719493d10a69fc5f5a78b08c03d080e0d6615f2d25":
        raise ValueError(f"Player tables differ from pinned inputs {actual}")
    print(f"Player input tables matched, {len(expected)} mutations (20 files, excluding localized labels).")
