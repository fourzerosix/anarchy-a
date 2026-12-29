"""
anarchy_a - Draw the Circle-A in your terminal.

The program itself is C (src/anarchy-a.c). This package finds the binary that came
with the wheel and hands the terminal over to it. If there is no binary, because
pip installed from source on a machine without a compiler, it is compiled on
first use and kept in your cache folder.

    anarchy-a                     # from the shell
    python -m anarchy_a -b        # same thing

    from anarchy_a import run
    run(["--fx", "wall"])         # replaces the current process
"""

__version__ = "2.0.0"
__all__ = ["main", "run", "binary"]

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

_HERE = Path(__file__).resolve().parent


def _source() -> Path:
    for path in (_HERE / "anarchy-a.c", _HERE.parent / "src" / "anarchy-a.c"):  # installed, or a git checkout
        if path.exists():
            return path
    raise RuntimeError("the C source is missing. Try: pip install --force-reinstall anarchy-a")


def _cache_dir() -> Path:
    base = os.environ.get("XDG_CACHE_HOME") or Path.home() / ".cache"
    return Path(base) / "anarchy-a"


def binary() -> Path:
    """Path of a anarchy-a binary that runs on this machine, compiling one if needed."""
    bundled = _HERE / "anarchy-a"
    if os.access(bundled, os.X_OK):
        return bundled

    source = _source()
    built = _cache_dir() / f"anarchy-a-{__version__}-{os.uname().sysname}-{os.uname().machine}"
    if os.access(built, os.X_OK) and built.stat().st_mtime >= source.stat().st_mtime:
        return built

    cc = next((c for c in (os.environ.get("CC"), "cc", "gcc", "clang") if c and shutil.which(c)), None)
    if not cc:
        raise RuntimeError("no C compiler found. Install gcc or clang and run anarchy-a again "
                           "(Debian: apt install gcc, Rocky: dnf install gcc, macOS: xcode-select --install)")
    print(f"anarchy-a: compiling with {cc}, this happens once...", file=sys.stderr)
    built.parent.mkdir(parents=True, exist_ok=True)
    fd, tmp = tempfile.mkstemp(dir=built.parent)
    os.close(fd)
    try:
        r = subprocess.run([cc, "-O2", "-o", tmp, str(source), "-lm"], capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError(f"{cc} could not compile it:\n{r.stderr}")
        os.chmod(tmp, 0o755)
        os.replace(tmp, built)
    finally:
        if os.path.exists(tmp):
            os.unlink(tmp)
    return built


def run(args=None):
    """Replace this process with anarchy-a. Uses sys.argv when no arguments are given. Does not return."""
    path = binary()
    sys.stdout.flush()
    os.execv(str(path), ["anarchy-a", *(sys.argv[1:] if args is None else args)])


def main():
    if os.name != "posix":
        sys.exit("anarchy-a needs Linux, macOS or WSL. The website works anywhere: https://fourzerosix.github.io/anarchy-a/")
    try:
        run()
    except KeyboardInterrupt:
        sys.exit(130)
    except (RuntimeError, OSError) as exc:
        sys.exit(f"anarchy-a: {exc}")
