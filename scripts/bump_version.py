#!/usr/bin/env python3
"""Change the version everywhere it is written, or check that the copies agree.

    python scripts/bump_version.py 2.0.1
    python scripts/bump_version.py --check
"""
import datetime
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PLACES = {
    "VERSION": r"^(\d+\.\d+\.\d+)$",
    "src/anarchy-a.c": r'^#define ANARCHY_A_VERSION "(.+?)"',
    "anarchy_a/__init__.py": r'^__version__ = "(.+?)"',
    "man/anarchy-a.6": r'^\.TH ANARCHY-A 6 ".*?" "anarchy-a (.+?)"',
}


def main() -> int:
    if len(sys.argv) != 2 or not re.fullmatch(r"--check|\d+\.\d+\.\d+", sys.argv[1]):
        print("usage: bump_version.py X.Y.Z | --check", file=sys.stderr)
        return 2
    texts = {name: (ROOT / name).read_text(encoding="utf-8") for name in PLACES}
    found = {name: re.search(PLACES[name], text, re.M) for name, text in texts.items()}
    changelog = ROOT / "CHANGELOG.md"
    log = changelog.read_text(encoding="utf-8")

    if sys.argv[1] == "--check":
        versions = {name: m.group(1) if m else None for name, m in found.items()}
        v = versions["VERSION"]
        bad = [f"{name} says {x}" for name, x in versions.items() if x != v]
        if f"## [{v}]" not in log:
            bad.append(f"CHANGELOG.md has no [{v}] section")
        print("\n".join(bad) or f"All files agree on {v}")
        return 1 if bad else 0

    new = sys.argv[1]
    if f"## [{new}]" in log:
        print(f"CHANGELOG.md already has a [{new}] section", file=sys.stderr)
        return 1
    for name, text in texts.items():
        m = found[name]
        (ROOT / name).write_text(text[: m.start(1)] + new + text[m.end(1):], encoding="utf-8")
    today = datetime.date.today().isoformat()
    changelog.write_text(log.replace("\n## [", f"\n## [{new}] - {today}\n\n- \n\n## [", 1), encoding="utf-8")
    print(f"Now {new}. Describe it in CHANGELOG.md before you commit.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
