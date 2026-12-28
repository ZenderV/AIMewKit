"""Materialize pinned public build inputs in an empty, disposable workspace."""
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from io import BytesIO
from pathlib import Path
import subprocess
from urllib.request import urlopen
from zipfile import ZipFile

from tools.build_core import ORIGIN, REVISION, ROOT

CACHE = ROOT / "build/dependencies"
SOURCES = (
    ("host", ORIGIN, REVISION, ".", ("src", "tools")),
    ("imgui", "https://github.com/ocornut/imgui.git", "f5befd2d29e66809cd1110a152e375a7f1981f06", "vendor/imgui", ()),
    ("mew-ui-api", "https://github.com/Pseudonym-Tim/mewgenics-ui-api.git",
     "fffef60696c50f0748052da8e6a1fb12dfaabbe9", "vendor/mew-ui-api", ("src/native",)),
)
LOADER_URL = "https://github.com/githubuser508/mewjector/releases/download/v3.5/Mewjector.zip"
LOADER_ZIP = "958f74722bb215109457660c664172a17ec3a5758d720cf6e750f23355146a07"
LOADER_DLL = "545694a143fb2e082ad7f17ad848e26e3d62165ee79e3f83ee183ea88909c1e5"


def source(host, spec, offline):
    name, origin, revision, subdir, paths = spec
    repo = CACHE / (name + ".git")
    if not repo.exists():
        subprocess.run(["git", "init", "--bare", "-q", repo], check=True)
    git = ["git", "--no-replace-objects", "-C", repo]
    if subprocess.run([*git, "cat-file", "-e", revision], capture_output=True).returncode:
        if offline:
            raise FileNotFoundError("Offline source missing: " + name)
        subprocess.run([*git, "-c", "fetch.fsckObjects=true", "fetch", "--depth=1", "--no-tags",
                        origin, revision], check=True, timeout=240)
    subprocess.run([*git, "fsck", "--no-dangling", "--no-reflogs", revision], check=True)
    data = subprocess.check_output([*git, "archive", "--format=zip", revision, "--", *paths])
    with ZipFile(BytesIO(data)) as z:
        z.extractall(host / subdir)
    print("Pinned", name, revision[:12], flush=True)


def loader(offline=False):
    dest = CACHE / "Mewjector-3.5.zip"
    if not dest.exists():
        if offline:
            raise FileNotFoundError("Missing cached Mewjector archive")
        with urlopen(LOADER_URL, timeout=90) as reply:
            data = reply.read(4 * 1024 * 1024)
        if sha256(data).hexdigest() != LOADER_ZIP:
            raise ValueError("Unexpected Mewjector 3.5 archive")
        dest.write_bytes(data)
    data = dest.read_bytes()
    if sha256(data).hexdigest() != LOADER_ZIP:
        raise ValueError("Incorrect Mewjector cache hash")
    with ZipFile(BytesIO(data)) as archive:
        dll = archive.read("version.dll")
    if sha256(dll).hexdigest() != LOADER_DLL:
        raise ValueError("Unexpected loader DLL")
    return dll


def prepare(host, offline=False):
    CACHE.mkdir(exist_ok=True, parents=True)
    with ThreadPoolExecutor(4) as jobs:
        calls = [jobs.submit(source,host,s,offline) for s in SOURCES]
        calls.append(jobs.submit(loader,offline))
        for call in calls:
            call.result()
