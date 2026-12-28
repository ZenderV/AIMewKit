"""Check staged Git objects by default, including files added with git add -f."""

import argparse
import io
import tokenize
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
RULES = {
    "personal folder": re.compile(
        r"(?i)(?:^|[^\w])(?:desktop|onedrive(?: - [^\\/\r\n]+)?|文档|桌面|我的文档)[\\/]+[^\s\\/]+[\\/]"
    ),
    "personal path": re.compile(
        r"""(?i)(?:[a-z]:[\\/]+(?:users|documents and settings)[\\/]+|(?:^|[\s"'=(])/+(?:Users|home)/)[^\\/\s]+[\\/]"""
    ),
    "email": re.compile(r"(?i)\b[\w.+-]+@[\w.-]+\.[a-z]{2,}\b"),
    "Windows account": re.compile(r"(?i)\bS-1-5-21-(?:\d+-){3}\d+"),
    "account save path": re.compile(r"(?i)(?<!\d)\d{7,17}[\\/]+saves[\\/]"),
    "private key or token": re.compile(
        # The C API spells these function names with an embedded ghs_ prefix.
        # Only exempt the exact five call expressions, never arbitrary token suffixes.
        r"-----BEGIN (?:\w+ )?PRIVATE KEY-----|"
        r"(?!(?<=Hi)ghs_(?:set(?:Int|Bool|Double|String)OptionValue|getObjectiveValue)\()"
        r"(?:gh[pousr]_|github_pat_|sk-|xox[baprs]-|AKIA)[\w-]{16,}"
    ),
    "embedded credentials": re.compile(
        r'(?i)(?:https?|ssh)://[^/\s@]+@|(?:api[_-]?key|password|access[_-]?token|secret[_-]?key)\s*[:=]\s*["\x27][^"\x27\r\n]{8,}'
    ),
    "local network share": re.compile(r"(?i)\\\\[a-z0-9_.-]+\\(?:users|homes|[a-z]\$)\\"),
    "private archive": re.compile(r"(?i)steamcampaign\d{2}-[a-f0-9]{16}"),
    "phone": re.compile(r"(?<!\w)1[3-9]\d{9}(?!\w)"),
}
STEAM = re.compile(r"(?<!\d)7656119\d{10}(?!\d)")


def git(*args, data=None):
    return subprocess.run(
        ["git", *args], cwd=ROOT, input=data, stdout=subprocess.PIPE, check=True
    ).stdout


def problems(raw, python=False):
    if b"\x00" in raw or raw.startswith((b"MZ", b"PK\x03\x04", b"\x7fELF")):
        return ["binary"]
    try:
        text = raw.decode("utf-8-sig")
    except UnicodeDecodeError:
        return ["non-UTF-8 data"]
    # In Python, @ may be the matrix operator. Only ignore an actual operator
    # token, so addresses inside comments and string literals are still caught.
    if python and "@" in text:
        lines = text.splitlines(keepends=True)
        try:
            for tok in tokenize.generate_tokens(io.StringIO(text).readline):
                if tok.type == tokenize.OP and tok.string == "@":
                    row, col = tok.start
                    line = lines[row - 1]
                    lines[row - 1] = line[:col] + " " + line[col + 1 :]
            text = "".join(lines)
        except (tokenize.TokenError, IndentationError):
            pass
    found = [key for key, pattern in RULES.items() if pattern.search(text)]
    if STEAM.search(text):
        found.append("Steam account")
    return found


def index():
    files = {}
    for record in git("ls-files", "--stage", "-z").split(b"\0"):
        if not record:
            continue
        header, path = record.split(b"\t", 1)
        mode, oid, stage = header.split()
        if stage != b"0" or mode not in (b"100644", b"100755"):
            raise ValueError("Resolve conflicts, links or nested repositories before committing.")
        files[path] = oid
    return files


def blobs(files):
    # Read the index blobs, never a possibly different unstaged copy.
    data = git("cat-file", "--batch", data=b"".join(oid + b"\n" for oid in files.values()))
    pos = 0
    for name, expected in files.items():
        end = data.index(b"\n", pos)
        oid, kind, size = data[pos:end].split()
        if oid != expected or kind != b"blob":
            raise ValueError("Invalid Git blob")
        pos = end + 1
        yield name, data[pos : pos + int(size)]
        pos += int(size) + 1


def scan(worktree=False):
    if worktree:
        names = set(git("ls-files", "-co", "--exclude-standard", "-z").split(b"\0")) - {b""}
        files = {n: ROOT / n.decode() for n in names if (ROOT / n.decode()).is_file()}
        source = ((name, p.read_bytes()) for name, p in files.items() if not p.is_symlink())
    else:
        files = index()
        source = blobs(files)
    if not files:
        return 0
    check = subprocess.run(
        ["git", "check-ignore", "--no-index", "-z", "--stdin"],
        cwd=ROOT,
        input=b"\0".join(files) + b"\0",
        capture_output=True,
    )
    if check.returncode not in (0, 1):
        raise RuntimeError("Cannot verify ignore rules")
    blocked = set(check.stdout.split(b"\0")) - {b""}
    if worktree:
        blocked.update(n for n, p in files.items() if p.is_symlink())
    findings = {n: ["excluded path"] for n in blocked}
    for name, data in source:
        if name in blocked:
            continue
        issues = problems(name) + problems(data, python=name.endswith(b".py"))
        if issues:
            findings[name] = issues
    for name, issues in sorted(findings.items()):
        print(
            "[redacted path]" if problems(name) else name.decode("utf8", "replace"),
            ", ".join(issues),
            file=sys.stderr,
        )
    print(f"Checked {len(files)} files, {len(findings)} blocked.")
    return int(bool(findings))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--worktree", action="store_true", help="include eligible untracked files")
    sys.exit(scan(parser.parse_args().worktree))
