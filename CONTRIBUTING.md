# Contributing to anarchy-a

No gods, no masters, but pull requests are welcome.

```bash
git clone https://github.com/fourzerosix/anarchy-a.git
cd anarchy-a
make && ./anarchy-a -P
```

## House rules

Yes, there are a few. We reached consensus.

- C99, no dependencies beyond libc and libm
- Keep the single-file spirit of `src/anarchy-a.c`. There is a map of it at the top of the file
- It must still look like something with `--plain`, and must not crash in a 1x1 terminal. `make fuzz` checks the second part
- No strobing. One flash is an explosion, ten flashes is a hospital visit
- Moving things use `dt`, never frame counts, so `--fps` and `--speed` keep working
- History gets checked before it goes in. Bring a source

## Add an effect

1. Write it, anywhere among the others in section 3:

   ```c
   static void fx_yours(float t, float dt) {      /* t is 0 on the first call: set up there */
       Sym s = main_sym();                        /* the symbol, centered, in the user's style */
       s.mode = C_FLOW; s.phase = t * .5f;
       s.rot = sinf(t) * .3f;
       draw_sym(&s);
       if (rnd() < dt * 4) burst(s.cx, s.cy, 20, 40, grad(rnd()));
       tagline(t);
   }
   ```

2. Add a row to the `FX` table with its name, a short description, and a length in seconds (0 means it runs until a key is pressed).
3. Mention it in `README.md` and `man/anarchy-a.6`. A test will remind you.

It shows up in `--list`, `--show`, the playground and the website by itself. Themes work the same way: one row in `THEMES`, five colors.

## Before you open a pull request

```bash
make check test fuzz       # needs: pip install pytest pyte
```

Add a line to `CHANGELOG.md`.

## Ideas

- `--fx patch`: sewn onto denim, one stitch at a time
- `--fx potluck`
- `--goldman`: it dances
- Homebrew formula, Snap, Flatpak, AUR, Spack package
- Native Windows console support
