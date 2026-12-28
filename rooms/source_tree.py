"""Source paths shared by the RoomCatList compilers, simulator and release tools."""
from pathlib import Path

ROOMS = Path(__file__).resolve().parent
MODULES = ("core", "breeding", "house", "night", "ui", "player", "decision")
SUBMODULES = {
    "core": ("planning",),
    "breeding": ("selection",),
    "house": ("care", "daily", "delivery", "furniture", "planning"),
    "ui": ("views",),
}


def include_dirs(root=ROOMS):
    for module in MODULES:
        folder = root / module
        yield folder
        for name in SUBMODULES.get(module, ()):
            yield folder / name

def headers(root=ROOMS):
    """The overlay is flat. Reject ambiguous filenames before staging it."""
    seen = set()
    for folder in include_dirs(root):
        for path in sorted(folder.iterdir()):
            if path.suffix not in (".hpp", ".inl", ".h") or not path.is_file():
                continue
            key = path.name.casefold()
            if key in seen:
                raise ValueError(f"Duplicate overlay header: {path.name}")
            seen.add(key)
            yield path


def include_args(root=ROOMS):
    return ["-I"+str(p) for p in include_dirs(root)]
