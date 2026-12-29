"""Builds the program once and gives tests a real pseudo-terminal to run it in."""
import fcntl
import os
import pty
import select
import signal
import struct
import subprocess
import sys
import termios
import time
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parent.parent


@pytest.fixture(scope="session")
def binary(tmp_path_factory):
    """ANARCHY_A_BIN tests an existing binary (an installed wheel, say) instead of building one."""
    if os.environ.get("ANARCHY_A_BIN"):
        return os.environ["ANARCHY_A_BIN"]
    out = tmp_path_factory.mktemp("bin") / "anarchy-a"
    cmd = [os.environ.get("CC", "cc"), "-g", "-O1", "-Wall", "-Wextra", *os.environ.get("TEST_CFLAGS", "").split(),
           "-o", str(out), str(ROOT / "src/anarchy-a.c"), "-lm"]
    subprocess.run(cmd, check=True)
    return str(out)


def tty_state(fd):
    """Terminal settings, minus PENDIN: macOS sets that one itself until the next read."""
    state = termios.tcgetattr(fd)
    state[3] &= ~getattr(termios, "PENDIN", 0)
    return state


class Term:
    def __init__(self, argv, cols=80, rows=24, env=None):
        self.master, slave = pty.openpty()
        self.resize(cols, rows)
        self.before = tty_state(slave)
        self.slave = slave
        base = {"PATH": os.environ["PATH"], "TERM": "xterm-256color", "COLORTERM": "truecolor", "LC_ALL": "en_US.UTF-8" if sys.platform == "darwin" else "C.UTF-8"}
        base.update({k: v for k, v in os.environ.items() if k.startswith(("ASAN", "UBSAN"))})
        base.update(env or {})
        self.proc = subprocess.Popen(argv, stdin=slave, stdout=slave, stderr=subprocess.PIPE, env=base,
                                     start_new_session=True)
        self.out = bytearray()

    def resize(self, cols, rows):
        fcntl.ioctl(self.master, termios.TIOCSWINSZ, struct.pack("HHHH", rows, cols, 0, 0))

    def read(self, seconds):
        end = time.time() + seconds
        while time.time() < end:
            if select.select([self.master], [], [], 0.02)[0]:
                try:
                    self.out += os.read(self.master, 1 << 16)
                except OSError:
                    break
            elif self.proc.poll() is not None:
                break
        return self.out

    def keys(self, text):
        os.write(self.master, text.encode())

    def signal(self, sig):
        os.kill(self.proc.pid, sig)

    def wait(self, timeout=8):
        end = time.time() + timeout
        while self.proc.poll() is None and time.time() < end:
            self.read(0.05)
        self.read(0.05)
        assert self.proc.poll() is not None, "still running"
        err = self.proc.stderr.read().decode()
        assert "Sanitizer" not in err and "runtime error" not in err, err
        return self.proc.returncode

    def close(self):
        if self.proc.poll() is None:
            self.proc.send_signal(signal.SIGKILL)
            self.proc.wait()
        self.proc.stderr.close()
        os.close(self.master)
        os.close(self.slave)


@pytest.fixture
def term(binary):
    opened = []

    def start(*args, **kw):
        t = Term([binary, *args], **kw)
        opened.append(t)
        return t

    yield start
    for t in opened:
        t.close()
