# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [2.0.0] - 2026-12-29

Same five strokes, new everything else. All the old flags still work.

### Added
- 19 effects, on their own or as a playlist (`--fx pit,vinyl,wildcat`): flow, rainbow, wall, bleed, bakunin, kropotkin, nogods,
  malatesta, haymarket, swarm, flag, vinyl, zine, pit, feedback, button, recursion, broadcast and wildcat
- 14 color themes (`--theme`) and three styles (`--style`): glowing braille `neon`, a fat-cap `spray`, and the original ASCII as `classic`
- The whole wishlist from `CONTRIBUTING.md`: `--proudhon` (very slow), `--malatesta` (three times, quickly), `--haymarket` (candles) and themes
- `--breakout`: the A goes through the circle, without the paint damage of `-p`
- `--play`: a playground where everything changes live, with mouse sparks. Or press `p` while it runs
- `--show` (screensaver), `--learn` (one stroke at a time), `--tag` (your own words)
- `--speed`, `--fps`, `--duration`, `--seed`, `--solid`, `--ascii`, `--color`, `--no-sparks`, `--list`, `--version`, and long names for the short flags
- Truecolor, 256 and 16 color output, chosen by looking at the terminal. `NO_COLOR` is respected
- A new website that runs this program in the browser (WebAssembly), with a brick wall and a set of spray cans for you
- Prebuilt wheels for Linux (x86-64, arm64) and macOS (universal), so `pip install` no longer needs a compiler
- Docker image for amd64 and arm64, also on GHCR
- Man page, test suite, sanitizer fuzzing, and CI on Linux, Linux arm64 and macOS
- A few dates in history

### Changed
- `-b` puts the symbol back together afterwards. That was his whole point
- `-k`: after the two meet, everybody else shows up
- `-p`: when the paint covers the symbol, it comes through in black
- The A now touches the circle, and the circle is round
- It fills the terminal by default. `-s` takes fractions (0.25 to 8), and out-of-range values are an error instead of being quietly adjusted
- One fading flash instead of a strobe
- Runs on the alternate screen: your scrollback is left alone
- The Python package needs Python 3.9 or newer (it was 3.8)

### Fixed
- `-f` erased the symbol the moment it had printed it
- Output in a pipe was full of escape codes and cleared the screen of whoever read it
- Resizing, `kill` and Ctrl-Z could leave the terminal without a cursor or echo
- The sparks between strokes were never drawn: the check for them was the wrong way around
- `pip install` into a system directory failed on first run, because the wrapper compiled into its own package folder
- `CONTRIBUTING.md` sent people to a repository called `anarchy-s`, which does not exist
- The Docker image was pushed as `latest` on every commit to `main`, tested or not
- The README put Louise Michel's black flag in Lyon. It was Paris. "Ni Dieu ni maître", the song, is from 1965, not 1964
- The Crass tagline was an Aleister Crowley quote

### Removed
- `anarchy-a-1.0.0.tar.gz`, and a `release.yml` in the top folder where GitHub never looks

## [1.0.0 to 1.0.7] - 2026

- Animated five-stage construction of the Circle-A with sparks
- `-f`, `-d`, `-s`, `-r`, `--crass`, `--punk`, `--bakunin`, `--kropotkin`, `--nogods`, `--plain`
- PyPI package and Docker image
