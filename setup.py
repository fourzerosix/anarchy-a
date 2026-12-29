"""Compiles src/anarchy-a.c into the wheel. Everything else is in pyproject.toml.

Release builds set two variables (see .github/workflows/python-publish.yml):
  ANARCHY_A_CC     compiler command, e.g. "python -m ziglang cc -target x86_64-linux-musl -static -s"
  ANARCHY_A_PLAT   wheel platform tag, e.g. "manylinux_2_17_x86_64.musllinux_1_1_x86_64"
Without a compiler the wheel carries only the source, and it is compiled on first run.
"""
import functools
import os
import shlex
import shutil
import subprocess
import tempfile
from pathlib import Path

from setuptools import setup
from setuptools.command.build_py import build_py

try:
    from setuptools.command.bdist_wheel import bdist_wheel
except ImportError:
    from wheel.bdist_wheel import bdist_wheel

SOURCE = Path("src/anarchy-a.c")


@functools.lru_cache(maxsize=None)
def compiled():
    out = Path(tempfile.mkdtemp()) / "anarchy-a"
    cc = shlex.split(os.environ.get("ANARCHY_A_CC") or os.environ.get("CC") or "cc")
    try:
        subprocess.run([*cc, "-O2", "-o", str(out), str(SOURCE), "-lm"], check=True)
    except (OSError, subprocess.CalledProcessError):
        if "ANARCHY_A_CC" in os.environ:
            raise                       # a release must never quietly ship without its binary
        print("anarchy-a: could not compile now, will try again on first run")
        return None
    return out


class BuildPy(build_py):
    def run(self):
        super().run()
        if getattr(self, "editable_mode", False):
            return
        target = Path(self.build_lib) / "anarchy_a"
        target.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(SOURCE, target / "anarchy-a.c")
        if compiled():
            shutil.copy2(compiled(), target / "anarchy-a")


class BdistWheel(bdist_wheel):
    def finalize_options(self):
        if compiled():
            self.distribution.has_ext_modules = lambda: True     # a platform wheel, not a pure one
        super().finalize_options()

    def get_tag(self):
        plat = super().get_tag()[2]
        return "py3", "none", os.environ.get("ANARCHY_A_PLAT") or plat


setup(cmdclass={"build_py": BuildPy, "bdist_wheel": BdistWheel})
