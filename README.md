![anarchy-a: drawn, moshed, knocked over by a cat, blown up and bled on in a terminal](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/demo.gif)

# anarchy-a

> *You didn't ask permission - you never needed it.*

[![CI](https://github.com/fourzerosix/anarchy-a/actions/workflows/ci.yml/badge.svg)](https://github.com/fourzerosix/anarchy-a/actions/workflows/ci.yml)
[![Pages](https://img.shields.io/github/actions/workflow/status/fourzerosix/anarchy-a/static.yml?branch=main&label=pages)](https://fourzerosix.github.io/anarchy-a/)
[![Docker](https://img.shields.io/docker/v/fourzerosix/anarchy-a?sort=semver&label=docker)](https://hub.docker.com/r/fourzerosix/anarchy-a)
[![PyPI](https://img.shields.io/pypi/v/anarchy-a)](https://pypi.org/project/anarchy-a/)
[![OS](https://img.shields.io/badge/os-linux%20%7C%20macOS%20%7C%20WSL-blue)](#platform-support)
[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-blue)](LICENSE)

`anarchy-a` draws the **Circle-A** - stroke by stroke, arc by arc, in glorious color - right in your terminal. Five strokes. Sparks flying. Optional explosion. Optional blood. One cat. Absolutely no rulers.

**[Play with it in your browser](https://fourzerosix.github.io/anarchy-a/)** - it's the real C program, compiled to WebAssembly - and then **[pick up a spray can](https://fourzerosix.github.io/anarchy-a/#wall)** and do your own on a brick wall. It drips. The city will be by later with a roller.

```

                      //\\
                     //  \\
                  ---//--\\---
               ---  //    \\  ---
             //    //      \\    \\
           //     //        \\     \\
         //       //        \\       \\
        ||       //          \\       ||
        ||      //            \\      ||
       ||       //            \\       ||
       ||      //              \\      ||
       ||     //                \\     ||
   ----------//------------------\\----------
        ||   //                  \\   ||
         \\ //                    \\ //
           //                      \\
           //\\                  //\\
          //   ---            ---   \\
         //       ------------       \\
        //                            \\
        //                            \\
```

A sibling project to [`cool-s`](https://github.com/fourzerosix/cool-s). Same energy. Different symbol. Significantly more theory.

## Contents

1. [Install (no permit required)](#install-no-permit-required)
2. [Usage](#usage)
3. [Effects](#effects)
4. [Themes and styles](#themes-and-styles)
5. [The playground](#the-playground)
6. [Good places to put one](#good-places-to-put-one)
7. [The Lore](#the-lore)
8. [How it works](#how-it-works)
9. [Platform support](#platform-support)
10. [Troubleshooting](#troubleshooting)
11. [Development](#development)
12. [License](#license)
13. [Credits](#credits)

## Install (no permit required)

**pip** *(the system works for us sometimes)* - Linux and macOS, the binary is included, no compiler needed:

```bash
pipx install anarchy-a     # or: pip install anarchy-a
anarchy-a
```

**Docker** *(containerized dissent)* - flags go straight on the end:

```bash
docker run --rm -it fourzerosix/anarchy-a
docker run --rm -it fourzerosix/anarchy-a -p
```

**Apptainer** *(dissent, on a cluster, with a scheduler)*:

```bash
apptainer run docker://fourzerosix/anarchy-a
```

**From source** (Linux / macOS / WSL / BSD):

```bash
git clone https://github.com/fourzerosix/anarchy-a.git
cd anarchy-a
make
sudo make install          # /usr/local, or: make install PREFIX=~/.local
sudo make uninstall        # no hard feelings
```

**No make, no masters** - it's one C file with no dependencies:

```bash
cc -O2 -o anarchy-a src/anarchy-a.c -lm
```

## Usage

```
anarchy-a [OPTIONS]

What to watch
  -x, --fx NAME[,NAME]  Play these effects after it is drawn (see --list)
  -r, --rainbow         Rainbow finale, same as --fx rainbow
  -p, --punk            The A breaks out of the circle, and the paint runs
  -b, --bakunin         Builds it, blows it up, builds something better
  -k, --kropotkin       Mutual aid: two symbols meet
  -n, --nogods          No gods, no masters, no fire marshal
      --malatesta       Draws it three times, then three more
      --haymarket       Candles, for May 4, 1886
  -P, --play            Playground: change everything live, press ? for keys
      --show            Screensaver: every effect, shuffled, until a key is pressed
      --learn           Learn to draw it, one stroke at a time

How it looks
  -c, --crass           Crass mode: all red, drawn faster
  -t, --theme NAME      Color theme, or "random"
      --style NAME      neon, spray or classic
      --breakout        The A breaks out of the circle, no paint damage
  -s, --scale N         Rows per unit, 0.25-8 (default: fit the terminal)
      --tag TEXT        Your own words under it
      --solid           Paint a black background instead of the terminal's own
      --no-sparks       No spark particles
      --plain           ASCII only, no color
      --ascii           No Unicode, color is fine
      --color MODE      auto, never, 16, 256 or truecolor

Timing
  -f, --fast            Skip the drawing: print the finished symbol and exit
  -d, --delay USECS     Pen speed, microseconds per step (default: 30000)
      --proudhon        Very slow. Contemplative. Look at that beard
      --speed X         Effect speed, 0.2 to 4 (default: 1)
      --fps N           Frames per second, 5-120 (default: 30)
      --duration SECS   Exit by itself after this long
      --seed N          Same number, same randomness

  -l, --list            List effects, themes and styles
  -V, --version         Print the version
  -h, --help            Show this help
```

```bash
anarchy-a                        # The full experience
anarchy-a -p                     # Punk: the A explodes out, the screen bleeds
anarchy-a -b                     # Builds, destroys, builds
anarchy-a -k                     # Two symbols slide in and shake hands
anarchy-a -n                     # Fire. Fire. Fire.
anarchy-a -c -b                  # Red/explosion. No further notes.
anarchy-a -f -s 2                # Instant, large, no patience
anarchy-a -d 60000 -r            # Slow drag/rainbow, for the dreamers
anarchy-a -x pit,vinyl,wildcat   # A triple feature
anarchy-a -x wall --tag "MOM"    # Tag it, get buffed, tag it again
anarchy-a --show -t random       # Leave it running at the all-hands
```

The start of a name is enough (`-x wi`, `-t day`), and `random` works for effects, themes and styles.

## Effects

| | | |
| --- | --- | --- |
| ![flow](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/flow.png) **flow** - light runs around the circle and through the A | ![rainbow](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/rainbow.png) **rainbow** - ripples in every color (this is -r) | ![wall](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/wall.png) **wall** - you spray it, the city buffs it, it comes back |
| ![bleed](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/bleed.png) **bleed** - too much paint, until the screen is full (-p) | ![bakunin](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/bakunin.png) **bakunin** - blows up, then puts itself back together (-b) | ![kropotkin](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/kropotkin.png) **kropotkin** - two symbols meet, everyone else shows up (-k) |
| ![nogods](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/nogods.png) **nogods** - burns the screen down to ash (-n) | ![malatesta](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/malatesta.png) **malatesta** - draws it three times, then three more | ![haymarket](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/haymarket.png) **haymarket** - candles, for May 4, 1886 |
| ![swarm](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/swarm.png) **swarm** - nobody is in charge, it works out anyway | ![flag](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/flag.png) **flag** - a rag and a broom handle | ![vinyl](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/vinyl.png) **vinyl** - side A, there is no side B |
| ![zine](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/zine.png) **zine** - a copy of a copy of a copy | ![pit](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/pit.png) **pit** - the circle was always a circle pit | ![feedback](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/feedback.png) **feedback** - three chords, and the legs are the strings |
| ![button](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/button.png) **button** - one inch, goes on the jacket | ![recursion](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/recursion.png) **recursion** - an A in an O in an A in an O | ![broadcast](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/broadcast.png) **broadcast** - we interrupt this program |
| ![wildcat](https://raw.githubusercontent.com/fourzerosix/anarchy-a/main/assets/images/wildcat.png) **wildcat** - a wildcat strike |   |   |

`bleed`, `bakunin` and `nogods` end by themselves. The rest run until you press a key. In a list, the endless ones get about 7 seconds each.

There is one flash in the whole program, it is in `bakunin`, and it fades. No strobes. Be kind to your photosensitive friends.

## Themes and styles

**Themes** (`-t`): `classic` `crass` `blackflag` `syndicate` `feral` `roses` `dayglo` `neon` `acid` `bruise` `rust` `winter` `ember` `xerox`

**Styles** (`--style`):

| Style | What it is |
| --- | --- |
| `neon` | Fine braille lines with a glow around them. The default when your terminal can do it. |
| `spray` | A fat cap, soft edges and overspray. |
| `classic` | The original slashes, pipes and dashes. The default on simple terminals. |

`--breakout` works with all of them: the A goes through the circle instead of staying in it.

It looks at your terminal and does the right thing: truecolor, 256 colors, 16 colors, no color ([`NO_COLOR`](https://no-color.org) is respected), with or without Unicode.

## The playground

`anarchy-a -P`, or press `p` while any `anarchy-a` is running.

| Key | What it does |
| --- | --- |
| `space`, `right` / `left` | Next / previous effect |
| `t` / `T` | Next / previous theme |
| `s` | Style |
| `x` | Break out of the circle, or get back in |
| `r` | Surprise me |
| `d` | Draw it again |
| `b` | Blow it up |
| `f` | Freeze |
| `+` / `-` | Faster / slower |
| click, drag | Make sparks |
| `?` | All of this, on screen |
| `q`, `Esc` | Quit |

## Good places to put one

**In your shell.** `-f` prints it where the cursor is and never clears your screen:

```bash
echo 'anarchy-a -f -s 0.5' >> ~/.bashrc
```

**In a pipe.** When the output is not a terminal you get clean ASCII with no escape codes:

```bash
anarchy-a | tee /dev/pts/3          # say hi to a coworker
anarchy-a -f -s 0.5 > /etc/motd     # needs root, which is ironic
```

**As a tmux screensaver:**

```bash
tmux set -g lock-command 'anarchy-a --show' \; set -g lock-after-time 300
```

**In a teenager:**

```bash
anarchy-a --learn
```

## The Lore

### Nobody asked your permission and that's the whole point

The Circle-A is a capital A - for *anarchy* - enclosed in a circle. It is the most
universally recognized symbol of anarchism, one of the most reproduced political
symbols on the planet, and almost certainly on a jacket within 50 feet of you right
now. You have seen it on walls, on patches, on record sleeves, on the forearms of
people your parents warned you about, and on the inside cover of at least one notebook
from 1999.

You have probably drawn it yourself. This symbol wants to be drawn. It has five elements:

- Upper arc of the circle
- Lower arc of the circle
- Left leg of the A `/`
- Right leg of the A `\`
- The crossbar `-` - red, because F%!$ YOUR FEELINGS

Five strokes. Efficient. Defiant. No committee approved this design. No trademark
was registered. No logo brief was issued. A nineteen-year-old in Paris decided
the world needed a better symbol, and his friend drew one. Then everyone else drew
it too. Forever.

---

### Born in Paris, 1964 (yeah, that Paris, those 60s)

The Circle-A was invented by anarchists from the Paris Libertarian Youth group.
The primary credit goes to **Tomás Ibáñez**, a Spanish anarchist exile who had
the idea, and his companion **René Darras**, who drew it. Ibáñez was nineteen at the
time, which is the perfect age to decide you're going to design the visual identity
of a global political philosophy.

The motivation was embarrassingly practical: communists had the hammer and sickle,
a simple, spray-can-friendly symbol you could tag in three seconds. Anarchists -
who had been around longer, had more interesting ideas, and were arguably more
fun at parties - had nothing equivalent. Every time they wanted to mark their
presence they basically had to write an essay on the wall.

Ibáñez laid it out plainly: they needed something that would make "practical
activities of inscriptions and postings more efficient" and ensure "a broader
presence of the anarchist movement in the public eye." The anarchists wanted a
logo. The anticapitalists needed branding. History is full of this kind of irony
and it's fine.

The symbol spread through European anarchist circles through the late 60s. Then
punk happened and it went everywhere.

---

### What does it mean? (Ask five anarchists, get six answers)

The received interpretation: the **A** stands for *anarchy*, the **circle** is the
letter O for *order*, referencing Pierre-Joseph Proudhon's famous 1840 line from
*What Is Property?*: *"As man seeks justice in equality, so society seeks order in
anarchy."* So the symbol means: anarchy IS order, actually, you just haven't
thought hard enough about it.

Ibáñez himself, in a 2024 essay on the symbol's 60th anniversary, pushed back on
this. He noted that the O-for-order reading wasn't something he and his companions
debated when they created the symbol - it was a retrospective interpretation
that spread and stuck. He pointed to the punk variants where the A's legs
extend beyond the circle as evidence that the circle-as-O reading was never
the original intent.

So the official meaning is: whatever you need it to mean, right now, in this
context. Which is very on-brand for a philosophy that disputes the legitimacy
of central authority.

---

### The punk chapter (this is the part that matters for our purposes)

The symbol lived largely within European anarchist circles through the late 60s
and 70s. Then, in 1977, a band called **Crass** formed in a commune in Essex,
England, and everything changed.

Crass weren't your average punk band. They lived collectively. They self-released
records. They designed their own artwork - angular, confrontational, black and
white. They printed their own posters. They practiced what they screamed about.
And they adopted the Circle-A in **red**, making it the visual centerpiece of
anarcho-punk's aesthetic.

Through Crass's records, gig posters, and the broader anarcho-punk network of
zines and tape trades, the Circle-A went from a European activist symbol to a
global shorthand for a very specific kind of pissed-off. By the early 80s it was
on walls from London to São Paulo, Detroit to Tokyo. It no longer required
any theoretical background to understand. It meant: *I am not okay with how
things are. I'm telling you directly.*

That's `-c / --crass`: everything in red, delay cut down, moving faster. No time
for subtlety. The walls aren't going to tag themselves.

---

### The black flag (a brief history of fabric and fury)

The Circle-A is a 1964 invention, but anarchism's relationship with symbols goes
back much further. The **black flag** predates it by about a century.

By the early 1880s, black was already established as an anarchist color. The "Black
International" name was used by a London-based anarchist group founded in 1881. But
the moment that cemented it happened on **March 9, 1883**, in Paris, France.

**Louise Michel** - teacher, poet, veteran of the Paris Commune, already convicted
once and sentenced to a penal colony for her role in the uprising - carried a black
flag made from a rag and a broom handle through the streets in protest against hunger
and poverty. When put on trial, she told the court:

*"Why did we shelter the demonstration under the black flag? Because this flag is the
flag of strikes and it indicates that the worker has no bread."*

She got six years in prison. The black flag became the permanent symbol of anarchism.

A French anarchist paper called *Le Drapeau Noir* (The Black Flag) printed its first
issue months later. The flag appeared in Chicago at anarchist demonstrations in 1884,
described as "the fearful symbol of hunger, misery and death." Thousands marched
behind it at Kropotkin's funeral in 1921. It never stopped.

---

### The cast of characters (your field guide to the flags)

**Pierre-Joseph Proudhon (1809-1865)** - The first person to call himself an
anarchist. Coined *"property is theft"* in 1840. Was subsequently unable to attend
a dinner party without causing a scene. Wrote *What Is Property?* at 31. Had the
confident beard of a man who was absolutely certain he was right.

**Mikhail Bakunin (1814-1876)** - *"The urge to destroy is also a creative urge,"*
1842. Russian. Revolutionary. Imprisoned, exiled, escaped, kept going. Feuded with
Marx for years in a conflict that was genuinely about ideas and not at all about
the fact that they had identical energies and couldn't both be in the same room.
The `-b / --bakunin` flag is his: the symbol is built completely, there is a
pause, and then it is destroyed in an expanding shockwave. Then the rubble gets up
and builds a better one. Creative destruction. Philosophically correct.

**Peter Kropotkin (1842-1921)** - Wrote *Mutual Aid: A Factor of Evolution* (1902),
arguing that cooperation rather than competition was the primary driver of evolutionary
success. Was a prince. Gave it up. Moved to London. Kept writing. Had the most
impressive beard in the entire history of anarchism, which is saying something.
The `-k / --kropotkin` flag draws two Circle-As that **slide in from opposite
edges of the screen and meet in the middle** - because mutual aid, because
cooperation, because two symbols arriving alone and becoming adjacent is the
whole argument in 200 milliseconds. Then everybody else shows up.

**Errico Malatesta (1853-1932)** - Italian. Wrote, organized, got arrested, escaped,
wrote some more, in more countries than most people visit. Prolific. `--malatesta`
draws the symbol three times in quick succession, and then does not stop.

**Louise Michel (1830-1905)** - "The Red Virgin of Montmartre." Teacher, poet,
anarchist, Paris Commune commander, twice convicted, twice kept going. Carried
the black flag. Never stopped. Icon. Full stop. `--fx flag` is hers, broom included.

**Crass (1977-1984)** - The Essex commune punk band who painted the Circle-A
red and spray-painted it onto the walls of a generation. Brought anarchist theory
to kids who otherwise would have just been angry with no framework. Made it look
cool to be principled. Still unavailable for reunion tours.

---

### Haymarket (this one is quiet)

On May 4, 1886, workers met near Haymarket Square in Chicago, in the middle of a strike
for the eight-hour day, to protest the police killing strikers the day before. Somebody
threw a bomb. Nobody ever proved who. Police and workers died. Eight anarchists were
convicted anyway. Four were hanged on November 11, 1887, and a fifth had died in his cell
the day before. In 1893 the governor pardoned the last three and said the trial had not
been fair. It is a big part of why most of the world has its Labor Day on May 1.

`--haymarket` lights candles. No sparks, no explosions.

---

### "No gods, no masters"

*Ni Dieu ni Maître* - no gods, no masters - has been attached to anarchist
philosophy since the 1880s. It started as the title of Auguste Blanqui's
newspaper in 1880. It spread through Kropotkin's *Words of a Rebel* in 1885. It
appeared in the 1896 Bordeaux anarchist manifesto. Margaret Sanger used it as the
slogan for her birth control newspaper *The Woman Rebel* in 1914. It appeared on
tombstones. In 1965 it became a Léo Ferré song against capital punishment.

It appears on t-shirts at every record fair, vintage shop, and punk show that has
ever happened.

`-n / --nogods` displays it as the tagline and then **burns the screen down**,
because some phrases deserve punctuation.

---

### Punk mode (`-p / --punk`)

Punk variants of the Circle-A frequently show the A's legs extending **beyond**
the circle - breaking free of the enclosure, refusing containment. This is the
visual argument: the A doesn't need the circle's permission. The symbol exceeds
its frame.

In `-p` mode, the A is drawn taller and wider than the circle, its peak above and
feet below the arc. After the symbol is complete, **red paint starts dripping** from
every stroke, running down the screen in streaks that pool and rise until the
whole terminal bleeds, and the symbol comes through in black. Then it drains.

It's the most visually dramatic mode. It's also the most thematically accurate.
Punk didn't stay inside the lines.

---

### The terminal dimension

The Circle-A has been spray-painted on walls, stitched onto patches, pressed into
vinyl, printed on zines, tattooed on shoulders, painted on the sides of buildings,
stamped on boots, and screamed through PA systems in every city with a venue and
an audience that knew the words.

It had never been drawn, arc by arc, in 5-stage animated ANSI color with correct
tangent-based character selection, blood drip and fire finales, a mutual-aid handshake,
a circle pit, and a cat, in a Linux terminal.

*Until now.*

---

## How it works

Everything is in [`src/anarchy-a.c`](src/anarchy-a.c): C99, libc and `libm`, nothing else.

**The construction.**

| Stroke | What is drawn | Color in `classic` |
|------:|----------------------|---------|
| 1 | Over the top, left to right | Yellow |
| 2 | Back underneath | Yellow |
| 3 | Left leg `/`, from the foot up | Cyan |
| 4 | Right leg `\` | Magenta |
| 5 | Crossbar `-` | Red |

**The geometry.** A circle of radius 8 around 0,0. The A is inscribed: its peak is at (0, -8) and its feet are at (±5, 6.245), which is exactly on the circle, because 5² + 6.245² = 8². With `-p` and `--breakout` the peak moves to -10.6, the feet to (±7.4, 10), and the crossbar goes clean through both sides at a slight tilt, because nobody holds a can level.

**The ASCII** picks its characters from the **tangent direction**: flat is `-`, steep is `|`, and in between is `/` or `\`. Each row computes where the circle enters and leaves it, so there are no gaps, and the left half is the right half in a mirror. The test suite checks that at every scale.

**The picture.** Every frame has three layers: paint and light at 1x2 per character, braille dots at 2x4 per character, and text. They are flattened into a grid of characters, and only the cells that changed since the last frame are sent, in one synchronized update.

**The leaderless part.** `swarm` is boids: every dot looks at its neighbors, keeps some distance, roughly matches their direction, and nobody has the plan. (They do get told about the symbol. Consensus takes nine hours otherwise.)

**The good manners.** It draws on the alternate screen, so your scrollback is untouched. Ctrl-C, Ctrl-Z, `kill`, a closed window and a resize are all handled, and your terminal comes back the way it was.

**The website** and the screenshots above come from the same C file, built as a library.

## Platform support

| Platform | Status |
| --- | --- |
| Linux (x86-64, arm64) | Full support, wheels included, any distro |
| macOS 11+ (Intel, Apple silicon) | Full support, universal wheel included |
| WSL / Windows Terminal | Full support |
| FreeBSD / other POSIX | Compiles from source, should work |
| Windows (native cmd) | No, but [the website](https://fourzerosix.github.io/anarchy-a/) runs anywhere |

If your terminal was built after 1990 you're fine.

## Troubleshooting

| Symptom | Fix |
| --- | --- |
| Boxes or question marks instead of dots | Your font has no braille. Try `--style classic`, `--ascii`, or a font such as DejaVu Sans Mono |
| It's ASCII and you want neon | Your locale is not UTF-8: `export LANG=en_US.UTF-8`, or `C.UTF-8` |
| Bands instead of smooth colors | The terminal said 256 colors. If it can do more: `--color truecolor` |
| Choppy over a slow SSH link | `--fps 12`, `--style classic`, or a smaller window |
| Hard to see on a light background | `--solid`, or `-x zine`, which was born for it |
| `docker run` prints one symbol and exits | It has no terminal. Add `-it` |

## Development

```bash
make check      # smoke test, needs only a compiler
make test       # full suite in a real pseudo-terminal (pip install pytest pyte)
make fuzz       # every effect at odd sizes under sanitizers
make site       # build the website into public/
make media      # re-render the pictures in this README
```

Adding an effect takes one function and one line in a table. See [CONTRIBUTING.md](CONTRIBUTING.md). Releases are described in [RELEASING.md](RELEASING.md).

## License

**GNU General Public License v3.0** - see [LICENSE](LICENSE).

You are free to use, modify, and distribute this software under the terms of
the GPL v3. If you distribute a modified version, you must also distribute
the source code under the same license.

The circle-A symbol belongs to everyone and no one. That's kind of the point.

## Credits

- [Circle-A - Wikipedia](https://en.wikipedia.org/wiki/Circle-A) and [Anarchist symbolism](https://en.wikipedia.org/wiki/Anarchist_symbolism)
- [Tomás Ibáñez, "The circled A at 60: True and false"](https://freedomnews.org.uk/2024/04/12/the-circled-a-at-60-true-and-false/) - Freedom News, 2024
- [The demonstration of 9 March 1883](https://en.wikipedia.org/wiki/Demonstration_of_9_March_1883) - where the broom comes in
- [Haymarket affair](https://en.wikipedia.org/wiki/Haymarket_affair) - Chicago, 1886
- [Crass](https://en.wikipedia.org/wiki/Crass) - the band that made it red
- [Louise Michel](https://en.wikipedia.org/wiki/Louise_Michel) - carried the flag
- [Peter Kropotkin, *Mutual Aid*](https://en.wikipedia.org/wiki/Mutual_Aid:_A_Factor_of_Evolution) - 1902
- [Mikhail Bakunin](https://en.wikipedia.org/wiki/Mikhail_Bakunin) - 1842
- [`cool-s`](https://github.com/fourzerosix/cool-s) - the original
- More from the same crew: [DanEQ](https://github.com/fourzerosix/DanEQ), [SAMPire](https://github.com/fourzerosix/SAMPire), [SHEAradio](https://github.com/fourzerosix/SHEAradio)
