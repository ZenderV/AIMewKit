"""The target game copy is an external input, never bundled in this repository."""
import os
from pathlib import Path

GAME = Path(os.environ.get("AIMEWKIT_GAME", Path(__file__).resolve().parents[3] / "MewKit-Dev-27561992")).resolve()
