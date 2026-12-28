"""Rebuild UI inputs from the verified local archive with pinned host tools."""
import os
import sys
from pathlib import Path

from distribution.compat.sidebar import delta
from distribution.ui.prepare_sidebar import original

host = Path(os.environ["AIMEWKIT_HOST"])


def generate(game):
    (host / "build").mkdir()
    sys.path.insert(0, str(host / "tools"))
    import build_marker_icons
    import build_sidebar_swf
    import build_trait_catalog
    import build_ui_theme
    from game_archive import GameArchive

    for module, entry in ((build_trait_catalog, "generate"), (build_marker_icons, "build"),
                          (build_ui_theme, "build")):
        module.GameArchive = lambda _: GameArchive(game / "resources.gpak")
        getattr(module, entry)()
    raw = original(game)
    return delta(raw, build_sidebar_swf.build(raw))
