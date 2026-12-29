#!/usr/bin/env python3
"""Render README and website images from the real program. Needs Pillow and a C compiler.

    python scripts/render_media.py            # everything, into assets/images
    python scripts/render_media.py --sheet    # one contact sheet of all effects, for a quick look

It builds src/anarchy-a.c as a shared library and draws the character grid itself, so
the pictures are exactly what a truecolor terminal shows, without a screen recorder.
"""
import argparse
import ctypes as C
import subprocess
import tempfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "images"
CW, CH = 8, 16                       # pixels per character cell
BG = (11, 11, 16)
NOBG = 0xFF000000
FONTS = ("DejaVuSansMono.ttf", "/System/Library/Fonts/Menlo.ttc", "LiberationMono-Regular.ttf")


class Cell(C.Structure):
    _fields_ = [("ch", C.c_uint32), ("fg", C.c_uint32), ("bg", C.c_uint32)]


def load():
    lib = Path(tempfile.mkdtemp()) / "libanarchya.so"
    subprocess.run(["cc", "-O2", "-shared", "-fPIC", "-DANARCHY_A_LIB", "-o", str(lib), str(ROOT / "src/anarchy-a.c"), "-lm"], check=True)
    so = C.CDLL(str(lib))
    so.aa_cells.restype = C.POINTER(Cell)
    so.aa_name.restype = so.aa_tag.restype = C.c_char_p
    so.aa_frame.argtypes = so.aa_scale.argtypes = [C.c_float]
    so.aa_pointer.argtypes = [C.c_float, C.c_float, C.c_int]
    return so


def font(size):
    for name in FONTS:
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    raise SystemExit("No monospace font found; edit FONTS in this script")


class Screen:
    """Runs the program at one size and turns frames into images."""

    def __init__(self, so, w, h, seed=7):
        self.so, self.w, self.h = so, w, h
        so.aa_boot(w, h, seed)
        self.font = font(13)
        self.masks = {}

    def find(self, what, name):
        count = self.so.aa_get(3 + what)
        return [self.so.aa_name(what, i).decode() for i in range(count)].index(name)

    def play(self, fx, theme="classic", style="neon", intro=False):
        self.so.aa_theme(self.find(1, theme))
        self.so.aa_style(self.find(2, style))
        self.so.aa_play(self.find(0, fx), int(intro))

    def run(self, seconds, fps=30):
        for _ in range(int(seconds * fps)):
            self.so.aa_frame(1 / fps)

    def mask(self, ch):
        if ch not in self.masks:
            k = 4
            m = Image.new("L", (CW * k, CH * k))
            d = ImageDraw.Draw(m)
            if 0x2800 <= ch < 0x2900:
                for bit, (x, y) in enumerate([(0, 0), (0, 1), (0, 2), (1, 0), (1, 1), (1, 2), (0, 3), (1, 3)]):
                    if (ch - 0x2800) >> bit & 1:
                        cx, cy, r = (x * 4 + 2) * k, (y * 4 + 2) * k, 1.75 * k
                        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=255)
                m = m.resize((CW, CH), Image.LANCZOS)
            elif ch in (0x2580, 0x2584):
                m = Image.new("L", (CW, CH))
                top = 0 if ch == 0x2580 else CH // 2
                m.paste(255, (0, top, CW, top + CH // 2))
            else:
                m = Image.new("L", (CW, CH))
                ImageDraw.Draw(m).text((0, 0), chr(ch), font=self.font, fill=255)
            self.masks[ch] = m
        return self.masks[ch]

    def image(self):
        cells = self.so.aa_cells()
        img = Image.new("RGB", (self.w * CW, self.h * CH), BG)
        for y in range(self.h):
            for x in range(self.w):
                c = cells[y * self.w + x]
                at = (x * CW, y * CH)
                if c.bg != NOBG:
                    img.paste((c.bg >> 16 & 255, c.bg >> 8 & 255, c.bg & 255), (*at, at[0] + CW, at[1] + CH))
                if c.ch != 32:
                    img.paste((c.fg >> 16 & 255, c.fg >> 8 & 255, c.fg & 255), at, self.mask(c.ch))
        return img


# name -> (effect, theme, style, breakout, seconds in)
SHOTS = {
    "flow": ("flow", "neon", "neon", 0, 3), "rainbow": ("rainbow", "classic", "neon", 0, 4),
    "wall": ("wall", "classic", "neon", 1, 20.5), "bleed": ("bleed", "classic", "spray", 1, 6.6),
    "bakunin": ("bakunin", "classic", "neon", 0, 1.0), "kropotkin": ("kropotkin", "bruise", "neon", 0, 8),
    "nogods": ("nogods", "classic", "neon", 0, 6), "malatesta": ("malatesta", "dayglo", "neon", 0, 9),
    "haymarket": ("haymarket", "classic", "neon", 0, 13.5), "swarm": ("swarm", "acid", "neon", 0, 12.6),
    "flag": ("flag", "syndicate", "neon", 1, 4), "vinyl": ("vinyl", "classic", "neon", 0, 5),
    "zine": ("zine", "classic", "neon", 1, 16.2), "pit": ("pit", "dayglo", "neon", 0, 8.6),
    "feedback": ("feedback", "neon", "neon", 0, 3.6), "button": ("button", "classic", "neon", 1, 4.1),
    "recursion": ("recursion", "winter", "neon", 0, 2.2), "broadcast": ("broadcast", "classic", "neon", 1, 7),
    "wildcat": ("wildcat", "classic", "neon", 0, 5.9),
}


def shot(so, name, w=100, h=34, at=None):
    fx, theme, style, out, when = SHOTS[name]
    s = Screen(so, w, h)
    so.aa_out(out)
    s.play(fx, theme, style)
    s.run((when if at is None else at) + 1.1)
    return s.image()


def sheet(so, path):
    names = list(SHOTS)
    tw, th, cols = 480, 326, 4
    img = Image.new("RGB", (tw * cols, th * -(-len(names) // cols)), (40, 40, 40))
    for i, n in enumerate(names):
        img.paste(shot(so, n).resize((tw - 8, th - 8)), (i % cols * tw + 4, i // cols * th + 4))
    img.save(path)


def demo_gif(so, path):
    """The README animation: draw it, then a taste of a few effects."""
    s = Screen(so, 68, 25)
    frames, fps = [], 11

    def grab(seconds):
        for _ in range(int(seconds * fps)):
            s.so.aa_frame(1 / fps)
            frames.append(s.image().quantize(144, dither=Image.Dither.NONE))

    so.aa_out(0)
    s.play("flow", "classic", intro=True)
    grab(6.4)
    for fx, theme, out, secs in (("pit", "dayglo", 0, 4.2), ("wildcat", "classic", 0, 5.4), ("bakunin", "classic", 0, 5.2), ("bleed", "classic", 1, 5.2)):
        so.aa_out(out)
        s.play(fx, theme)
        if fx == "wildcat":
            s.run(5)
        grab(secs)
    frames[0].save(path, save_all=True, append_images=frames[1:], duration=int(1000 / fps), loop=0)


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--sheet", action="store_true", help="only write contact-sheet.png in the current folder")
    a = ap.parse_args()
    so = load()
    if a.sheet:
        sheet(so, "contact-sheet.png")
        return
    OUT.mkdir(parents=True, exist_ok=True)
    for name in SHOTS:
        shot(so, name).save(OUT / f"{name}.png", optimize=True)
    demo_gif(so, OUT / "demo.gif")


if __name__ == "__main__":
    main()
