"""Compare generated player inputs with 0.1.11 without storing any game tables."""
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
    if digest(overlay) != "dfbc2255777f115e57d29a404126eee68523aed8a9e98f556c567af1f0bfab63":
        raise ValueError("Player tables differ from 0.1.11")
    print("Player 0.1.11 input tables matched (20 files, excluding localized labels).")
