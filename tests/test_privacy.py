"""Exercise the actual pre-commit hook in a temporary repository."""

import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]


class PublicTree(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.repo = Path(tmp.name)
        self.git("init", "-q")
        for file in (".gitignore", ".gitattributes", ".githooks/pre-commit", "tools/check_public.py"):
            dest = self.repo / file
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(ROOT / file, dest)
        self.git("config", "core.hooksPath", ".githooks")

    def git(self, *args, ok=True):
        env = {k: v for k, v in os.environ.items() if not k.startswith("GIT_")}
        proc = subprocess.run(["git", *args], cwd=self.repo, env=env, capture_output=True)
        self.assertEqual(proc.returncode == 0, ok, proc.stderr.decode("utf-8", "replace"))
        return proc.stdout + proc.stderr

    def test_ignore(self):
        for name in (
            "Mewgenics.exe",
            "assets/house.gon",
            "resources.gpak",
            "version.dll",
            "main.SAV",
            "save.sqlite-wal",
            "account.json",
            "snapshot.zip",
            ".env.local",
            "private/todo.md",
            "local/sample.py",
            "build/export.cpp",
            "releases/setup.cmd",
            "steamapps/common/sample.py",
            "sim/变异编号.csv",
            "user/saves/names.md",
            "pure/example.py",
            "sim/script.py",
            "sim/home/records/private.py",
            "sim/home/checks/record.py",
            "sim/home/web/dump.json",
            "docs/research/note.md",
            "rooms/build/output.hpp",
            "rooms/local/notes.py",
            "rooms/dump.sav.py",
            "rooms/game.generated.hpp",
        ):
            self.git("check-ignore", "--no-index", name)
        for name in (
            "LICENSE",
            "licenses/RoomCatList.txt",
            "rooms/decision/px_context.hpp",
            "tests/installer.py",
            "docs/PLAYER.md",
            "sim/home/core/engine.py",
            "docs/evidence/px121.csv",
        ):
            self.git("check-ignore", "--no-index", name, ok=False)

    def test_forced_add(self):
        (self.repo / "game.exe").write_bytes(b"MZ")
        self.git("add", "-f", "game.exe")
        self.assertIn(b"excluded path", self.git("hook", "run", "pre-commit", ok=False))

    def test_index_and_redaction(self):
        path = self.repo / "README.md"
        for value in (
            "person" + chr(64) + "example.org",
            "C:" + "/" + "Users/Test/Documents",
            "Desktop" + "/work/private-note.md",
            "OneDrive" + "\\workspace\\test.cpp",
            "7656119" + "1234567890",
            "ghp_" + "A" * 32,
            "steamcampaign01-" + "a" * 16,
            "pass" + "word=" + chr(34) + "x" * 20 + chr(34),
            "https://" + "example:pass" + chr(64) + "localhost/",
        ):
            path.write_text(value, encoding="utf8")
            self.git("add", "README.md")
            path.write_text("clean", encoding="utf8")
            log = self.git("hook", "run", "pre-commit", ok=False)
            self.assertNotIn(value.encode(), log)
        self.git("add", "README.md")
        path.write_bytes(b"MZ\x00")
        self.git("hook", "run", "pre-commit")
        self.git("add", "README.md")
        self.assertIn(b"binary", self.git("hook", "run", "pre-commit", ok=False))


if __name__ == "__main__":
    unittest.main()
