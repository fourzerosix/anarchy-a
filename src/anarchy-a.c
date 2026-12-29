/*
 * anarchy-a - Draw the Circle-A in your terminal. No rulers.
 *
 * Copyright (C) 2026 Jeremy Bell
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * The symbol itself needs no license. It belongs to everyone and no one.
 * Born in Paris, 1964. Made loud by punk rock and spray cans.
 *
 * Build:   cc -O2 -o anarchy-a src/anarchy-a.c -lm
 *
 * How it is put together
 * ----------------------
 *  1. Canvas      three layers per frame: `px` (light and paint, 1x2 per cell),
 *                 `dots` (braille, 2x4 per cell) and `txt` (characters).
 *                 compose() flattens them into `scr`, a grid of character + colors.
 *  2. The symbol  five strokes in unit coordinates: a circle of radius 8 around
 *                 0,0 and an A inside it, or bursting out of it.
 *  3. Effects     one function each, listed in the FX table. Adding one means
 *                 writing fx_something(t, dt) and adding a row to the table.
 *  4. App         intro -> flash -> effects, plus the playground and lessons.
 *  5. Outputs     the terminal driver, or (with -DANARCHY_A_LIB) the aa_*
 *                 functions that the website and scripts/render_media.py use.
 *                 Everything above step 5 is the same code in all of them.
 *
 * The engine is shared with cool-s: https://github.com/fourzerosix/cool-s
 */
#ifndef ANARCHY_A_VERSION
#define ANARCHY_A_VERSION "2.0.0"
#endif

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE
#endif
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ==== 0. Small helpers ==================================================== */
#define PI 3.14159265f
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

typedef struct { float r, g, b; } Col;

static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float minf(float a, float b) { return a < b ? a : b; }
static float maxf(float a, float b) { return a > b ? a : b; }
static int   mini(int a, int b) { return a < b ? a : b; }
static int   maxi(int a, int b) { return a > b ? a : b; }
static float fract(float v) { return v - floorf(v); }
static float smooth(float a, float b, float v) {
    v = clampf((v - a) / (b - a), 0, 1);
    return v * v * (3 - 2 * v);
}

static Col rgb(float r, float g, float b) { Col c = { r, g, b }; return c; }
static Col hex(uint32_t h) {
    return rgb((float)(h >> 16 & 255) / 255.f, (float)(h >> 8 & 255) / 255.f, (float)(h & 255) / 255.f);
}
static Col mul(Col c, float k) { return rgb(c.r * k, c.g * k, c.b * k); }
static Col add(Col a, Col b) { return rgb(a.r + b.r, a.g + b.g, a.b + b.b); }
static Col mix(Col a, Col b, float t) { return add(mul(a, 1 - t), mul(b, t)); }
static Col cmax(Col a, Col b) { return rgb(maxf(a.r, b.r), maxf(a.g, b.g), maxf(a.b, b.b)); }
static float luma(Col c) { return c.r * .30f + c.g * .59f + c.b * .11f; }
static Col hue(float h) {
    h = fract(h) * 6;
    return rgb(clampf(fabsf(h - 3) - 1, 0, 1), clampf(2 - fabsf(h - 2), 0, 1), clampf(2 - fabsf(h - 4), 0, 1));
}
static const Col WHITE = { 1, 1, 1 };

static uint32_t rng_state = 0x1964;
static uint32_t rnd_u32(void) {
    rng_state ^= rng_state << 13; rng_state ^= rng_state >> 17; rng_state ^= rng_state << 5;
    return rng_state;
}
static float rnd(void) { return (float)(rnd_u32() >> 8) / 16777216.f; }           /* 0..1  */
static float rnds(void) { return rnd() * 2 - 1; }                                 /* -1..1 */
static int   rndi(int n) { return n > 0 ? (int)(rnd_u32() % (uint32_t)n) : 0; }

static float hash2(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) >> 8) / 16777216.f;
}
static float noise2(float x, float y) {
    float fx = floorf(x), fy = floorf(y);
    int ix = (int)fx, iy = (int)fy;
    x -= fx; y -= fy;
    x = x * x * (3 - 2 * x); y = y * y * (3 - 2 * y);
    float a = hash2(ix, iy), b = hash2(ix + 1, iy), c = hash2(ix, iy + 1), d = hash2(ix + 1, iy + 1);
    return (a + (b - a) * x) * (1 - y) + (c + (d - c) * x) * y;
}
/* ==== Options shared by every output ====================================== */
enum { STYLE_NEON, STYLE_SPRAY, STYLE_CLASSIC, N_STYLES };
static const char *const STYLE_NAME[N_STYLES] = { "neon", "spray", "classic" };

static struct {
    int   style;       /* STYLE_* */
    int   theme;
    int   out;         /* the A breaks out of the circle */
    float scale;       /* rows per unit, 0 = fit the terminal */
    float unit_time;   /* seconds of pen travel per unit of line */
    int   sparks;
    int   colors;      /* 0 = none, 16, 256, 1 << 24 */
    int   utf8;
    int   solid;       /* paint black instead of leaving the terminal's own background */
    float speed;
    char  tag[64];
} O = { STYLE_NEON, 0, 0, 0, .055f, 1, 1 << 24, 1, 0, 1, "" };

/* ==== Themes: five colors, one per stroke ================================= */
typedef struct { const char *name; uint32_t c[5]; } Theme;
static const Theme THEMES[] = {
    { "classic",   { 0xffe94a, 0xffd23f, 0x3df5ff, 0xff5df0, 0xff4d4d } },
    { "crass",     { 0xff3b30, 0xd91a1a, 0xff5a4a, 0xff2a1f, 0xff7a66 } },
    { "blackflag", { 0xffffff, 0xc4c4c8, 0x8e8e96, 0xe6e6ea, 0xffffff } },
    { "syndicate", { 0xff2a2a, 0xa80f12, 0xffffff, 0xff2a2a, 0xe8e2da } },
    { "feral",     { 0x7dff6b, 0x2fae3c, 0xd8ffd0, 0x55e04a, 0xb8ff5a } },
    { "roses",     { 0xff8fb0, 0xd0365f, 0xfff3c4, 0xffd27a, 0xff5c7a } },
    { "dayglo",    { 0xff2fa0, 0xfff200, 0x39ff14, 0xff6a00, 0x00e5ff } },
    { "neon",      { 0xff2d95, 0xb56bff, 0x2de2ff, 0x5b8cff, 0xff5fd2 } },
    { "acid",      { 0xe6ff00, 0x9dff00, 0x2bff88, 0xffe600, 0xff3df2 } },
    { "bruise",    { 0xc77dff, 0x6a3fd0, 0xffd23f, 0x8ac926, 0xff4f8b } },
    { "rust",      { 0xffb366, 0xc4571b, 0xffe0b0, 0xff8a3c, 0x8fd0d0 } },
    { "winter",    { 0xffffff, 0x5cc8ff, 0x9be7ff, 0x3d8bff, 0xd8f6ff } },
    { "ember",     { 0xfff3b0, 0xff9f1c, 0xffd23f, 0xff6b0a, 0xf2350c } },
    { "xerox",     { 0xffffff, 0xb0b0b0, 0xd8d8d8, 0xf0f0f0, 0x909090 } },
};
#define N_THEMES COUNT(THEMES)
#define TC(i) hex(THEMES[O.theme].c[i])

static Col stage_col(int stage) { return TC((stage + 5) % 5); }
static Col grad(float t) {                       /* the five colors as a loop */
    t = fract(t) * 5;
    int i = (int)t;
    return mix(TC(i % 5), TC((i + 1) % 5), t - (float)i);
}

/* ==== 1. Canvas =========================================================== */
#define MAXW 400
#define MAXH 160
typedef struct { uint32_t ch, fg, bg; } Cell;    /* colors 0xRRGGBB, NOBG = leave alone */
#define NOBG 0xff000000u

static int W = 80, H = 24;                       /* cells */
#define DW (W * 2)                               /* braille dots */
#define DH (H * 4)
static Cell     scr[MAXW * MAXH];
static Col      px[MAXW * MAXH * 2];
static uint8_t  dots[MAXW * MAXH];
static Col      ink[MAXW * MAXH];
static uint32_t txt[MAXW * MAXH];
static Col      txt_col[MAXW * MAXH];
static int      ink_additive;                    /* overlapping strokes add up (VHS color split) */
static int      px_is_backdrop;                  /* px holds scenery: leave it out when there is no color */

static void canvas_clear(void) {
    size_t n = (size_t)(W * H);
    memset(px, 0, n * 2 * sizeof px[0]);
    memset(dots, 0, n);
    memset(ink, 0, n * sizeof ink[0]);
    memset(txt, 0, n * sizeof txt[0]);
    ink_additive = 0;
    px_is_backdrop = 0;
}

static void dot(int x, int y, Col c) {
    static const uint8_t BIT[4][2] = { { 1, 8 }, { 2, 16 }, { 4, 32 }, { 64, 128 } };
    if (x < 0 || y < 0 || x >= DW || y >= DH) return;
    int i = (y >> 2) * W + (x >> 1);
    ink[i] = ink_additive && dots[i] ? cmax(ink[i], c) : c;
    dots[i] |= BIT[y & 3][x & 1];
}
static void light(int x, int y, Col c) {         /* additive */
    if (x < 0 || y < 0 || x >= W || y >= H * 2) return;
    px[y * W + x] = add(px[y * W + x], c);
}
static void paint(int x, int y, Col c, float a) { /* opaque */
    if (x < 0 || y < 0 || x >= W || y >= H * 2) return;
    px[y * W + x] = mix(px[y * W + x], c, clampf(a, 0, 1));
}
static void put(int x, int y, uint32_t ch, Col c) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    txt[y * W + x] = ch;
    txt_col[y * W + x] = c;
}
static void text(int x, int y, const char *s, Col c) {
    for (; *s; s++, x++) put(x, y, (uint8_t)*s, c);
}
static void text_mid(int y, const char *s, Col c) { text((W - (int)strlen(s)) / 2, y, s, c); }

static uint32_t pack(Col c) {
    int r = (int)(clampf(c.r, 0, 1) * 255 + .5f), g = (int)(clampf(c.g, 0, 1) * 255 + .5f),
        b = (int)(clampf(c.b, 0, 1) * 255 + .5f);
    return (uint32_t)(r << 16 | g << 8 | b);
}
/* Backgrounds are rounded so slow fades do not repaint every cell on every frame. */
static uint32_t pack_bg(Col c) {
    uint32_t v = pack(c);
    if (O.solid ? 0 : (v >> 16) < 7 && (v >> 8 & 255) < 7 && (v & 255) < 7) return NOBG;
    return v & 0xfcfcfc;
}

static void compose(void) {
    static const char RAMP[] = " .:-=+*#%@";
    int glow = O.colors >= 256;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int i = y * W + x;
            Col a = px[2 * y * W + x], b = px[(2 * y + 1) * W + x];
            Cell c = { ' ', 0xffffff, O.solid && O.colors ? 0 : NOBG };
            if (glow) c.bg = pack_bg(mul(add(a, b), .5f));
            if (txt[i]) {
                c.ch = txt[i]; c.fg = pack(txt_col[i]);
            } else if (dots[i]) {
                c.fg = pack(ink[i]);
                if (O.utf8) c.ch = 0x2800u + dots[i];
                else {
                    int n = 0;
                    for (int d = dots[i]; d; d &= d - 1) n++;
                    c.ch = (uint32_t)(n > 4 ? '#' : n > 2 ? '*' : n > 1 ? ':' : '.');
                }
            } else if (glow) {
                uint32_t pa = pack_bg(a), pb = pack_bg(b);
                if (O.utf8 && pa != pb) {
                    if (pa == NOBG)      { c.ch = 0x2584; c.fg = pb; c.bg = NOBG; }   /* lower half */
                    else                 { c.ch = 0x2580; c.fg = pa; c.bg = pb; }     /* upper half */
                } else c.bg = O.utf8 ? pa : c.bg;
            } else if (!px_is_backdrop) {
                float l = luma(mul(add(a, b), .5f));
                if (l > .08f) {
                    c.ch = (uint32_t)RAMP[mini(9, (int)(l * 10))];
                    c.fg = pack(mul(add(a, b), .5f / maxf(l, .3f)));
                }
            }
            scr[i] = c;
        }
}

/* ==== Lines, particles ==================================================== */
/* Distance from a point to a segment; *t is where along it, 0..1. */
static float seg_dist(float px_, float py_, float ax, float ay, float bx, float by, float *t) {
    float dx = bx - ax, dy = by - ay, l = dx * dx + dy * dy;
    float k = l > 1e-6f ? clampf(((px_ - ax) * dx + (py_ - ay) * dy) / l, 0, 1) : 0;
    float ex = px_ - ax - dx * k, ey = py_ - ay - dy * k;
    *t = k;
    return sqrtf(ex * ex + ey * ey);
}

typedef Col (*Shade)(float t, const void *arg);
static Col shade_flat(float t, const void *arg) { (void)t; return *(const Col *)arg; }

/* One stroke in dot coordinates, in the current style. */
static void stroke(float ax, float ay, float bx, float by, float thick, float glow, float alpha,
                   int style, Shade sh, const void *arg) {
    float x0 = minf(ax, bx), x1 = maxf(ax, bx), y0 = minf(ay, by), y1 = maxf(ay, by), t;
    if (x1 < -200 || y1 < -200 || x0 > DW + 200 || y0 > DH + 200) return;

    if (glow > 0 && O.colors >= 256) {
        float R = thick * 2.2f + 7, k = glow * alpha;
        int X0 = maxi(0, (int)((x0 - R) / 2)), X1 = mini(W - 1, (int)((x1 + R) / 2));
        int Y0 = maxi(0, (int)((y0 - R) / 2)), Y1 = mini(H * 2 - 1, (int)((y1 + R) / 2));
        for (int y = Y0; y <= Y1; y++)
            for (int x = X0; x <= X1; x++) {
                float d = seg_dist((float)x * 2 + 1, (float)y * 2 + 1, ax, ay, bx, by, &t);
                if (d >= R) continue;
                d = 1 - d / R;
                int i = y * W + x;
                px[i] = cmax(px[i], mul(sh(t, arg), d * d * k));
            }
    }
    if (style == STYLE_CLASSIC) {
        float dx = bx - ax, dy = by - ay;
        int n = (int)(maxf(fabsf(dx) / 2, fabsf(dy) / 4) * 2) + 1;
        char g = fabsf(dy) > 2.2f * fabsf(dx) ? '|' : fabsf(dx) > 2.2f * fabsf(dy) ? '-' : dx * dy > 0 ? '\\' : '/';
        for (int i = 0; i <= n; i++) {
            float k = (float)i / (float)n;
            put((int)floorf((ax + dx * k) / 2), (int)floorf((ay + dy * k) / 4), (uint32_t)g, mul(sh(k, arg), alpha));
        }
        return;
    }
    float hw = maxf(thick * .5f, .71f);
    int X0 = maxi(0, (int)floorf(x0 - hw)), X1 = mini(DW - 1, (int)ceilf(x1 + hw));
    int Y0 = maxi(0, (int)floorf(y0 - hw)), Y1 = mini(DH - 1, (int)ceilf(y1 + hw));
    for (int y = Y0; y <= Y1; y++)
        for (int x = X0; x <= X1; x++)
            if (seg_dist((float)x + .5f, (float)y + .5f, ax, ay, bx, by, &t) <= hw)
                dot(x, y, mul(sh(t, arg), alpha));
}
static void line(float ax, float ay, float bx, float by, float thick, float glow, Col c) {
    stroke(ax, ay, bx, by, thick, glow, 1, O.style == STYLE_CLASSIC ? STYLE_CLASSIC : STYLE_NEON, shade_flat, &c);
}

typedef struct { float x, y, vx, vy, life, max, grav, drag; Col c; char ch; } Part;
#define MAX_PARTS 1600
static Part parts[MAX_PARTS];
static int  part_next;

static Part *spawn(float x, float y, float vx, float vy, float life, float grav, Col c) {
    Part *p = &parts[part_next];
    part_next = (part_next + 1) % MAX_PARTS;
    memset(p, 0, sizeof *p);
    p->x = x; p->y = y; p->vx = vx; p->vy = vy;
    p->life = p->max = life; p->grav = grav; p->drag = .6f; p->c = c;
    return p;
}
static void burst(float x, float y, int n, float speed, Col c) {
    if (!O.sparks) return;
    for (int i = 0; i < n; i++) {
        float a = rnd() * 2 * PI, v = speed * (.3f + rnd());
        spawn(x, y, cosf(a) * v, sinf(a) * v - speed * .4f, .35f + rnd() * .8f, 45, mix(c, WHITE, rnd() * .6f));
    }
}
static void parts_clear(void) { memset(parts, 0, sizeof parts); }
static void parts_step(float dt) {
    static const char SC[] = "`'.+*";
    for (int i = 0; i < MAX_PARTS; i++) {
        Part *p = &parts[i];
        if (p->life <= 0) continue;
        p->life -= dt;
        p->vy += p->grav * dt;
        p->vx -= p->vx * p->drag * dt; p->vy -= p->vy * p->drag * dt;
        p->x += p->vx * dt; p->y += p->vy * dt;
        if (p->life <= 0 || p->x < -20 || p->x > DW + 20 || p->y > DH + 20) { p->life = 0; continue; }
        float k = clampf(p->life / p->max, 0, 1);
        Col c = mul(p->c, .35f + .65f * k);
        int cx = (int)floorf(p->x / 2), cy = (int)floorf(p->y / 4);
        if (p->ch) put(cx, cy, (uint8_t)p->ch, c);
        else if (O.style == STYLE_CLASSIC || !O.utf8) {
            if (cx >= 0 && cy >= 0 && cx < W && cy < H && !txt[cy * W + cx]) put(cx, cy, (uint8_t)SC[(int)(k * 4.9f)], c);
        } else {
            dot((int)p->x, (int)p->y, c);
            light(cx, (int)floorf(p->y / 2), mul(c, .22f * k));
        }
    }
}
/* ==== 2. The symbol ======================================================= */
/*
 *  stroke 0  over the top, left to right     The A is inscribed: its peak and
 *  stroke 1  back underneath, right to left  feet touch the circle. With `out`
 *  stroke 2  left leg, from the foot up      it does not ask, and goes through.
 *  stroke 3  right leg, down
 *  stroke 4  the crossbar
 */
#define R0 8.f
typedef struct { float px, py, fx, fy, bx, by0, by1; } Legs;     /* peak, foot, bar half width, bar left/right y */
static const Legs LEGS[2] = {
    { 0, -8.0f, 5.00f, 6.245f,  3.37f, 1.6f, 1.6f },
    { 0, -10.6f, 7.4f, 10.0f,  10.6f, 2.7f, 1.2f },
};
static const float STROKE_LEN[5] = { 25.1f, 25.1f, 15.1f, 15.1f, 6.7f };

enum { C_STAGE, C_FLOW, C_RAINBOW, C_SOLID, C_WHITEHOT };
typedef struct {
    float cx, cy, u;                             /* center and dots per unit */
    float rot, yaw, pitch;                       /* radians */
    float prog;                                  /* how many of the 5 strokes are drawn */
    float phase, alpha, glow, thick;             /* thick 0 = automatic */
    float wob, wobt, wobk;                       /* vibration: size in units, time, lobes */
    int   mode, style, out;
    Col   col;
} Sym;

static float extent(int out) { return out ? 11.2f : 8.5f; }
static float fit_unit(int out) {
    float e = extent(out) * 2, u = minf((float)(DH - 12) / e, (float)(DW - 6) / e);
    if (O.scale > 0) u = minf(u, O.scale * 4);
    return maxf(u, .8f);
}
static Sym main_sym(void) {
    Sym s;
    memset(&s, 0, sizeof s);
    s.cx = (float)DW / 2; s.cy = (float)(DH - 8) / 2;
    s.u = fit_unit(O.out);
    s.prog = 5; s.alpha = 1; s.glow = .62f;
    s.style = O.style; s.out = O.out;
    return s;
}
/* For effects that move the symbol around: the classic letters only work standing still. */
static Sym free_sym(void) {
    Sym s = main_sym();
    s.style = STYLE_NEON;
    return s;
}

static Col shade_at(const Sym *s, int st, float t) {
    float f = st == 0 || st == 2 ? t * .5f : st == 4 ? t : .5f + t * .5f;
    switch (s->mode) {
    case C_FLOW: {
        float d = fract(s->phase * (st < 2 ? 1 : 1.35f) + (st == 4 ? .4f : 0) - f);     /* 0 at the head, growing along the tail */
        float k = d < .45f ? 1 - d / .45f : d > .97f ? (d - .97f) / .03f : 0;
        return mix(mul(grad(f * .8f + (st > 1 ? .4f : 0) - s->phase * .2f), .55f + .45f * k), WHITE, k * k * k * .9f);
    }
    case C_RAINBOW:  return hue(f * .9f + (st > 1 ? .35f : 0) - s->phase);
    case C_SOLID:    return s->col;
    case C_WHITEHOT: return mix(stage_col(st), WHITE, s->phase);
    default:         return stage_col(st);
    }
}

static void sym_pt(const Sym *s, int st, float t, float *x, float *y) {
    const Legs *l = &LEGS[s->out];
    if (st < 2) {
        float a = PI * (t + (st ? 0 : 1)), r = R0;
        if (s->wob > 0) r += s->wob * sinf(a * s->wobk + s->wobt * 9) * cosf(s->wobt * 23 + a);
        *x = cosf(a) * r; *y = sinf(a) * r;
        return;
    }
    float ax, ay, bx, by;
    if (st == 2)      { ax = -l->fx; ay = l->fy; bx = l->px; by = l->py; }
    else if (st == 3) { ax = l->px;  ay = l->py; bx = l->fx; by = l->fy; }
    else              { ax = -l->bx; ay = l->by0; bx = l->bx; by = l->by1; }
    *x = ax + (bx - ax) * t; *y = ay + (by - ay) * t;
    if (s->wob > 0) {                            /* a plucked string */
        float w = s->wob * 1.2f * sinf(PI * t) * sinf(t * PI * 3 + (float)st) * sinf(s->wobt * 31 + (float)st * 2), d = hypotf(bx - ax, by - ay);
        *x += -(by - ay) / d * w; *y += (bx - ax) / d * w;
    }
}
static void project(const Sym *s, float X, float Y, float *ox, float *oy) {
    float Z = -X * sinf(s->yaw), k;
    X *= cosf(s->yaw);
    k = Y * cosf(s->pitch) - Z * sinf(s->pitch); Z = Y * sinf(s->pitch) + Z * cosf(s->pitch); Y = k;
    k = X * cosf(s->rot) - Y * sinf(s->rot); Y = X * sinf(s->rot) + Y * cosf(s->rot); X = k;
    k = s->u * 30 / (30 + Z);
    *ox = s->cx + X * k; *oy = s->cy + Y * k;
}
static void sym_dot(const Sym *s, int st, float t, float *x, float *y) {
    sym_pt(s, st, t, x, y);
    project(s, *x, *y, x, y);
}
static float sym_thick(const Sym *s) {
    return s->thick > 0 ? s->thick : s->style == STYLE_SPRAY ? maxf(2.6f, s->u * 1.5f) : maxf(1.5f, s->u * .34f);
}

/* Distance in units from a point to whatever is drawn so far; *st and *t say which stroke, and where on it. */
static float sym_sdf(int out, float prog, float x, float y, int *st, float *t) {
    const Legs *l = &LEGS[out];
    float best = 1e6f, k, p, r = hypotf(x, y);
    int half = y >= 0;
    if (fabsf(r - R0) < 5) {
        float a = atan2f(y, x) / PI;             /* -1..1 */
        k = half ? a : a + 1; p = prog - (float)half;
        if (p > 0 && k <= p) { best = fabsf(r - R0); *st = half; *t = k; }
        else for (int i = 0; i < 2; i++) {       /* not that far yet: nearest loose end */
            p = clampf(prog - (float)i, 0, 1);
            if (p <= 0) continue;
            float e = PI * (p + (i ? 0 : 1)), d = hypotf(x - cosf(e) * R0, y - sinf(e) * R0);
            if (d < best) { best = d; *st = i; *t = p; }
        }
    }
    for (int i = 2; i < 5; i++) {
        p = clampf(prog - (float)i, 0, 1);
        if (p <= 0) break;
        float ax = i == 2 ? -l->fx : i == 3 ? l->px : -l->bx, ay = i == 2 ? l->fy : i == 3 ? l->py : l->by0;
        float bx = i == 2 ? l->px : i == 3 ? l->fx : l->bx, by = i == 2 ? l->py : i == 3 ? l->fy : l->by1;
        float d = seg_dist(x, y, ax, ay, ax + (bx - ax) * p, ay + (by - ay) * p, &k);
        if (d < best) { best = d; *st = i; *t = k * p; }
    }
    return best;
}
/* Is this pixel (1x2 per cell) under a symbol with strokes 2*hw units wide? Returns the distance past the edge. */
static float px_sdf(const Sym *s, int x, int y) {
    int st = 0;
    float t = 0, X = ((float)x * 2 + 1 - s->cx) / s->u, Y = ((float)y * 2 + 1 - s->cy) / s->u;
    float c = cosf(s->rot), n = sinf(s->rot);
    return sym_sdf(s->out, s->prog, X * c + Y * n, Y * c - X * n, &st, &t) - sym_thick(s) * .5f / s->u;
}

/* A fat cap: soft edges and overspray, painted into px. */
static void spray_sym(const Sym *s) {
    float hw = sym_thick(s) * .5f / s->u, e = extent(s->out) + 2, c = cosf(s->rot), n = sinf(s->rot);
    float R = e * s->u * 1.42f / 2;
    int X0 = maxi(0, (int)(s->cx / 2 - R)), X1 = mini(W - 1, (int)(s->cx / 2 + R));
    int Y0 = maxi(0, (int)(s->cy / 2 - R)), Y1 = mini(H * 2 - 1, (int)(s->cy / 2 + R));
    for (int y = Y0; y <= Y1; y++)
        for (int x = X0; x <= X1; x++) {
            int st = 0;
            float t = 0, X = ((float)x * 2 + 1 - s->cx) / s->u, Y = ((float)y * 2 + 1 - s->cy) / s->u;
            float d = sym_sdf(s->out, s->prog, X * c + Y * n, Y * c - X * n, &st, &t);
            float a = clampf((hw - d) / (.4f * hw) + .35f, 0, 1), far = (d - hw) / (hw * 1.5f);
            if (a < .9f && far < 1 && hash2(x, y) < (1 - far) * (1 - far) * .42f) a = maxf(a, .35f + .4f * hash2(y, x));
            if (a > 0) paint(x, y, mul(shade_at(s, st, t), .9f + .2f * noise2((float)x * .4f, (float)y * .4f)), a * s->alpha);
        }
}

/* The original look: slashes, pipes and dashes on whole cells, two wide, and exactly mirrored. */
static void classic_sym(const Sym *s) {
    const Legs *l = &LEGS[s->out];
    float n = s->u / 4, X0 = floorf(s->cx / 2), Y0 = floorf(s->cy / 4) + .5f, yb = floorf(((l->by0 + l->by1) / 2) * n + Y0);
#define CELL(col, row, st, t, ch) do { if ((t) <= s->prog - (float)(st)) \
        put((int)(col), (int)(row), (uint32_t)(ch), mul(shade_at(s, (st), clampf((t), 0, 1)), s->alpha)); } while (0)
    for (float r = floorf(Y0 - (R0 + .6f) * n); r <= Y0 + (R0 + .6f) * n; r++) {
        float a = clampf((r - Y0) / n, -R0, R0), b = clampf((r + 1 - Y0) / n, -R0, R0);
        if (a == b) continue;
        float ha = sqrtf(R0 * R0 - a * a) * 2 * n, hb = sqrtf(R0 * R0 - b * b) * 2 * n;
        float lo = minf(ha, hb), hi = a * b < 0 ? R0 * 2 * n : maxf(ha, hb), y = (a + b) / 2;
        int low = y > .01f / n, wide = hi - lo > 3.2f;
        int c0 = wide ? (int)(lo + .5f) : (int)((lo + hi) / 2 - .5f), c1 = wide ? maxi(c0, (int)(hi - .5f)) : c0 + 1;
        for (int c = c0; c <= c1; c++) {
            float g = atan2f(fabsf(y), ((float)c + .5f) / (2 * n)) / PI;                     /* 0 at the sides, .5 at the top */
            uint32_t R = wide ? '-' : hi - lo < 1.1f ? '|' : low ? '/' : '\\', L = R == '/' ? '\\' : R == '\\' ? '/' : R;
            CELL(X0 + (float)c, r, low, low ? g : 1 - g, R);
            CELL(X0 - 1 - (float)c, r, low, low ? 1 - g : g, L);
        }
    }
    for (int c = 0; c < (int)(l->bx * 2 * n + .5f); c++) {
        float t = .5f + ((float)c + .5f) / (l->bx * 4 * n);
        CELL(X0 + (float)c, yb, 4, t, '-');
        CELL(X0 - 1 - (float)c, yb, 4, 1 - t, '-');
    }
    for (float r = floorf(l->py * n + Y0 + .5f); r <= floorf(l->fy * n + Y0); r++) {
        float t = clampf(((r + .5f - Y0) / n - l->py) / (l->fy - l->py), 0, 1);
        int c = (int)(t * l->fx * 2 * n);
        for (int k = 0; k < 2; k++) {
            CELL(X0 + (float)(c + k), r, 3, t, '\\');
            CELL(X0 - 1 - (float)(c + k), r, 2, 1 - t, '/');
        }
    }
#undef CELL
}

typedef struct { const Sym *s; int st; float t0, t1; } SymArg;
static Col shade_sym(float t, const void *arg) {
    const SymArg *a = arg;
    return shade_at(a->s, a->st, a->t0 + (a->t1 - a->t0) * t);
}
static void draw_sym(const Sym *s) {
    int still = s->yaw == 0 && s->pitch == 0 && s->wob <= 0;
    if (s->style == STYLE_CLASSIC && still && s->rot == 0) { classic_sym(s); return; }
    if (s->style == STYLE_SPRAY && still && O.colors >= 256) { spray_sym(s); return; }
    float thick = s->style == STYLE_SPRAY ? sym_thick(s) * .55f : sym_thick(s);
    for (int st = 0; st < 5; st++) {
        float p = clampf(s->prog - (float)st, 0, 1), ax, ay, bx, by;
        if (p <= 0) break;
        int n = st < 2 ? (int)clampf(s->u * 2.5f, 10, 36) : s->wob > 0 ? 18 : 1;
        n = maxi(1, (int)ceilf((float)n * p));
        sym_dot(s, st, 0, &ax, &ay);
        for (int i = 0; i < n; i++) {
            SymArg a = { s, st, p * (float)i / (float)n, p * (float)(i + 1) / (float)n };
            sym_dot(s, st, a.t1, &bx, &by);
            stroke(ax, ay, bx, by, thick, s->glow, s->alpha, STYLE_NEON, shade_sym, &a);
            ax = bx; ay = by;
        }
    }
}
/* A random point on the symbol, in dots. */
static void point_on(const Sym *s, float *x, float *y) {
    int k = rndi(87), st = k < 25 ? 0 : k < 50 ? 1 : k < 65 ? 2 : k < 80 ? 3 : 4;
    sym_dot(s, st, rnd(), x, y);
}
static void pen_tip(const Sym *s, float *x, float *y) {
    int st = mini(4, maxi(0, (int)s->prog));
    sym_dot(s, st, clampf(s->prog - (float)st, 0, 1), x, y);
}

/* ==== 3. Effects ========================================================== */
/*
 * Every effect is fx_name(t, dt): t is seconds since it started and is 0 on
 * the first call, which is when it should set itself up. It draws into an
 * already cleared canvas. Effects with a length end by themselves; the others
 * run until a key is pressed.
 */
static struct { float x, y; int down; } mouse = { -1, -1, 0 };
static int  post_shift[MAXH];                    /* sideways row shift applied after compose() */
static char quip_text[80] = "~ anarchy-a ~";
static const char *day_quip;                     /* some dates have their own */

static const char *const QUIPS[] = {
    "~ anarchy-a ~",
    "no gods, no masters",
    "no rulers. freehand only.",
    "five strokes, zero permission",
    "this symbol was not approved by a committee",
    "drawn by nobody, owned by everybody",
    "ask five anarchists, get six answers",
    "made in Paris, 1964. loud since 1977.",
    "consensus reached after nine hours",
    "mutual aid is a potluck. bring a dish.",
    "property is theft. nice jacket, though.",
    "question authority. cite your sources.",
    "no parent process",
    "this user is not in the sudoers file. good.",
    "root is a social construct",
    "chmod 777 the means of production",
    "your parents warned you about this program",
    "three chords and a photocopier",
};
static void new_quip(void) {
    snprintf(quip_text, sizeof quip_text, "%s", O.tag[0] ? O.tag : day_quip ? day_quip : QUIPS[rndi(COUNT(QUIPS))]);
    day_quip = NULL;
}
static void typed(int y, const char *s, float t, Col c) {        /* centered, as if from a typewriter */
    int n = (int)strlen(s), shown = maxi(0, mini(n, (int)(t * 26))), x = (W - n) / 2;
    for (int i = 0; i < shown; i++) put(x + i, y, (uint8_t)s[i], c);
}
static void tagline(float t) { typed(H - 2, quip_text, t, grad(.45f)); }
static void plate(int y, const char *s) {        /* something dark to read it on */
    int n = (int)strlen(s) + 4;
    for (int j = y * 2 - 1; j <= y * 2 + 2; j++) for (int x = 0; x < n; x++) paint((W - n) / 2 + x, j, rgb(.03f, .02f, .02f), .85f);
}
static const char *caption(const char *s) { return O.tag[0] ? O.tag : s; }

static void starfield(float t, float dim) {
    for (int i = 0; i < W * H / 26; i++) {
        float tw = .35f + .65f * fabsf(sinf(t * (.5f + hash2(i, 3)) + (float)i));
        dot((int)(hash2(i, 1) * (float)DW), (int)(hash2(i, 2) * (float)DH), mul(rgb(.8f, .85f, 1), tw * dim));
    }
}
static Col brick(int x, int y) {
    int row = (int)floorf((float)y / 4), bx = x + (row & 1) * 6, m = ((y % 4) + 4) % 4;
    float g = .82f + .3f * hash2(x, y), tone = .75f + .4f * hash2(bx / 12, row);
    Col c = m == 3 || bx % 12 == 11 ? rgb(.17f, .15f, .15f) : mul(rgb(.36f, .15f, .12f), tone);
    return mul(c, g * (.72f + .28f * noise2((float)x * .05f, (float)y * .08f)));
}

static void fx_flow(float t, float dt) {
    Sym s = main_sym();
    s.mode = C_FLOW; s.phase = t * .3f;
    draw_sym(&s);
    if (O.sparks && rnd() < dt * 7) {
        float x, y;
        point_on(&s, &x, &y);
        spawn(x, y, rnds() * 6, -8 - rnd() * 12, .5f + rnd() * .6f, 0, mix(grad(rnd()), WHITE, .4f));
    }
    tagline(t);
}

static void fx_rainbow(float t, float dt) {
    (void)dt;
    for (int k = 0; k < 6; k++) {
        float e = fract(t * .16f + (float)k / 6);
        Sym s = free_sym();
        s.u *= 1 + e * e * 5;
        s.thick = 1.5f; s.glow = 0; s.alpha = powf(1 - e, 1.3f) * .75f * smooth(0, .12f, e);
        s.mode = C_RAINBOW; s.phase = t * .25f - e * 1.2f;
        draw_sym(&s);
    }
    Sym s = main_sym();
    s.mode = C_RAINBOW; s.phase = t * .45f; s.glow = .8f;
    draw_sym(&s);
    tagline(t);
}

/* You spray it. The city paints over it. You spray it. */
#define WALL_LOOP 13.f
static float buffed(const Sym *s, float cyc, float k, int x, int y, float *rx, float *ry) {
    float r = s->u * extent(s->out) * .56f, X = ((float)x - s->cx / 2) / r, Y = ((float)y - s->cy / 2) / r;
    float edge = .08f * (noise2((float)y * .5f + cyc * 9, 3) - .5f), p = k * 5, lane = floorf((X + 1) * 2.5f);
    int cur = mini(4, (int)p);
    float along = p - (float)cur, tip = cur & 1 ? 1 - 2 * along : 2 * along - 1;
    *rx = s->cx / 2 + (((float)cur + .5f) / 2.5f - 1) * r; *ry = s->cy / 2 + tip * r;
    if (fabsf(X + edge) > 1 || fabsf(Y + edge) > 1) return 0;
    if ((int)lane < cur || k >= 1) return 1;
    return (int)lane == cur && (cur & 1 ? Y > tip : Y < tip);
}
static void fx_wall(float t, float dt) {
    static Col wall[MAXW * MAXH * 2];
    static struct { float x, y, len, max, v; Col c; } drip[48];
    static float ox, oy;
    static int nd, cyc, w0, h0;
    static const Col GREY[] = { { .52f, .52f, .50f }, { .60f, .57f, .50f }, { .45f, .48f, .50f }, { .56f, .55f, .56f } };
    px_is_backdrop = 1;
    if (t == 0 || w0 != W || h0 != H) {
        w0 = W; h0 = H; nd = 0; ox = oy = 0; cyc = (int)(t / WALL_LOOP);
        for (int y = 0; y < H * 2; y++) for (int x = 0; x < W; x++) wall[y * W + x] = brick(x, y);
    }
    Sym s = main_sym();
    float c = fmodf(t, WALL_LOOP), rx, ry;
    s.u *= .94f; s.cx += ox; s.cy += oy;
    if ((int)(t / WALL_LOOP) != cyc) {           /* the grey stays on the wall, and so do the drips it missed */
        for (int i = 0; i < nd; i++)
            for (float d = 0; d < drip[i].len; d += 1) {
                int x = (int)(drip[i].x / 2), y = (int)((drip[i].y + d) / 2);
                if (x >= 0 && x < W && y >= 0 && y < H * 2) wall[y * W + x] = drip[i].c;
            }
        for (int y = 0; y < H * 2; y++) for (int x = 0; x < W; x++)
            if (buffed(&s, (float)cyc, 1, x, y, &rx, &ry) > 0) wall[y * W + x] = mul(GREY[cyc & 3], .93f + .1f * hash2(x, y));
        cyc++; nd = 0;
        s.cx -= ox; s.cy -= oy;
        ox = rnds() * (float)DW * .12f; oy = rnds() * 6;
        s.cx += ox; s.cy += oy;
    }
    memcpy(px, wall, sizeof px[0] * (size_t)(W * H * 2));
    s.style = O.style == STYLE_CLASSIC && O.colors >= 256 && !O.utf8 ? STYLE_CLASSIC : STYLE_SPRAY;
    s.prog = 5 * clampf(c / 5, 0, 1); s.glow = 0; s.rot = cyc % 3 == 1 ? .1f : cyc % 3 == 2 ? -.12f : 0;
    s.mode = C_SOLID; s.col = O.theme ? grad((float)cyc * .4f) : cyc % 3 == 0 ? rgb(.93f, .1f, .12f) : cyc % 3 == 1 ? rgb(.96f, .95f, .9f) : rgb(.06f, .06f, .07f);
    draw_sym(&s);
    if (c < 5 && O.sparks) {
        float x, y;
        pen_tip(&s, &x, &y);
        for (int i = 0; i < 5; i++) spawn(x + rnds() * 5, y + rnds() * 5, rnds() * 30, rnds() * 30, .2f, 0, mix(s.col, WHITE, .3f));
        if (nd < COUNT(drip) && rnd() < dt * 9) {
            drip[nd].x = x + rnds() * s.u; drip[nd].y = y; drip[nd].len = 0; drip[nd].max = s.u * (1 + rnd() * rnd() * 7);
            drip[nd].v = 3 + rnd() * 9; drip[nd].c = mul(s.col, .92f); nd++;
        }
    }
    for (int i = 0; i < nd; i++) {
        drip[i].len = minf(drip[i].max, drip[i].len + drip[i].v * dt * (1.2f - drip[i].len / drip[i].max));
        for (float d = 0; d < drip[i].len; d += 1) paint((int)(drip[i].x / 2), (int)((drip[i].y + d) / 2), drip[i].c, .9f);
    }
    char b[64];
    float k = clampf((c - 8) / 3, 0, 1);
    if (k > 0) {
        for (int y = 0; y < H * 2; y++) for (int x = 0; x < W; x++)
            if (buffed(&s, (float)cyc, k, x, y, &rx, &ry) > 0) {
                px[y * W + x] = mul(GREY[cyc & 3], .93f + .1f * hash2(x, y));
                if (y & 1) { dots[y / 2 * W + x] = 0; txt[y / 2 * W + x] = 0; }
            }
        if (k < 1) {                             /* the roller */
            int hw = maxi(2, (int)(s.u * extent(s.out) * .56f / 5));
            for (int y = -1; y <= 1; y++) for (int x = -hw; x <= hw; x++) paint((int)rx + x, (int)ry + y, mul(rgb(.86f, .84f, .78f), y ? .8f : 1), 1);
            line(rx * 2 + (float)hw * 2, ry * 2, rx * 2 + (float)hw * 2 + 6, ry * 2 + 8, 1.6f, 0, rgb(.7f, .7f, .72f));
            line(rx * 2 + (float)hw * 2 + 6, ry * 2 + 8, rx * 2 + (float)hw * 2 + 6, ry * 2 + 40, 2.2f, 0, rgb(.75f, .55f, .3f));
        }
    }
    if (c < 8) { if (c > 5) typed(H - 2, caption(cyc ? "it came back" : "wet paint"), c - 5, WHITE); }
    else {
        snprintf(b, sizeof b, k < 1 ? "the city has arrived" : "sprayed %d. buffed %d. your move.", cyc + 1, cyc + 1);
        typed(H - 2, b, k < 1 ? c - 8 : c - 11, WHITE);
    }
}

/* -p: too much paint. */
static void fx_bleed(float t, float dt) {
    static float under[MAXW];
    (void)dt;
    Sym s = main_sym();
    if (s.style == STYLE_NEON) s.thick = maxf(2.2f, s.u * .8f);
    if (O.colors < 256) s.style = O.style;
    Col blood = O.theme ? TC(0) : rgb(.88f, .04f, .08f);
    s.mode = C_SOLID; s.col = blood; s.glow = .35f;
    float level = (float)H * 2 * (1 - smooth(4.6f, 9.4f, t) * 1.12f + smooth(11.2f, 13.9f, t) * 1.2f);
    draw_sym(&s);
    for (int x = 0; x < W; x++) {
        float n = noise2((float)x * .45f, 3), slow = noise2((float)x * .13f, 9), src = -1, d = maxf(0, t - .8f - slow * 2.4f);
        float len = n > .58f ? d * d * (1 + 7 * n * n) : d * (.4f + n);
        under[x] = level + sinf((float)x * .21f + t * 2.2f) * 1.2f + sinf((float)x * .09f - t * 1.4f) * 1.4f;
        for (int y = 0; y < H * 2; y++) {
            float e = px_sdf(&s, x, y);
            int in = e < 0 && t < 13.2f;
            if (in) src = (float)y;
            float run = (float)y - src;
            if ((float)y > under[x]) {
                float deep = ((float)y - under[x]) / 14;
                paint(x, y, in ? rgb(.03f, 0, .01f) : mul(blood, deep < .12f ? 1.15f : .82f - .32f * clampf(deep * .5f, 0, 1)), 1);
                if (y & 1) { dots[y / 2 * W + x] = 0; txt[y / 2 * W + x] = 0; }
            } else if (!in && src >= 0 && run < len && t < 12)
                paint(x, y, run > len - 1.6f ? mix(blood, WHITE, .25f) : mul(blood, .8f - .25f * run / maxf(len, 1)), n > .58f ? 1 : .8f);
        }
    }
    if (t > 1 && t < 9) typed(H - 2, caption("the A does not need the circle's permission"), t - 1, WHITE);
}

/* -b: "The passion for destruction is a creative passion, too." So it puts itself back together. */
#define BOOM 1.4f
static void fx_bakunin(float t, float dt) {
    static struct { float x, y, vx, vy, hx, hy, floor; int st; } p[900];
    static int blown;
    Sym s = main_sym(), goal = main_sym();
    goal.out = 1; goal.u = fit_unit(1);
    float e = t - BOOM, ground = (float)(DH - 10);
    if (t == 0) blown = 0;
    if (e < 0) {
        float k = t / BOOM;
        s.cx += rnds() * k * k * 3; s.cy += rnds() * k * k * 2;
        s.mode = C_WHITEHOT; s.phase = k * k; s.glow = .6f + k * k;
        draw_sym(&s);
        return;
    }
    if (!blown) {
        blown = 1;
        for (int i = 0; i < COUNT(p); i++) {
            int k = i % 87, st = k < 25 ? 0 : k < 50 ? 1 : k < 65 ? 2 : k < 80 ? 3 : 4;
            float q = rnd(), a, v = (float)DH * (.25f + rnd() * 1.1f);
            sym_dot(&s, st, q, &p[i].x, &p[i].y);
            sym_dot(&goal, st, q, &p[i].hx, &p[i].hy);
            p[i].hx += rnds() * sym_thick(&goal) * .4f; p[i].hy += rnds() * sym_thick(&goal) * .4f;
            a = atan2f(p[i].y - s.cy, p[i].x - s.cx) + rnds() * .6f;
            p[i].vx = cosf(a) * v * 1.4f; p[i].vy = sinf(a) * v - (float)DH * .3f;
            p[i].st = st; p[i].floor = ground - rnd() * rnd() * 9;
        }
    }
    float R = e * (float)W * .34f;               /* fireball, then smoke */
    if (e < 3.4f)
        for (int y = 0; y < H * 2; y++)
            for (int x = 0; x < W; x++) {
                float dx = (float)x - s.cx / 2, dy = (float)y - s.cy / 2, d = hypotf(dx, dy) / minf(R + 3, (float)H * 1.1f);
                if (d > 1.3f) continue;
                float n = noise2((float)x * .16f, (float)y * .16f - e * 2) * .7f + noise2((float)x * .45f, (float)y * .45f - e * 4) * .3f;
                float v = clampf(1.25f - d + (n - .5f) * 1.3f, 0, 1) * (1 - smooth(1.2f, 3.4f, e)), hot = 1.2f - e * .8f + n * .4f;
                paint(x, y, hot > .5f ? mix(rgb(.95f, .25f, .03f), rgb(1, .93f, .6f), clampf(hot * 2 - 1, 0, 1)) : mix(rgb(.13f, .11f, .12f), rgb(.8f, .2f, .04f), clampf(hot * 2, 0, 1)), v);
            }
    if (e < 2.4f)
        for (int i = 0; i < 300; i++) {
            float a = (float)i * 2 * PI / 300;
            dot((int)(s.cx + cosf(a) * R * 2.2f), (int)(s.cy + sinf(a) * R * 1.8f), mul(rgb(1, .85f, .6f), clampf(1.1f - e * .45f, 0, 1)));
        }
    float back = clampf((e - 5.4f) / 2.4f, 0, 1), solid = smooth(7.4f, 8.6f, e);
    if (solid > 0) {
        goal.mode = C_FLOW; goal.phase = e * .4f; goal.alpha = solid; goal.glow = .5f + .8f * (1 - smooth(8, 9.5f, e));
        draw_sym(&goal);
    }
    for (int i = 0; i < COUNT(p); i++) {
        if (e < 5.4f + hash2(i, 7) * .5f) {
            p[i].vy += (float)DH * .9f * dt; p[i].vx -= p[i].vx * .7f * dt;
            p[i].x += p[i].vx * dt; p[i].y += p[i].vy * dt;
            if (p[i].y > p[i].floor && p[i].vy > 0) { p[i].y = p[i].floor; p[i].vy *= -.3f; p[i].vx *= .5f; if (fabsf(p[i].vy) < 9) p[i].vy = 0; }
            if (p[i].x < 1 || p[i].x > (float)DW - 1) { p[i].x = clampf(p[i].x, 1, (float)DW - 1); p[i].vx *= -.6f; }
        } else {
            float k = 1 - expf(-dt * (1 + back * back * 14)), dx = p[i].hx - p[i].x, dy = p[i].hy - p[i].y;
            p[i].x += (dx - dy * .9f * (1 - back)) * k; p[i].y += (dy + dx * .9f * (1 - back)) * k;
        }
        if (solid < 1) dot((int)p[i].x, (int)p[i].y, mix(stage_col(p[i].st), WHITE, clampf(.9f - e * .5f, 0, 1)));
    }
    float flash = expf(-e * 2.6f);               /* one flash. no strobe. */
    if (flash > .02f) for (int i = 0; i < W * H * 2; i++) px[i] = mix(px[i], WHITE, flash);
    if (e > 2) typed(1, caption("the passion for destruction is a creative passion, too"), e - 2, rgb(.95f, .9f, .82f));
}

/* -k: the whole argument in one collision, and then everybody else shows up. */
static void fx_kropotkin(float t, float dt) {
    static int met;
    if (t == 0) met = 0;
    Sym s = free_sym();
    s.out = 0;
    s.u = maxf(.8f, minf(fit_unit(0) * .84f, (float)(DW - 6) / 34));
    float gap = R0 * s.u + sym_thick(&s) * .5f, k = clampf(t / 1.7f, 0, 1), away = (1 - k * k) * ((float)DW / 2 + gap);
    if (t > 1.7f) away = fabsf(sinf((t - 1.7f) * 7)) * expf(-(t - 1.7f) * 2.4f) * s.u * 5;
    float cx = (float)DW / 2, cy = minf((float)(DH - 8) / 2, s.u * 8.6f + 5);
    s.mode = C_FLOW; s.cy = cy;
    for (int i = 0; i < 2; i++) {
        s.cx = cx + (i ? 1.f : -1.f) * (gap + away);
        s.rot = (i ? 1.f : -1.f) * away * .012f;
        s.phase = t * .35f + (float)i * .5f; s.glow = .5f + .6f * expf(-fabsf(t - 1.8f) * 3);
        draw_sym(&s);
    }
    if (!met && t >= 1.7f) { met = 1; burst(cx, cy, 90, s.u * 13 + 20, WHITE); }
    float su = maxf(.9f, s.u * .26f);            /* the crowd */
    int n = (int)((float)DW / (su * 19));
    for (int i = 0; i < n && t > 3.6f; i++) {
        float a = clampf((t - 3.6f - (float)(i / 2) * .5f) / 1.1f, 0, 1), home = ((float)i + .5f) * (float)DW / (float)n;
        if (a <= 0) continue;
        int left = home < cx;
        Sym c = free_sym();
        c.out = 0; c.u = su; c.glow = .3f; c.thick = 1.42f; c.mode = C_SOLID; c.col = grad((float)i * .23f);
        c.cx = home + (left ? -1.f : 1.f) * (1 - smooth(0, 1, a)) * (float)DW * .6f;
        c.cy = (float)(DH - 9) - su * 8.5f - fabsf(sinf(t * 4.2f + (float)i * 1.3f)) * su * 4.5f;
        c.rot = sinf(t * 2.1f + (float)i) * .16f;
        draw_sym(&c);
    }
    (void)dt;
    typed(H - 1, caption("mutual aid: a factor of evolution"), t - 2, grad(.45f));
}

/* -n: the old DOOM fire trick. */
static float heat[MAXW * MAXH * 2];
static void fx_nogods(float t, float dt) {
    static float acc;
    int h = H * 2;
    if (t == 0) { memset(heat, 0, sizeof heat); acc = 0; }
    float fuel = 1 - smooth(8.2f, 9.4f, t), cool = (2.6f - 2.1f * smooth(.5f, 6.5f, t) + 2 * (1 - fuel)) / (float)h;
    Sym s = main_sym();
    for (acc += dt; acc > 0; acc -= 1.f / 40) {
        for (int x = 0; x < W; x++) heat[(h - 1) * W + x] = (.6f + .4f * noise2((float)x * .13f, t * 1.7f)) * fuel;
        for (int i = 0; i < W * 2 / 3 && t > 1.2f; i++) {            /* the symbol catches */
            float x, y;
            point_on(&s, &x, &y);
            int cx = (int)(x / 2), cy = (int)(y / 2);
            if (cx >= 0 && cx < W && cy >= 0 && cy < h) heat[cy * W + cx] = maxf(heat[cy * W + cx], (.5f + rnd() * .35f) * fuel);
        }
        for (int y = 0; y < h - 1; y++)
            for (int x = 0; x < W; x++) {
                float k = rnd();                 /* mostly straight up, a little sideways */
                int from = maxi(0, mini(W - 1, x + (k < .22f ? -1 : k > .78f ? 1 : 0)));
                heat[y * W + x] = maxf(0, heat[(y + 1) * W + from] - rnd() * 2 * cool);
            }
    }
    for (int i = 0; i < W * h; i++) {
        int x = i % W, y = i / W;                /* soften, or it looks like static */
        float v = heat[i] * .28f + (heat[x ? i - 1 : i] + heat[x < W - 1 ? i + 1 : i]) * .16f
                + (heat[y ? i - W : i] + heat[y < h - 1 ? i + W : i]) * .20f;
        Col c;
        if (O.theme == 0) c = rgb(clampf(v * 2.6f, 0, 1), clampf(v * 2.4f - .75f, 0, 1), clampf(v * 3 - 2.1f, 0, 1));
        else c = v < .4f ? mul(TC(1), v / .4f) : v < .75f ? mix(TC(1), TC(0), (v - .4f) / .35f) : mix(TC(0), WHITE, (v - .75f) / .25f);
        px[i] = mul(c, smooth(.04f, .2f, v));
    }
    float ash = smooth(8.5f, 11, t), pulse = .75f + .25f * sinf(t * 3);
    s.mode = C_SOLID; s.glow = ash * .5f * pulse;
    s.col = mix(rgb(1, .95f, .78f), mul(rgb(1, .28f, .08f), pulse), ash);
    draw_sym(&s);
    if (O.sparks && fuel > .1f && rnd() < dt * 20)
        spawn(rnd() * (float)DW, (float)DH - 4, rnds() * 14, -30 - rnd() * 50, 1 + rnd(), -8, rgb(1, .7f, .25f));
    if (O.sparks && t > 9 && rnd() < dt * 26) spawn(rnd() * (float)DW, -2, rnds() * 5, 9 + rnd() * 8, 6, 0, mul(WHITE, .5f))->drag = 0;
    plate(H - 2, caption("NO GODS, NO MASTERS"));
    typed(H - 2, caption("NO GODS, NO MASTERS"), t - .4f, mix(WHITE, rgb(1, .5f, .25f), ash));
}

/* He was prolific. */
static void fx_malatesta(float t, float dt) {
    static struct { float x, y, u, rot, born; int out, hue; } m[27];
    static int n;
    static float next;
    (void)dt;
    if (t == 0) { n = 0; next = 0; }
    while (t >= next) {
        int i = n % COUNT(m), k = n % 3;
        float u = n < 3 ? minf(fit_unit(0), (float)DW / 54) : fit_unit(0) * (.28f + .42f * rnd());
        m[i].u = maxf(.8f, u);
        m[i].x = n < 3 ? (float)DW * (.5f + ((float)k - 1) * .32f) : (float)DW * (.06f + .88f * rnd());
        m[i].y = n < 3 ? (float)(DH - 8) / 2 : (float)DH * (.08f + .8f * rnd());
        m[i].rot = n < 3 ? 0 : rnds() * .5f; m[i].out = n >= 3 && rndi(2); m[i].hue = n; m[i].born = t;
        burst(m[i].x, m[i].y, 14, 30, grad((float)n * .27f));
        n++;
        next = t + (n % 3 ? .42f : 1.7f);
    }
    for (int i = maxi(0, n - COUNT(m)); i < n; i++) {
        int j = i % COUNT(m);
        Sym s = free_sym();
        s.cx = m[j].x; s.cy = m[j].y; s.u = m[j].u; s.rot = m[j].rot; s.out = m[j].out;
        s.prog = 5 * clampf((t - m[j].born) / .4f, 0, 1);
        s.mode = C_SOLID; s.col = grad((float)m[j].hue * .27f);
        s.alpha = clampf(1 - (float)(n - i - 3) / (float)COUNT(m), .15f, 1); s.glow = s.alpha > .8f ? .5f : 0;
        draw_sym(&s);
    }
    char b[64];
    snprintf(b, sizeof b, "%d and counting", n);
    typed(H - 2, caption(n < 4 ? "once, twice, three times" : b), n < 4 ? t : 99, WHITE);
}

/* May 4, 1886. Candles. */
static void fx_haymarket(float t, float dt) {
    static const char *const L[] = {
        "Haymarket Square, Chicago. May 4, 1886.", "They were asking for an eight-hour day.", "Eight hours for work.", "Eight hours for rest.",
        "Eight hours for what we will.", "If you got off work today, somebody fought for that.",
    };
    (void)dt;
    int n = maxi(1, W / 9), base = H * 2 - 7;
    float warm = 0;
    for (int i = 0; i < n; i++) {
        float lit = smooth(0, 1, t * 2.2f - (float)((i * 7) % n) * 3.2f / (float)n), cx = ((float)i + .5f) * (float)W / (float)n + (hash2(i, 4) - .5f) * 3;
        int tall = 4 + (int)(hash2(i, 5) * (float)H * .22f), top = base - tall;
        float fl = lit * (.82f + .18f * noise2(t * 5, (float)i * 13)), sway = (noise2(t * 1.8f, (float)i * 7) - .5f) * 1.6f;
        for (int y = top; y <= base; y++)
            for (int x = 0; x < 3; x++)
                paint((int)cx - 1 + x, y, mul(mix(rgb(.86f, .80f, .66f), rgb(1, .62f, .25f), fl * clampf(1 - (float)(y - top) / 5, 0, 1)), (x == 1 ? .75f : .55f) * (.35f + .5f * fl)), 1);
        if (fl <= 0) continue;
        warm += fl / (float)n;
        for (int y = -13; y <= 9; y++)
            for (int x = -13; x <= 13; x++) {
                float d = hypotf((float)x, (float)y * .9f) / 13;
                if (d < 1) light((int)cx + x, top - 3 + y, mul(rgb(1, .52f, .16f), (1 - d) * (1 - d) * .30f * fl));
            }
        for (int y = 0; y < 5; y++) {            /* the flame */
            float w = y == 0 ? .3f : y < 3 ? .9f : .5f;
            for (int x = -1; x <= 1; x++)
                if (fabsf((float)x) <= w) paint((int)(cx + sway * (float)(4 - y) / 4) + x, top - 5 + y, mix(rgb(1, .55f, .12f), rgb(1, .96f, .75f), (float)y / 4), fl);
        }
    }
    Sym s = free_sym();
    s.cy = (float)DH * .40f; s.u = maxf(.8f, minf(fit_unit(s.out) * .8f, (float)DH * .36f / extent(s.out)));
    s.mode = C_SOLID; s.col = mul(mix(rgb(1, .72f, .42f), TC(0), O.theme ? .7f : 0), .25f + .6f * warm); s.glow = .25f * warm;
    draw_sym(&s);
    int i = (int)(t / 5) % COUNT(L);
    float k = fmodf(t, 5);
    typed(H - 1, caption(L[i]), O.tag[0] ? t : k, mul(rgb(1, .86f, .66f), clampf((5 - k) * 1.5f, .1f, .95f)));
}

/* Nobody is in charge. Watch. */
static void fx_swarm(float t, float dt) {
    static struct { float x, y, vx, vy, st; int s; } b[420];
    int n = mini(COUNT(b), maxi(60, W * H / 7));
    Sym s = main_sym();
    if (t == 0)
        for (int i = 0; i < COUNT(b); i++) {
            int k = i % 87;
            b[i].x = rnd() * (float)DW; b[i].y = rnd() * (float)DH; b[i].vx = rnds() * 30; b[i].vy = rnds() * 30;
            b[i].s = k < 25 ? 0 : k < 50 ? 1 : k < 65 ? 2 : k < 80 ? 3 : 4; b[i].st = rnd();
        }
    float c = fmodf(t + 9, 14), pull = smooth(6, 9, c) * (1 - smooth(13, 13.6f, c));
    for (int i = 0; i < n; i++) {
        float ax = 0, ay = 0, mx = 0, my = 0, sx = 0, sy = 0, m = 0, tx, ty;
        for (int j = 0; j < n; j++) {            /* everyone minds three neighborly rules, and that is all */
            float dx = b[j].x - b[i].x, dy = b[j].y - b[i].y, d = dx * dx + dy * dy;
            if (j == i || d > 260) continue;
            ax += b[j].vx; ay += b[j].vy; mx += dx; my += dy; m++;
            if (d < 26) { sx -= dx; sy -= dy; }
        }
        float free_ = 1 - pull;
        if (m > 0) {
            b[i].vx += free_ * dt * ((ax / m - b[i].vx) * 2.2f + mx / m * 1.6f + sx * 9);
            b[i].vy += free_ * dt * ((ay / m - b[i].vy) * 2.2f + my / m * 1.6f + sy * 9);
        }
        b[i].vx += free_ * dt * (((float)DW / 2 - b[i].x) * .35f + sinf(t * .9f + b[i].y * .05f) * 26);
        b[i].vy += free_ * dt * (((float)DH * .45f - b[i].y) * .6f + cosf(t * 1.1f + b[i].x * .04f) * 22);
        sym_dot(&s, b[i].s, b[i].st, &tx, &ty);
        b[i].st = fract(b[i].st + dt * .05f * pull);
        b[i].vx += pull * dt * ((tx - b[i].x) * 34 - b[i].vx * 9); b[i].vy += pull * dt * ((ty - b[i].y) * 34 - b[i].vy * 9);
        float v = hypotf(b[i].vx, b[i].vy), top = 42 + 160 * pull;
        if (v > top) { b[i].vx *= top / v; b[i].vy *= top / v; v = top; }
        if (v < 16 && pull < .1f) { b[i].vx *= 1.1f; b[i].vy *= 1.1f; }
        b[i].x += b[i].vx * dt; b[i].y += b[i].vy * dt;
        Col k = mix(grad(atan2f(b[i].vy, b[i].vx) / (2 * PI) + .5f), stage_col(b[i].s), pull);
        float l = maxf(v, 1);
        for (int j = 0; j < 4; j++) dot((int)(b[i].x - b[i].vx / l * (float)j * free_), (int)(b[i].y - b[i].vy / l * (float)j * free_), mul(k, 1 - (float)j * .2f));
        light((int)(b[i].x / 2), (int)(b[i].y / 2), mul(k, .10f + .12f * pull));
    }
    if (pull > .9f) { s.glow = .3f; s.alpha = .55f; s.thick = 1.42f; s.style = STYLE_NEON; draw_sym(&s); }
    typed(H - 2, caption(c < 8 ? "nobody is in charge" : "it works out anyway"), c < 8 ? 99 : (c - 8), grad(.45f));
}

/* A rag and a broom handle. */
static void fx_flag(float t, float dt) {
    (void)dt;
    float x0 = (float)W * .17f, fw = (float)W * .70f, y0 = (float)H * .22f, fh = (float)H * 1.42f, su = fh / 21;
    int split = O.theme > 2, plain = O.colors < 256;
    Sym s = free_sym();
    for (int x = (int)x0; x < W; x++) {
        float f = ((float)x - x0) / fw;
        if (f < 0 || f > 1.03f) continue;
        float loose = minf(1, f * 1.6f), a = f * 8 - t * 4.6f, b = f * 13 - t * 6.1f + 2;
        float lift = (sinf(a) * .075f + sinf(b) * .025f) * loose * fh + f * f * fh * .05f, sh = .74f + (cosf(a) * .34f + cosf(b) * .16f) * loose;
        for (int y = 0; y < H * 2; y++) {
            float v = ((float)y - y0 - lift) / fh, rag = 1 - .06f * noise2(v * 9, 4) - .10f * smooth(.55f, .8f, noise2(v * 23, 8));
            if (v < 0 || v > 1 - .05f * smooth(.6f, .9f, noise2(f * 26, 5)) || f > rag) continue;
            Col c = split && v < 1 - f ? mul(TC(0), .82f) : rgb(.15f, .145f, .17f);
            int st = 0;
            float q = 0, d = sym_sdf(s.out, 5, (f - .5f) * fw / su, (v - .5f) * fh / su, &st, &q);
            float ink_ = clampf((.62f - d) * su * .7f + .5f, 0, 1);
            c = mix(c, O.theme == 0 || split ? rgb(.95f, .93f, .88f) : shade_at(&s, st, q), ink_);
            c = mul(c, sh * (.9f + .14f * hash2((int)(f * 300), (int)(v * 200))));
            if (plain) { if (ink_ > .5f) light(x, y, WHITE); else if (hash2(x, y) < .12f) light(x, y, rgb(.2f, .2f, .2f)); }
            else { c = add(c, mul(rgb(.05f, .05f, .065f), maxf(0, sh - .7f) * 3)); paint(x, y, c, 1); }
        }
    }
    Col wood = rgb(.62f, .43f, .24f), straw = rgb(.82f, .66f, .32f);
    float px0 = x0 * 2 - 2;
    line(px0, y0 * 2 - 7, px0, (float)DH, 2.6f, 0, wood);
    for (int i = -3; i <= 3; i++) line(px0 + (float)i * .8f, y0 * 2 - 3, px0 + (float)i * 2, y0 * 2 - 11, 1.42f, 0, mul(straw, .8f + .2f * hash2(i + 9, 1)));
    typed(H - 1, caption("a rag and a broom handle. Paris, March 9, 1883."), t, rgb(.85f, .82f, .76f));
}

/* Three chords. Side A only. */
static void fx_vinyl(float t, float dt) {
    (void)dt;
    float R = minf((float)H * .96f, (float)W * .40f), cx = (float)W * .46f, cy = (float)H, turn = t * 2.1f, lr = R * .40f;
    int low = O.colors < 256;
    Sym s = free_sym();
    s.cx = cx * 2 + 1; s.cy = cy * 2 + 1; s.u = lr * 2 / 10.4f; s.rot = turn; s.out = 0; s.thick = s.u * 1.35f;
    for (int y = 0; y < H * 2; y++)
        for (int x = 0; x < W; x++) {
            float dx = (float)x - cx, dy = (float)y - cy, r = hypotf(dx, dy);
            if (r > R) continue;
            if (r < lr) {
                Col c = mul(TC(O.theme ? 0 : 4), .92f + .1f * hash2(x, y));
                if (r > lr - .9f) c = mul(c, .6f);
                float d = px_sdf(&s, x, y);
                c = mix(c, rgb(.05f, .04f, .05f), clampf(.5f - d * s.u * .5f, 0, 1));
                if (r < maxf(.9f, R * .025f)) c = rgb(.8f, .8f, .82f);
                if (low) { if (d < 0) light(x, y, WHITE); } else paint(x, y, c, 1);
                continue;
            }
            float a = atan2f(dy, dx), g = noise2(r * 1.7f, 2), sheen = powf(fabsf(cosf(a - .7f)), 14) + .6f * powf(fabsf(cosf(a - 2.2f)), 22);
            float gap = noise2(r * .6f, 31) > .86f ? .6f : 1;                    /* between songs */
            float dust = hash2((int)((a + 7 - turn) * 26), (int)(r * .8f)) > .994f ? .3f : 0;
            Col c = add(rgb(.045f, .045f, .055f), mul(mix(WHITE, grad(r / R), .35f), sheen * (.16f + .3f * g) * gap + .03f * g + dust));
            if (r > R - 1) c = mul(rgb(.2f, .2f, .22f), 1);
            if (low) { if (r > R - 1.2f || sheen * g > .35f) light(x, y, rgb(.5f, .5f, .5f)); } else paint(x, y, c, 1);
        }
    float bx = minf((float)DW - 6, (cx + R * 1.18f) * 2), by = (float)DH * .10f;  /* tonearm, creeping inward */
    float in = R * (.93f - .42f * fract(t / 60)) * 2, ha = .55f, hx = cx * 2 + cosf(ha) * in, hy = cy * 2 + sinf(ha) * in * 1.f + sinf(turn) * .8f;
    Col steel = rgb(.80f, .82f, .86f);
    line(bx, by, bx - 2, hy - (float)DH * .16f, 2.2f, 0, steel);
    line(bx - 2, hy - (float)DH * .16f, hx, hy, 2.0f, 0, steel);
    line(hx, hy, hx - 4, hy + 3, 3.4f, 0, rgb(.9f, .2f, .2f));
    for (int i = 0; i < 16; i++) { float a = (float)i * PI / 8; line(bx, by, bx + cosf(a) * 4, by + sinf(a) * 4, 1.6f, 0, mul(steel, .75f)); }
    text(2, 1, "SIDE A", WHITE);
    text(2, 2, "33 1/3", mul(WHITE, .6f));
    if (t > 2) typed(H - 1, caption("there is no side B"), t - 2, WHITE);
}

/* A copy of a copy of a copy. */
static void fx_zine(float t, float dt) {
    static const char *const LEFT[] = { "HOW TO START A BAND", "", "1. find three friends", "2. lower your standards", "3. play louder", "4. there is no 4" };
    static const char *const RIGHT[] = { "WANTED: DRUMMER", "", "must own drums", "or a van", "or a couch" };
    (void)dt;
    const float each = 3.6f;
    float k = fmodf(t, each) / each, bar = (k * 1.5f - .1f) * (float)H * 2;
    int gen = 1 + (int)(t / each) % 9, dark = O.colors < 256;
    px_is_backdrop = 1;
    Col black = dark ? WHITE : rgb(.07f, .07f, .09f);
    Sym s = main_sym();
    for (int y = 0; y < H * 2; y++) {
        int g = (float)y < bar ? gen : gen - 1;
        float dirt = (float)g * .012f;
        for (int x = 0; x < W; x++) {
            float v = .90f + .05f * hash2(x, y) - .10f * smooth(.5f, .9f, noise2((float)x * .07f, (float)y * .07f + (float)g * 5)) * (float)g * .16f;
            float edge = minf(minf((float)x, (float)(W - 1 - x)), minf((float)y, (float)(H * 2 - 1 - y)));
            if (edge < noise2((float)(x + y) * .3f, (float)g * 3) * (float)g * .5f) v = .16f;
            if (hash2(x + g * 71, y + g * 13) < dirt) v *= .55f;
            float d = fabsf((float)y - bar);
            Col c = rgb(v, v, v * .97f);
            if (d < 5) c = add(c, mul(rgb(.35f, 1, .72f), (1 - d / 5) * .6f));
            px[y * W + x] = c;
        }
    }
    for (int y = 0; y < DH; y++) {
        int g = (float)y / 2 < bar ? gen : gen - 1;
        if (g < 1) g = 9;
        float rough = (float)g * .17f, sx = (hash2(g, 1) - .5f) * (float)g * 1.1f, rot = (hash2(g, 2) - .5f) * .035f * (float)g, c = cosf(rot), n = sinf(rot);
        for (int x = 0; x < DW; x++) {
            float X = ((float)x + .5f - s.cx - sx) / s.u, Y = ((float)y + .5f - s.cy) / s.u, q = 0, X1 = X * c + Y * n, Y1 = Y * c - X * n;
            int st = 0;
            float d = sym_sdf(s.out, 5, X1, Y1, &st, &q) + (noise2((float)x * .28f, (float)y * .28f + (float)g * 7) - .5f) * rough;
            int on = d < .78f;
            if (!on && hypotf(X1, Y1) < 7.6f) {  /* halftone */
                float hx = fract((float)(x + y) / 6) - .5f, hy = fract((float)(x - y + 999) / 6) - .5f;
                on = hypotf(hx, hy) < .16f + .20f * clampf((Y1 + 8) / 16, 0, 1);
            }
            if (on || hash2(x + g * 31, y) < .0007f * (float)(g * g)) dot(x, y, black);
        }
    }
    int side = (W - (int)(s.u * extent(s.out))) / 2;
    if (side > 27) {
        for (int i = 0; i < COUNT(LEFT); i++) text(4, H / 4 + i, LEFT[i], black);
        for (int i = 0; i < COUNT(RIGHT); i++) text(W - 20, H / 2 + i, RIGHT[i], black);
    }
    char b[64];
    snprintf(b, sizeof b, "copy no. %d", gen);
    text(W - 14, 1, b, black);
    typed(H - 2, caption(gen < 4 ? "free, or trade" : gen < 7 ? "a copy of a copy of a copy" : "still readable. ship it."), 99, black);
}

/* One little person, h dots tall, feet at x,y. */
static void person(float x, float y, float h, float ph, float lean, Col c) {
    if (O.style == STYLE_CLASSIC || !O.utf8) {
        int cx = (int)(x / 2), cy = (int)(y / 4);
        text(cx - 1, cy - 2, sinf(ph) > 0 ? "\\o/" : "|o/", c); put(cx, cy - 1, '|', c); text(cx - 1, cy, sinf(ph) > 0 ? "/ \\" : "| >", c);
        return;
    }
    float hx = x + lean * h * .5f, hip = y - h * .42f, neck = y - h * .74f, sw = sinf(ph) * h * .22f, up = sinf(ph * .5f + 1) * h * .08f;
    line(x + sw, y, x, hip, 1.42f, 0, c); line(x - sw, y - fabsf(cosf(ph)) * h * .1f, x, hip, 1.42f, 0, c);
    line(x, hip, hx, neck, 1.7f, 0, c);
    line(hx, neck + 1, hx - h * .24f, neck - h * .24f + up, 1.42f, 0, c); line(hx, neck + 1, hx + h * .24f, neck - h * .24f - up, 1.42f, 0, c);
    line(hx, neck - h * .13f, hx, neck - h * .14f, maxf(2.2f, h * .2f), 0, mix(c, WHITE, .35f));
}
/* The circle was always a circle pit. */
static void fx_pit(float t, float dt) {
    (void)dt;
    Sym s = main_sym();
    if (s.style == STYLE_CLASSIC) s.style = STYLE_NEON;
    float u = s.u * .86f, h = maxf(8, u * 3), go = smooth(1.5f, 2.6f, t), beat = fabsf(sinf(t * 9.4f));
    int n = (int)clampf(2 * PI * R0 * u / (h * .62f), 8, 40);
    s.u = u; s.mode = C_FLOW; s.phase = t * .7f; s.glow = .4f + .35f * beat * go; s.thick = maxf(1.8f, u * .55f);
    s.cy += h * .2f;
    for (int pass = 0; pass < 2; pass++) {       /* far side, the A, near side */
        for (int i = 0; i < n; i++) {
            float a = ((float)i + noise2(t * .8f, (float)i * 5) * .9f) * 2 * PI / (float)n + maxf(0, t - 1.6f) * 1.05f;
            float r = R0 * u + (noise2(t * 1.3f, (float)i * 9 + 50) - .5f) * u * 2.2f;
            if ((sinf(a) > 0) != pass) continue;
            float hop = fabsf(sinf(t * 9.4f + (float)i * 1.7f)) * h * .16f * go;
            person(s.cx + cosf(a) * r, s.cy + sinf(a) * r + h * .45f - hop, h * (.92f + .16f * hash2(i, 3)), t * 13 * go + (float)i, -sinf(a) * .35f * go, grad((float)i * .13f));
        }
        if (!pass) {                             /* just the A: the circle is busy running */
            const Legs *l = &LEGS[s.out];
            float P[4][2] = { { -l->fx, l->fy }, { l->px, l->py }, { l->fx, l->fy }, { 0, 0 } }, ax, ay, bx, by;
            for (int st = 2; st < 5; st++) {
                SymArg g = { &s, st, 0, 1 };
                float x0 = st == 4 ? -l->bx : P[st - 2][0], y0 = st == 4 ? l->by0 : P[st - 2][1], x1 = st == 4 ? l->bx : P[st - 1][0], y1 = st == 4 ? l->by1 : P[st - 1][1];
                project(&s, x0 * .8f, y0 * .8f, &ax, &ay); project(&s, x1 * .8f, y1 * .8f, &bx, &by);
                stroke(ax, ay, bx, by, s.thick, s.glow, 1, STYLE_NEON, shade_sym, &g);
            }
        }
    }
    float d = fmodf(t, 5.5f) - 3, top = s.cy + LEGS[s.out].py * u * .8f;          /* stage dive */
    if (t > 5) {
        float dir = (int)(t / 5.5f) & 1 ? 1.f : -1.f;
        if (d < 0) person(s.cx, top, h, d > -.4f ? t * 20 : 0, 0, WHITE);
        else if (d < 1.4f) {
            float x = s.cx + dir * d * u * 7.5f, y = top - h * .5f - sinf(minf(1, d) * PI) * h + d * d * u * 6, a = dir * d * 2.4f;
            line(x - sinf(a) * h * .4f, y + cosf(a) * h * .4f, x + sinf(a) * h * .3f, y - cosf(a) * h * .3f, 2.2f, .3f, WHITE);
            line(x + sinf(a - .5f) * h * .5f, y - cosf(a - .5f) * h * .5f, x + sinf(a + .5f) * h * .5f, y - cosf(a + .5f) * h * .5f, 1.42f, 0, WHITE);
        }
    }
    static const char *const COUNTIN[] = { "ONE", "TWO", "THREE", "FOUR" };
    if (t < 1.6f) text_mid(H - 2, COUNTIN[mini(3, (int)(t / .4f))], WHITE);
    else typed(H - 2, caption("if someone falls down, pick them up"), t - 3, grad(.45f));
}

/* The strings are the legs. */
static void fx_feedback(float t, float dt) {
    static const char *const CH[] = { "E", "A", "E", "B" };
    (void)dt;
    const float bar = 1.15f;
    int i = (int)(t / bar);
    float k = t - (float)i * bar, amp = expf(-k * 1.9f), hold = i % 8 == 7 ? 1 : amp;
    for (int l = 0; l < 3; l++) {
        float py_ = 0;
        for (int x = 0; x < DW; x += 2) {
            float f = (float)x / (float)DW, y = (float)DH * (.24f + .26f * (float)l) + sinf(PI * f) * hold * (float)DH * .10f
                * (sinf(f * (float)(19 + 8 * l + 5 * (i % 4)) + t * 17) + .5f * sinf(f * 71 - t * 29) + rnds() * .35f);
            if (x) line((float)x - 2, py_, (float)x, y, 1.42f, 0, mul(grad((float)l * .3f + .1f), .28f + .2f * hold));
            py_ = y;
        }
    }
    Sym s = free_sym();
    s.mode = C_FLOW; s.phase = t * .5f; s.glow = .5f + hold * .7f;
    s.wob = .05f + hold * .95f; s.wobt = t; s.wobk = (float)(3 + 2 * (i % 4));
    draw_sym(&s);
    if (hold > .75f && O.sparks) for (int j = 0; j < 3; j++) { float x, y; point_on(&s, &x, &y); spawn(x, y, rnds() * 40, rnds() * 40, .3f, 0, WHITE); }
    text(2, 1, CH[i % 4], mix(grad(.2f), WHITE, hold));
    text(4, 1, k < .25f ? "(loud)" : "", mul(WHITE, .6f));
    typed(H - 2, caption(i < 4 ? "that is all of the chords" : i % 8 == 7 ? "(feedback)" : "now start a band"), t - 1, grad(.45f));
}

/* One inch. Goes on the jacket. */
static void fx_button(float t, float dt) {
    (void)dt;
    float R = minf((float)(H * 2 - 6) * .5f, (float)W * .45f) * .94f, cx = (float)W / 2, cy = (float)(H * 2 - 4) / 2;
    float yaw = t * 1.25f - .42f * sinf(t * 2.5f), c = cosf(yaw), n = sinf(yaw), tilt = sinf(t * .8f) * .10f;
    int front = c >= 0, low = O.colors < 256;
    float w = maxf(.05f, fabsf(c)), u = R / (O.out ? 13.4f : 10.2f), rim = n * R * .10f;
    starfield(t, .4f);
    for (int y = 0; y < H * 2; y++)
        for (int x = 0; x < W; x++) {
            float dx = (float)x + .5f - cx, dy = (float)y + .5f - cy, rx = dx * cosf(tilt) + dy * sinf(tilt), ry = dy * cosf(tilt) - dx * sinf(tilt);
            float X = rx / w, r = hypotf(X, ry), Xe = (rx + rim) / w;
            Col k;
            if (r <= R) {
                if (y & 1) dots[y / 2 * W + x] = 0;
                float nx = X / R, ny = ry / R, dome = sqrtf(maxf(0, 1 - (nx * nx + ny * ny) * .55f));
                float lit = clampf(.35f + .75f * (dome * fabsf(c) * .8f - ny * .35f + nx * n * .5f - .1f), .1f, 1.2f);
                float gl = powf(clampf(1 - hypotf(nx - .45f * n - .05f, ny + .38f) * 1.5f, 0, 1), 2.5f);
                if (front) {
                    int st = 0;
                    float q = 0, d = sym_sdf(O.out, 5, X / u, ry / u, &st, &q), a = clampf((.95f - d) * u * .8f + .5f, 0, 1);
                    Col bg = O.theme ? TC(1) : rgb(.80f, .06f, .09f), fg = luma(bg) > .55f ? rgb(.05f, .05f, .06f) : rgb(.97f, .95f, .9f);
                    if (O.theme == 2 || O.theme == N_THEMES - 1) { bg = rgb(.07f, .07f, .08f); fg = WHITE; }
                    k = mix(bg, fg, a);
                    if (r > R * .95f) k = mul(k, .6f);
                    if (low) { if (a > .5f || r > R * .95f) light(x, y, mul(WHITE, a > .5f ? 1 : .5f)); continue; }
                } else {                         /* the back: tin, and a pin */
                    k = mul(rgb(.62f, .64f, .68f), .7f + .25f * noise2(ry * .8f, 3) - .2f * smooth(.75f, .95f, r / R));
                    if (low) { if (r > R * .93f) light(x, y, mul(WHITE, .6f)); continue; }
                }
                k = add(mul(k, lit), mul(WHITE, gl * .55f));
                paint(x, y, k, 1);
            } else if (hypotf(Xe, ry) <= R && !low) paint(x, y, mul(rgb(.45f, .46f, .5f), .6f + .4f * fabsf(ry / R)), 1);
        }
    if (!front) {
        float p[6][2] = { { -.62f, .10f }, { .55f, .10f }, { .66f, .02f }, { .62f, -.12f }, { -.50f, -.14f }, { -.64f, -.05f } };
        for (int i = 0; i < 6; i++) {
            const float *a = p[i], *b = p[(i + 1) % 6];
            line((cx + a[0] * R * w) * 2, (cy + a[1] * R) * 2, (cx + b[0] * R * w) * 2, (cy + b[1] * R) * 2, 1.8f, 0, i == 0 ? rgb(.98f, .98f, 1) : rgb(.88f, .75f, .42f));
        }
    }
    typed(H - 1, caption("$1 at the merch table. or just take one."), t - 1, grad(.45f));
}

/* There is an A in the O in the A in the O. Complex numbers, because it also turns. */
static void fx_recursion(float t, float dt) {
    (void)dt;
    const float k = .225f, turn = .7f, off = -1.0f;  /* the next one sits above the crossbar */
    float kr = k * cosf(turn), ki = k * sinf(turn), dr = 1 - kr, di = -ki, dd = dr * dr + di * di;
    float fx = off * di / dd, fy = off * dr / dd;     /* the fixed point: (0 + i*off) / (1 - k e^(i turn)) */
    float z = t * .24f, zf = fract(z), base = fit_unit(0);
    int deep = (int)floorf(z);
    for (int l = -1; l <= 3; l++) {
        float e = (float)l - zf, sc = powf(k, e), a = turn * (e + z), c = cosf(a) * sc, n = sinf(a) * sc;
        Sym s = free_sym();
        s.out = 0; s.u = base * sc; s.rot = a;
        if (s.u * 8 < 1.6f || s.u * 1.2f > (float)(DW + DH)) continue;
        s.cx = (float)DW / 2 - (fx * c - fy * n) * base; s.cy = (float)(DH - 8) / 2 - (fx * n + fy * c) * base;
        s.thick = clampf(s.u * .30f, 1.42f, 14); s.glow = s.u > base * 3 ? 0 : .5f;
        s.alpha = clampf((float)DH * 1.3f / (s.u * 3.4f), .10f, 1);
        s.mode = C_SOLID; s.col = grad((float)(l + deep + 5) * .4f);
        draw_sym(&s);
    }
    typed(H - 2, caption("no top, no bottom"), t - 1, grad(.45f));
}

/* We interrupt this program. */
static void fx_broadcast(float t, float dt) {
    static const uint32_t BARS[7] = { 0xc0c0c0, 0xc0c000, 0x00c0c0, 0x00c000, 0xc000c0, 0xc00000, 0x0000c0 };
    (void)dt;
    float c = fmodf(t, 16), take = smooth(2.2f, 4, c) * (1 - smooth(13.8f, 14.4f, c));
    float fight = clampf(1 - fabsf(c - 3.2f) / 1.2f, 0, 1) + clampf(1 - fabsf(c - 14) / .7f, 0, 1), roll = fract(t * .11f) * (float)(H + 12) - 6;
    px_is_backdrop = 1;
    for (int y = 0; y < H * 2; y++) {
        int theirs = hash2((int)(c * 11), y / 3) > take;
        for (int x = 0; x < W; x++) {
            float n = hash2(x + rndi(4096), y);
            int b = x * 7 / W;
            Col bar = (float)y < (float)H * 1.34f ? hex(BARS[b]) : (float)y < (float)H * 1.5f ? (b & 1 ? rgb(.06f, .06f, .06f) : hex(BARS[6 - b])) : x * 5 / W == 1 ? rgb(.92f, .92f, .92f) : rgb(.05f, .06f, .1f);
            Col k = theirs ? mul(bar, .82f + .1f * n) : mul(rgb(.10f, .10f, .13f), (y & 1 ? .7f : 1) * (.6f + .8f * n));
            float d = fabsf((float)y / 2 - roll);
            if (d < 2.4f && n > .5f) k = mix(k, WHITE, n * .4f * (1 - d / 2.4f));
            if (fight > 0 && n > 1.25f - fight * .6f) k = mul(WHITE, n * .8f);
            px[y * W + x] = k;
        }
    }
    if (take > .3f) {
        ink_additive = 1;
        Sym s = free_sym();
        float off = 1.2f + fight * 9 + (noise2(t * 3, 5) > .75f ? 4 : 0), cx = s.cx;
        s.mode = C_SOLID; s.thick = maxf(2, s.u * .6f); s.glow = .45f; s.alpha = take;
        s.col = rgb(1, .1f, .2f); s.cx = cx - off; draw_sym(&s);
        s.col = rgb(.1f, .5f, 1); s.cx = cx + off; draw_sym(&s);
        s.col = O.theme ? TC(0) : rgb(.9f, 1, .9f); s.cx = cx; s.glow = .2f; draw_sym(&s);
        ink_additive = 0;
    }
    for (int y = 0; y < H; y++) {
        float d = fabsf((float)y - roll);
        post_shift[y] = (int)((d < 2 ? rnds() * 4 : 0) + fight * (sinf((float)y * .8f + t * 30) * 5 + rnds() * 9));
    }
    Col osd = rgb(.95f, .97f, 1);
    if (c < 2.6f) { plate(H / 2, "PLEASE STAND BY"); text_mid(H / 2, "PLEASE STAND BY", osd); }
    else if (c > 4 && c < 13.8f) {
        text(3, 1, "WE INTERRUPT THIS PROGRAM", osd);
        typed(H - 2, caption(c < 9 ? "there is nobody in charge here" : "stay tuned for nothing in particular"), c < 9 ? c - 5 : c - 9.2f, osd);
    } else if (c > 14.4f) { plate(H / 2, "WE APOLOGIZE FOR THE INCONVENIENCE"); text_mid(H / 2, "WE APOLOGIZE FOR THE INCONVENIENCE", osd); }
}

/* A wildcat strike. */
static float cat_min;
static void cap(float x, float y, float ax, float ay, float bx, float by, float r) {
    float k;
    cat_min = minf(cat_min, seg_dist(x, y, ax, ay, bx, by, &k) - r);
}
static void cat(float cx, float ground, float size, float sit, float ph, float t, int look, float paw) {
    float u = size / 11, lx[8][2] = {            /* walking, then sitting: hip, shoulder, head, tail x3, front feet, back feet */
        { -4.2f, -5.0f }, { 3.0f, -5.4f }, { 5.7f, -7.6f }, { -7.0f, -6.4f }, { -8.2f, -8.4f }, { -7.6f, -10.6f }, { 3.2f, 0 }, { -4.2f, 0 } };
    static const float SIT[8][2] = {
        { -1.5f, -2.6f }, { 1.2f, -5.8f }, { 2.1f, -9.2f }, { -4.4f, -1.0f }, { -6.4f, -.8f }, { -8.0f, -1.8f }, { 2.1f, 0 }, { .2f, -.2f } };
    for (int i = 0; i < 8; i++) for (int j = 0; j < 2; j++) lx[i][j] += (SIT[i][j] - lx[i][j]) * sit;
    float sway = sinf(t * 2.2f) * 1.3f, w = 1 - sit, bob = fabsf(sinf(ph)) * .3f * w;
    int low = O.colors < 256;
    int X0 = maxi(0, (int)((cx - u * 11) / 2)), X1 = mini(W - 1, (int)((cx + u * 10) / 2)), Y0 = maxi(0, (int)((ground - u * 14) / 2)), Y1 = mini(H * 2 - 1, (int)(ground / 2));
    for (int y = Y0; y <= Y1; y++)
        for (int x = X0; x <= X1; x++) {
            float X = ((float)x * 2 + 1 - cx) / u, Y = ((float)y * 2 + 1 - ground) / u + bob;
            cat_min = 9;
            cap(X, Y, lx[0][0], lx[0][1], lx[1][0], lx[1][1], 1.9f);
            cap(X, Y, lx[0][0], lx[0][1], lx[0][0] + .1f, lx[0][1], 1.9f + .9f * sit);
            cap(X, Y, lx[1][0], lx[1][1], lx[2][0], lx[2][1], 1.25f);
            cap(X, Y, lx[2][0], lx[2][1], lx[2][0] + .3f, lx[2][1], 1.75f);
            cap(X, Y, lx[2][0] - .9f, lx[2][1] - 1, lx[2][0] - 1.25f, lx[2][1] - 2.5f, .42f);
            cap(X, Y, lx[2][0] + 1.2f, lx[2][1] - 1, lx[2][0] + 1.5f, lx[2][1] - 2.5f, .42f);
            cap(X, Y, lx[0][0] - 1, lx[0][1] - .4f + sit, lx[3][0], lx[3][1], .55f);
            cap(X, Y, lx[3][0], lx[3][1], lx[4][0], lx[4][1] + sway * .3f, .5f);
            cap(X, Y, lx[4][0], lx[4][1] + sway * .3f, lx[5][0] + sway * w, lx[5][1] + sway * sit, .45f);
            for (int k = 0; k < 2; k++) {
                float a = sinf(ph + (float)k * PI) * 1.9f * w, up = maxf(0, cosf(ph + (float)k * PI)) * 1.1f * w;
                float fx = lx[6][0] + a - (float)k * .5f * sit, fy = lx[6][1] - up;
                if (k == 0 && paw > 0) { fx += 3.4f * paw; fy -= 7.5f * paw; }
                cap(X, Y, lx[1][0] + .5f, lx[1][1] + .8f, (lx[1][0] + fx) / 2 + .5f, (lx[1][1] + fy) / 2 + .6f, .62f);
                cap(X, Y, (lx[1][0] + fx) / 2 + .5f, (lx[1][1] + fy) / 2 + .6f, fx, fy - .4f, .5f);
                a = -a;
                cap(X, Y, lx[0][0] - .3f, lx[0][1] + .8f, lx[7][0] + a, lx[7][1] - .4f - maxf(0, -cosf(ph + (float)k * PI)) * 1.1f * w, .6f);
            }
            if (cat_min > .5f / u) continue;
            if (low) { dot(x * 2, y * 2, mul(WHITE, .7f)); dot(x * 2 + 1, y * 2 + 1, mul(WHITE, .7f)); continue; }
            paint(x, y, cat_min > -.32f ? rgb(.17f, .17f, .27f) : rgb(.02f, .02f, .035f), clampf(.5f - cat_min * u * .5f, 0, 1));
            if (y & 1) dots[y / 2 * W + x] = 0;
        }
    if (fmodf(t, 3.7f) > .16f)
        for (int k = 0; k < (look ? 2 : 1); k++) {
            float ex = cx + (lx[2][0] + (look ? (k ? .95f : -.45f) : 1)) * u, ey = ground + (lx[2][1] - .2f - bob) * u;
            for (int i = 0; i < (int)maxf(1, u * .55f); i++) paint((int)(ex / 2) + i, (int)(ey / 2), rgb(.72f, 1, .25f), 1);
        }
}
static void fx_wildcat(float t, float dt) {
    (void)dt;
    static int struck;
    float c = fmodf(t, 17), top = floorf((float)H * .80f) * 4, size = (float)DH * .38f, hit = 8.1f;
    if (t == 0 || c < hit) struck = 0;
    px_is_backdrop = 1;
    Sym s = free_sym();
    s.u = maxf(.8f, minf((float)DH * .36f, (float)DW * .3f) / extent(s.out)); s.cx = (float)DW * .60f; s.cy = s.u * extent(s.out) + 3;
    for (int y = 0; y < H * 2; y++)
        for (int x = 0; x < W; x++) {
            if ((float)y * 2 >= top) { px[y * W + x] = (float)y * 2 < top + 2 ? rgb(.33f, .29f, .30f) : mul(brick(x, y), .62f); continue; }
            float k = (float)y * 2 / top, d = hypotf(((float)x * 2 - s.cx) / s.u, ((float)y * 2 - s.cy) / s.u) / R0;
            Col sky = mix(rgb(.035f, .045f, .12f), rgb(.17f, .12f, .24f), k * k);
            if (d < 1) sky = add(sky, mul(mix(rgb(.95f, .85f, .55f), TC(0), O.theme ? .6f : 0), .30f + .10f * noise2((float)x * .3f, (float)y * .3f)));
            else sky = add(sky, mul(rgb(.9f, .75f, .45f), .16f / (d * d)));
            px[y * W + x] = sky;
        }
    for (int i = 0; i < W * H / 30; i++) {
        int x = (int)(hash2(i, 1) * (float)DW), y = (int)(hash2(i, 2) * top * .9f);
        if (hypotf((float)x - s.cx, (float)y - s.cy) > s.u * 10) dot(x, y, mul(rgb(.8f, .85f, 1), .25f + .4f * fabsf(sinf(t + (float)i))));
    }
    float bx, by, ex, ey, fall = maxf(0, c - hit), mend = smooth(14.2f, 15.4f, c);
    s.mode = C_FLOW; s.phase = t * .2f; s.thick = maxf(1.8f, s.u * .5f);
    s.prog = c < hit ? 5 : 4 + mend;
    draw_sym(&s);
    float half = LEGS[s.out].bx * s.u, land = top - 2;
    if (c >= hit && mend <= 0) {                 /* off it comes */
        float y = s.cy + 1.6f * s.u + fall * fall * (float)DH * .9f, a = fall * 5;
        if (y >= land) { y = land; a = 0; if (!struck) { struck = 1; burst(s.cx, land, 26, 34, stage_col(4)); } }
        bx = s.cx - cosf(a) * half; by = y - sinf(a) * half; ex = s.cx + cosf(a) * half; ey = y + sinf(a) * half;
        line(bx, by, ex, minf(ey, land + 1), s.thick, .3f, stage_col(4));
    }
    float spot = s.cx - s.u * 2 - size * .62f, x = spot, sit = 0, ph = t * 7, paw = 0;
    if (c < 4) x = spot - (4 - c) / 4 * (spot + size);
    else if (c < 11) { sit = smooth(4, 4.7f, c) * (1 - smooth(10.4f, 11, c)); paw = smooth(hit - .28f, hit, c) * (1 - smooth(hit + .1f, hit + .5f, c)); }
    else x = spot + (c - 11) / 3.6f * ((float)DW + size - spot);
    if (c < 14.8f) cat(x, top, size, sit, ph, t, sit > .5f && c > 5.4f && c < 7.2f, paw);
    typed(H - 1, caption(c < hit + .9f ? "here, kitty" : c < 14.4f ? "wildcat strike" : "back to work"), c < hit + .9f ? c - 1 : c < 14.4f ? c - hit - .9f : c - 14.4f, rgb(.9f, .88f, .82f));
}

typedef struct { const char *name, *desc; void (*frame)(float, float); float dur; } Fx;
static const Fx FX[] = {
    { "flow",      "light runs around the circle and through the A",    fx_flow,      0 },
    { "rainbow",   "ripples in every color (this is -r)",               fx_rainbow,   0 },
    { "wall",      "you spray it, the city buffs it, it comes back",    fx_wall,      0 },
    { "bleed",     "too much paint, until the screen is full (-p)",     fx_bleed,     14 },
    { "bakunin",   "blows up, then puts itself back together (-b)",     fx_bakunin,   14 },
    { "kropotkin", "two symbols meet, everyone else shows up (-k)",     fx_kropotkin, 0 },
    { "nogods",    "burns the screen down to ash (-n)",                 fx_nogods,    15 },
    { "malatesta", "draws it three times, then three more",             fx_malatesta, 0 },
    { "haymarket", "candles, for May 4, 1886",                          fx_haymarket, 0 },
    { "swarm",     "nobody is in charge, it works out anyway",          fx_swarm,     0 },
    { "flag",      "a rag and a broom handle",                          fx_flag,      0 },
    { "vinyl",     "side A, there is no side B",                        fx_vinyl,     0 },
    { "zine",      "a copy of a copy of a copy",                        fx_zine,      0 },
    { "pit",       "the circle was always a circle pit",                fx_pit,       0 },
    { "feedback",  "three chords, and the legs are the strings",        fx_feedback,  0 },
    { "button",    "one inch, goes on the jacket",                      fx_button,    0 },
    { "recursion", "an A in an O in an A in an O",                      fx_recursion, 0 },
    { "broadcast", "we interrupt this program",                         fx_broadcast, 0 },
    { "wildcat",   "a wildcat strike",                                  fx_wildcat,   0 },
};
#define N_FX COUNT(FX)
enum { FX_FLOW = 0, FX_RAINBOW = 1, FX_BAKUNIN = 4 };

static float fx_length(int i) { return FX[i].dur; }

static int find_name(const char *s, int what) {  /* 0 effect, 1 theme, 2 style; prefixes are fine */
    int n = what == 0 ? N_FX : what == 1 ? N_THEMES : N_STYLES, hit = -1;
    size_t l = strlen(s);
    if (!l) return -1;
    if (!strcmp(s, "random")) return rndi(n);
    for (int i = 0; i < n; i++) {
        const char *c = what == 0 ? FX[i].name : what == 1 ? THEMES[i].name : STYLE_NAME[i];
        if (!strcmp(c, s)) return i;
        if (!strncmp(c, s, l)) hit = hit == -1 ? i : -2;
    }
    return hit < 0 ? -1 : hit;
}

/* ==== 4. App ============================================================== */
enum { PH_DRAW, PH_FLASH, PH_FX, PH_DONE };
#define MELT_TIME 1.0f
static struct {
    int   phase, fx, queue[24], nq, qi;
    float t, prog;
    int   play, show, learn, paused, help, hint;  /* play = playground keys are live */
    float lesson_t, hud, trans;
    int   web;
} A;
static Cell  old_scr[MAXW * MAXH];
static float melt_delay[MAXW];

static const char *const LESSON[5] = {
    "Half a circle, over the top. Freehand. No rulers.",
    "And back underneath. It will not close neatly. Good.",
    "Left leg, from the foot up, like climbing a fence.",
    "Right leg, down and out.",
    "The crossbar. Now draw it on something you own.",
};

static void begin(int phase) {
    A.phase = phase; A.t = -1;                   /* -1: the next frame is second zero */
    if (phase == PH_DRAW) { A.prog = 0; A.lesson_t = 0; }
}
static void start_fx(int fx, int melt) {
    if (melt) {
        memcpy(old_scr, scr, sizeof(Cell) * (size_t)(W * H));
        for (int x = 0; x < W; x++) melt_delay[x] = noise2((float)x * .22f, rnd() * 99) * .45f;
        A.trans = .0001f;
    }
    parts_clear();
    memset(post_shift, 0, sizeof post_shift);
    A.fx = fx;
    begin(PH_FX);
}
static void next_in_show(void) {
    int f;
    do f = rndi(N_FX); while (f == A.fx);
    O.theme = rndi(3) ? rndi(N_THEMES) : 0;
    O.out = rndi(3) == 0;
    new_quip();
    start_fx(f, 1);
}
static void next_fx(void) {
    if (A.show) next_in_show();
    else if (++A.qi < A.nq) start_fx(A.queue[A.qi], 1);
    else if (A.play || A.web) start_fx(FX_FLOW, 0);
    else A.phase = PH_DONE;
}

static void app_resize(int w, int h) {
    w = maxi(1, mini(MAXW, w)); h = maxi(1, mini(MAXH, h));
    if (w == W && h == H && scr[0].ch) return;
    W = w; H = h;
    A.trans = 0;
    for (int i = 0; i < W * H; i++) { scr[i].ch = ' '; scr[i].fg = 0; scr[i].bg = NOBG; }
    memset(heat, 0, sizeof heat);
}

static void draw_help(void) {
    static const char *const L[] = {
        "space, right   next effect", "left           previous effect", "t / T          next / previous theme",
        "s              line style",  "x              break out of the circle", "r              surprise me",
        "d              draw it again",
        "b              blow it up",  "f              freeze",           "+ / -          faster / slower",
        "click, drag    make sparks", "q, Esc         quit",
    };
    int n = COUNT(L), w = 44, x = (W - w) / 2, y = (H - n - 2) / 2;
    for (int j = 0; j < n + 2; j++)
        for (int i = 0; i < w; i++) {
            int edge = j == 0 || j == n + 1 ? '-' : i == 0 || i == w - 1 ? '|' : ' ';
            if ((j == 0 || j == n + 1) && (i == 0 || i == w - 1)) edge = '+';
            put(x + i, y + j, (uint32_t)edge, grad(.45f));
        }
    for (int j = 0; j < n; j++) text(x + 3, y + 1 + j, L[j], WHITE);
    for (int j = 0; j < n + 2; j++)
        for (int i = 0; i < w; i++) { paint(x + i, 2 * (y + j), rgb(.05f, .05f, .09f), 1); paint(x + i, 2 * (y + j) + 1, rgb(.05f, .05f, .09f), 1); }
}

static void app_frame(float dt) {
    static float prev_mx, prev_my;
    dt = clampf(dt, 0, .1f) * O.speed;
    if (A.paused) dt = 0;
    if (A.t < 0) A.t = 0;
    canvas_clear();
    memset(post_shift, 0, sizeof post_shift);
    float t = A.t;

    if (A.phase == PH_DRAW) {
        Sym s = main_sym();
        float before = A.prog, x, y;
        int i = mini(4, (int)A.prog), wait = 0;
        if (A.learn && A.prog >= 1 && A.prog == floorf(A.prog) && A.prog < 5) {
            A.lesson_t += dt;
            wait = A.lesson_t < 60;
        }
        if (!wait) {
            A.lesson_t = 0;
            A.prog += dt / maxf(O.unit_time * (A.learn ? 1.6f : 1), 1e-5f) / STROKE_LEN[i];
            if ((int)A.prog > (int)before) {     /* end of a stroke: stop there and throw sparks */
                A.prog = (float)((int)before + 1);
                s.prog = A.prog - .001f;
                pen_tip(&s, &x, &y);
                burst(x, y, 16, s.u * 5 + 12, stage_col(i));
            }
        }
        s.prog = A.prog;
        if (A.learn) {
            Sym g = free_sym();
            g.mode = C_SOLID; g.col = rgb(.22f, .22f, .27f); g.glow = 0; g.thick = 1.42f;
            draw_sym(&g);
            int st = wait ? i - 1 : i;
            char b[96];
            snprintf(b, sizeof b, "%d. %s", st + 1, LESSON[st]);
            text_mid(H - 2, b, stage_col(st));
            if (wait) text_mid(H - 1, "[ space: next stroke ]", mul(WHITE, .5f));
        }
        draw_sym(&s);
        if (!wait && A.prog < 5 && O.sparks && !A.paused) {
            pen_tip(&s, &x, &y);
            Col c = stage_col(mini(4, (int)A.prog));
            for (int k = 0; k < 2; k++)
                spawn(x, y, rnds() * 26, -rnd() * 34, .2f + rnd() * .5f, 70, mix(c, WHITE, rnd()));
            for (int y1 = -3; y1 <= 3; y1++)
                for (int x1 = -3; x1 <= 3; x1++)
                    light((int)(x / 2) + x1, (int)(y / 2) + y1, mul(mix(c, WHITE, .5f), .5f * maxf(0, 1 - hypotf((float)x1, (float)y1) / 3.5f)));
        }
        if (A.prog >= 5) begin(PH_FLASH);
    } else if (A.phase == PH_FLASH) {
        Sym s = main_sym();
        s.mode = C_WHITEHOT; s.phase = t < .12f ? t / .12f : 1 - smooth(.35f, .8f, t); s.glow = .62f + s.phase * .7f;
        for (int k = 0; k < 2; k++) {            /* a ripple the shape of the symbol */
            Sym r = free_sym();
            float e = t / .8f - (float)k * .18f;
            if (e <= 0) continue;
            r.u *= 1 + e * 1.6f; r.alpha = maxf(0, 1 - e) * .8f; r.glow = 0; r.thick = 1.42f;
            draw_sym(&r);
        }
        draw_sym(&s);
        if (t > .8f) {
            if (A.nq) { A.qi = 0; A.fx = A.queue[0]; }
            begin(PH_FX);
        }
    } else if (A.phase == PH_FX) {
        FX[A.fx].frame(t, dt);
        float len = fx_length(A.fx), limit = len > 0 ? len : A.show ? 11 : A.qi + 1 < A.nq ? 7 : 0;
        if (limit > 0 && t > limit && A.trans <= 0) next_fx();
    }

    if (mouse.x >= 0) {                          /* sparks from the pointer */
        if (mouse.down == 1) burst(mouse.x, mouse.y, 40, 46, grad(rnd()));
        else if (mouse.down == 2 && hypotf(mouse.x - prev_mx, mouse.y - prev_my) > .5f)
            for (int k = 0; k < 6 && O.sparks; k++)
                spawn(mouse.x, mouse.y, rnds() * 18, rnds() * 18 - 8, .4f + rnd() * .7f, 40, grad(rnd()));
        if (mouse.down == 1) mouse.down = 2;
        prev_mx = mouse.x; prev_my = mouse.y;
    }
    parts_step(dt);

    A.hud = maxf(0, A.hud - dt);
    if (A.play && !A.web && !A.learn && A.phase == PH_FX) {
        char b[128];
        if (A.hud > 0 || A.paused) {
            snprintf(b, sizeof b, " %s | %s | %s%s ", FX[A.fx].name, THEMES[O.theme].name, STYLE_NAME[O.style], A.paused ? " | frozen" : "");
            text(1, 0, b, WHITE);
        }
        text(W - 9, 0, "? = help", mul(WHITE, .45f));
        if (A.help) draw_help();
    } else if (A.hint && A.phase == PH_FX && A.t > 1.5f && !A.show) {
        int busy = 0;                            /* some effects have something to say down there */
        for (int x = 0; x < W; x++) busy |= txt[(H - 1) * W + x] != 0;
        text_mid(busy ? 0 : H - 1, "[ any key exits, p to play ]", mul(WHITE, .42f));
    }
    if (A.t >= 0) A.t += dt;
    compose();

    for (int y = 0; y < H; y++)
        if (post_shift[y]) {
            static Cell row[MAXW];
            memcpy(row, &scr[y * W], sizeof(Cell) * (size_t)W);
            for (int x = 0; x < W; x++) scr[y * W + x] = row[((x + post_shift[y]) % W + W) % W];
        }
    if (A.trans > 0) {                           /* the old picture melts off the new one */
        A.trans += dt;
        for (int x = 0; x < W; x++) {
            float k = clampf((A.trans - melt_delay[x]) / (MELT_TIME - .45f), 0, 1);
            int off = (int)(k * k * (float)(H + 1));
            for (int y = off; y < H; y++) scr[y * W + x] = old_scr[(y - off) * W + x];
        }
        if (A.trans >= MELT_TIME) A.trans = 0;
    }
}

enum { K_LEFT = 1000, K_RIGHT };
/* Returns 0 when the key means "leave". */
static int app_key(int k) {
    if (k == 'q' || k == 'Q' || k == 27 || k == 3) return 0;
    if (A.learn && A.phase == PH_DRAW) { A.lesson_t = 1e6f; return 1; }
    if (!A.play) {
        if (k != 'p') return 0;
        A.play = 1; A.show = 0; A.hud = 4;
        return 1;
    }
    A.hud = 4;
    int moved = 0;
    switch (k) {
    case ' ': case 'n': case '\r': case '\n': case K_RIGHT: moved = 1; break;
    case 'b' - 'a' + 1: case 'p': case 127: case 8: case K_LEFT: moved = -1; break;
    case 't': O.theme = (O.theme + 1) % N_THEMES; break;
    case 'T': O.theme = (O.theme + N_THEMES - 1) % N_THEMES; break;
    case 's': case 'S': O.style = (O.style + 1) % N_STYLES; break;
    case 'x': O.out = !O.out; break;
    case 'r': next_in_show(); A.nq = 0; break;
    case 'd': begin(PH_DRAW); A.nq = 0; break;
    case 'b': start_fx(FX_BAKUNIN, 0); A.nq = 0; break;
    case 'f': A.paused = !A.paused; break;
    case '+': case '=': O.speed = minf(4, O.speed * 1.25f); break;
    case '-': case '_': O.speed = maxf(.2f, O.speed / 1.25f); break;
    case '?': case 'h': A.help = !A.help; break;
    default: break;
    }
    if (moved) {
        int from = A.phase == PH_FX ? A.fx : 0;
        A.nq = A.qi = 0; A.paused = 0;
        new_quip();
        start_fx((from + moved + N_FX) % N_FX, 1);
    }
    return 1;
}
/* ==== 5a. Library output (website, screenshots) =========================== */
#ifdef ANARCHY_A_LIB
#ifdef __wasm__
#define API(name) __attribute__((export_name(#name))) name
#else
#define API(name) name
#endif
void API(aa_boot)(int w, int h, uint32_t seed) {
    rng_state = seed ? seed : 1;
    A.web = A.play = 1;
    app_resize(w, h);
    begin(PH_DRAW);
}
void API(aa_resize)(int w, int h) { app_resize(w, h); }
void API(aa_frame)(float dt) { app_frame(dt); }
const Cell *API(aa_cells)(void) { return scr; }
void API(aa_play)(int fx, int intro) {
    A.show = A.learn = A.paused = 0;
    A.queue[0] = fx; A.nq = 1; A.qi = 0;
    new_quip();
    if (intro) { A.fx = fx; parts_clear(); begin(PH_DRAW); } else start_fx(fx, 1);
}
void API(aa_learn)(void) { A.learn = 1; A.nq = 0; parts_clear(); begin(PH_DRAW); }
void API(aa_show)(void) { next_in_show(); A.show = 1; }
int  API(aa_key)(int k) { return app_key(k); }
void API(aa_pointer)(float x, float y, int down) {
    mouse.x = x * 2; mouse.y = y * 4;
    mouse.down = !down ? 0 : mouse.down ? 2 : 1;
}
void API(aa_theme)(int i) { if (i >= 0 && i < N_THEMES) O.theme = i; }
void API(aa_style)(int i) { if (i >= 0 && i < N_STYLES) O.style = i; }
void API(aa_out)(int on) { O.out = !!on; }
void API(aa_speed)(float s) { O.speed = clampf(s, .1f, 5); }
void API(aa_sparks)(int on) { O.sparks = on; }
void API(aa_scale)(float s) { O.scale = s; }
char *API(aa_tag)(void) { return O.tag; }            /* write up to 63 bytes, then call aa_play */
int  API(aa_get)(int what) {
    switch (what) {
    case 0: return A.phase == PH_FX ? A.fx : -1;
    case 1: return O.theme;
    case 2: return O.style;
    case 3: return N_FX;
    case 4: return N_THEMES;
    case 5: return N_STYLES;
    case 6: return O.out;
    default: return W << 16 | H;
    }
}
const char *API(aa_name)(int what, int i) {
    return what == 0 ? FX[i].name : what == 1 ? THEMES[i].name : what == 2 ? STYLE_NAME[i]
         : what == 3 ? FX[i].desc : ANARCHY_A_VERSION;
}
uint32_t API(aa_theme_color)(int theme, int i) { return THEMES[theme].c[i % 5]; }

/* ==== 5b. Terminal ======================================================== */
#else
#include <errno.h>
#include <getopt.h>
#include <langinfo.h>
#include <locale.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/time.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t got_quit, got_stop, got_winch;
static void on_quit(int s) { got_quit = s; }
static void on_stop(int s) { (void)s; got_stop = 1; }
static void on_winch(int s) { (void)s; got_winch = 1; }

static char  *obuf;
static size_t olen, ocap;
static int    out_dead;
static void o_put(const char *s, size_t n) {
    if (olen + n > ocap) {
        ocap = (olen + n) * 2 + 4096;
        obuf = realloc(obuf, ocap);
        if (!obuf) abort();
    }
    memcpy(obuf + olen, s, n);
    olen += n;
}
static void o_str(const char *s) { o_put(s, strlen(s)); }
static void o_flush(void) {
    size_t off = 0;
    while (off < olen && !out_dead) {
        ssize_t n = write(STDOUT_FILENO, obuf + off, olen - off);
        if (n > 0) off += (size_t)n;
        else if (errno == EAGAIN) { usleep(2000); if (got_quit) break; }
        else if (errno != EINTR) out_dead = 1;
    }
    olen = 0;
}
static void o_utf8(uint32_t c) {
    char b[3];
    if (c < 0x80) { b[0] = (char)c; o_put(b, 1); return; }
    b[0] = (char)(0xe0 | c >> 12); b[1] = (char)(0x80 | (c >> 6 & 63)); b[2] = (char)(0x80 | (c & 63));
    o_put(b, 3);
}

static int cube(int v) { return v < 48 ? 0 : v < 115 ? 1 : (v - 35) / 40; }
static int to_256(uint32_t c) {
    static const int L[6] = { 0, 95, 135, 175, 215, 255 };
    int r = (int)(c >> 16 & 255), g = (int)(c >> 8 & 255), b = (int)(c & 255);
    int qr = cube(r), qg = cube(g), qb = cube(b), avg = (r + g + b) / 3;
    int gi = maxi(0, mini(23, (avg - 3) / 10)), gv = 8 + gi * 10;
    int dc = (L[qr] - r) * (L[qr] - r) + (L[qg] - g) * (L[qg] - g) + (L[qb] - b) * (L[qb] - b);
    int dg = (gv - r) * (gv - r) + (gv - g) * (gv - g) + (gv - b) * (gv - b);
    return dg < dc ? 232 + gi : 16 + 36 * qr + 6 * qg + qb;
}
static int to_16(uint32_t c) {                   /* by hue, so dim colors stay colored */
    int r = (int)(c >> 16 & 255), g = (int)(c >> 8 & 255), b = (int)(c & 255), m = maxi(r, maxi(g, b)), lo = mini(r, mini(g, b));
    int code = m < 40 ? 0 : m - lo < m / 4 ? 7 : (r > m * 5 / 8 ? 1 : 0) | (g > m * 5 / 8 ? 2 : 0) | (b > m * 5 / 8 ? 4 : 0);
    if (code == 0) return 90;
    return m > 150 ? 90 + code : code == 7 && m < 110 ? 90 : 30 + code;
}
static uint32_t cur_fg, cur_bg;
#define UNSET 0xfe000000u
static void o_color(uint32_t c, int bg) {
    char b[32];
    uint32_t *cur = bg ? &cur_bg : &cur_fg;
    if (*cur == c || O.colors == 0) return;
    *cur = c;
    if (bg && c == NOBG) { o_str("\033[49m"); return; }
    if (O.colors > 256) snprintf(b, sizeof b, "\033[%d;2;%d;%d;%dm", bg ? 48 : 38, (int)(c >> 16 & 255), (int)(c >> 8 & 255), (int)(c & 255));
    else if (O.colors == 256) snprintf(b, sizeof b, "\033[%d;5;%dm", bg ? 48 : 38, to_256(c));
    else if (bg) snprintf(b, sizeof b, "\033[40m");
    else snprintf(b, sizeof b, "\033[%dm", to_16(c));
    o_str(b);
}
static void o_cell(const Cell *c) {
    o_color(c->bg, 1);
    if (c->ch != ' ') o_color(c->fg, 0);
    o_utf8(c->ch);
}
static void o_reset(void) { if (O.colors) o_str("\033[0m"); cur_fg = cur_bg = UNSET; }

static Cell shown[MAXW * MAXH];
static int  full_repaint = 1;
static int same(const Cell *a, const Cell *b) {
    return a->ch == b->ch && a->bg == b->bg && (a->ch == ' ' || a->fg == b->fg);
}
static void present(void) {
    char b[32];
    o_str("\033[?2026h");                        /* synchronized update: no tearing where supported */
    if (full_repaint) { o_reset(); o_str("\033[0m\033[2J"); cur_fg = cur_bg = UNSET; }
    for (int y = 0; y < H; y++) {
        int at = -2;
        for (int x = 0; x < W; x++) {
            int i = y * W + x;
            if (!full_repaint && same(&scr[i], &shown[i])) continue;
            if (at != x) { snprintf(b, sizeof b, "\033[%d;%dH", y + 1, x + 1); o_str(b); }
            o_cell(&scr[i]);
            shown[i] = scr[i];
            at = x + 1;
        }
    }
    full_repaint = 0;
    o_reset();
    o_str("\033[?2026l");
    o_flush();
}

static struct termios tty_old;
static int tty_in, tty_saved, ui_on, mouse_on;
static void ui_enter(void) {
    if (tty_in && tcgetattr(STDIN_FILENO, &tty_old) == 0) {
        struct termios t = tty_old;
        tty_saved = 1;
        t.c_lflag &= ~(tcflag_t)(ICANON | ECHO);
        t.c_cc[VMIN] = 0; t.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &t);
    }
    o_str("\033[?1049h\033[?25l\033[?7l");       /* alternate screen, no cursor, no wrapping */
    o_flush();
    ui_on = 1; full_repaint = 1;
}
static void ui_leave(void) {
    if (!ui_on) return;
    ui_on = 0;
    if (mouse_on) o_str("\033[?1002l\033[?1006l");
    mouse_on = 0;
    o_str("\033[0m\033[?7h\033[?25h\033[?1049l");
    o_flush();
    if (tty_saved) { tcflush(STDIN_FILENO, TCIFLUSH); tcsetattr(STDIN_FILENO, TCSANOW, &tty_old); }
}

static int read_size(int *w, int *h) {
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != 0 || ws.ws_col == 0 || ws.ws_row == 0) return 0;
    *w = ws.ws_col; *h = ws.ws_row;
    return 1;
}
static double maxd(double a, double b) { return a > b ? a : b; }
static double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

/* Handles everything waiting on stdin. Returns 0 to quit. */
static int read_keys(void) {
    unsigned char b[256];
    ssize_t n = read(STDIN_FILENO, b, sizeof b);
    if (n == 0) { tty_in = 0; return 0; }        /* terminal went away */
    for (ssize_t i = 0; i < n; i++) {
        int k = b[i];
        if (k == 27 && i + 1 < n && (b[i + 1] == '[' || b[i + 1] == 'O')) {
            char seq[40];
            int l = 0;
            i += 2;
            while (i < n && l < 38) { seq[l++] = (char)b[i]; if (b[i] >= 0x40 && b[i] != '[') break; i++; }
            seq[l] = 0;
            char end = l ? seq[l - 1] : 0;
            int btn, mx, my;
            if (seq[0] == '<' && sscanf(seq + 1, "%d;%d;%d", &btn, &mx, &my) == 3) {
                if ((btn & 3) == 0 && btn < 64) {
                    mouse.x = (float)mx * 2 - 1; mouse.y = (float)my * 4 - 2;
                    mouse.down = end == 'm' ? 0 : btn & 32 ? 2 : 1;
                }
                continue;
            }
            k = end == 'C' ? K_RIGHT : end == 'D' ? K_LEFT : 0;
            if (!k && A.play) continue;
            if (!k) k = 1;
        }
        if (!app_key(k)) return 0;
    }
    return 1;
}

static int run_ui(double fps, double duration) {
    struct sigaction sa;
    int w = 80, h = 24;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_quit;
    sigaction(SIGINT, &sa, NULL); sigaction(SIGTERM, &sa, NULL); sigaction(SIGHUP, &sa, NULL); sigaction(SIGQUIT, &sa, NULL);
    sa.sa_handler = on_stop; sigaction(SIGTSTP, &sa, NULL);
    sa.sa_handler = on_winch; sigaction(SIGWINCH, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
    tty_in = isatty(STDIN_FILENO);
    read_size(&w, &h);
    app_resize(w, h);
    ui_enter();
    double start = now(), last = start, next = start;
    while (!got_quit && !out_dead && A.phase != PH_DONE) {
        double t = now();
        if (duration > 0 && t - start > duration) break;
        if (got_winch) {
            got_winch = 0;
            if (read_size(&w, &h)) app_resize(w, h);
            full_repaint = 1;
        }
        if (got_stop) {                          /* Ctrl-Z: hand the terminal back properly */
            got_stop = 0;
            ui_leave();
            raise(SIGSTOP);
            ui_enter();
            last = next = now();
            got_winch = 1;
            continue;
        }
        if (A.play && !mouse_on && tty_in) { o_str("\033[?1002h\033[?1006h"); mouse_on = 1; }
        app_frame((float)(t - last));
        last = t;
        present();
        next = maxd(next, t - .1) + 1 / fps;
        for (;;) {
            double left = next - now();
            fd_set in;                           /* select, because poll on macOS cannot watch /dev/tty */
            struct timeval tv = { 0, left > 0 ? (int)(minf((float)left, .9f) * 1e6f) + 1 : 0 };
            FD_ZERO(&in);
            if (tty_in) FD_SET(STDIN_FILENO, &in);
            if (got_quit || got_stop || got_winch) break;
            if (select(1, &in, NULL, NULL, &tv) > 0) { if (!read_keys()) got_quit = SIGINT; }
            else if (now() >= next) break;
        }
    }
    ui_leave();
    if (got_quit && got_quit != SIGINT) return 128 + got_quit;
    return 0;
}

/* The finished symbol, printed where the cursor is. No clearing, no cursor tricks. */
static void print_static(int rainbow, int is_tty) {
    int tw = 80, th = 24;
    float n = O.scale > 0 ? O.scale : 1, e = extent(O.out) * 2;
    if (is_tty && read_size(&tw, &th)) n = maxf(.25f, minf(n, minf((float)(th - 2) / e, (float)(tw - 2) / (e * 2))));
    app_resize((int)ceilf(e * n) * 2 + 2, ((int)(e * n) | 1) + (O.tag[0] ? 2 : 0));
    O.scale = 0;
    canvas_clear();
    Sym s = main_sym();
    s.u = n * 4; s.cy = (float)(H - (O.tag[0] ? 2 : 0)) * 2;
    s.mode = rainbow ? C_RAINBOW : C_STAGE; s.phase = .2f; s.glow = .5f;
    draw_sym(&s);
    if (O.tag[0]) text_mid(H - 1, O.tag, grad(.45f));
    compose();
    for (int y = 0; y < H; y++) {
        int end = W;
        while (end > 0 && scr[y * W + end - 1].ch == ' ' && scr[y * W + end - 1].bg == NOBG) end--;
        cur_fg = cur_bg = UNSET;
        for (int x = 0; x < end; x++) o_cell(&scr[y * W + x]);
        o_reset();
        o_str("\n");
    }
    o_flush();
}

static void detect_terminal(int is_tty) {
    const char *term = getenv("TERM"), *ct = getenv("COLORTERM"), *nc = getenv("NO_COLOR");
    if (!term) term = "";
    setlocale(LC_CTYPE, "");
    O.utf8 = !strcmp(nl_langinfo(CODESET), "UTF-8") && strcmp(term, "linux") != 0;
    if ((nc && *nc) || !is_tty || !strcmp(term, "dumb") || !*term) O.colors = 0;
    else if (ct && (!strcmp(ct, "truecolor") || !strcmp(ct, "24bit"))) O.colors = 1 << 24;
    else if (strstr(term, "direct") || strstr(term, "kitty") || strstr(term, "ghostty") || strstr(term, "alacritty")) O.colors = 1 << 24;
    else if (strstr(term, "256")) O.colors = 256;
    else O.colors = 16;
}

static void check_calendar(void) {
    static const struct { int mon, day; const char *say; } D[] = {
        { 3, 9, "March 9, 1883: Louise Michel picks up a broom" }, { 5, 1, "happy May Day. close the laptop." },
        { 5, 4, "May 4, 1886: Haymarket" }, { 5, 29, "happy birthday, Louise Michel" }, { 11, 11, "November 11, 1887: remember Haymarket" },
    };
    time_t now_ = time(NULL);
    struct tm *tm = localtime(&now_);
    for (int i = 0; tm && i < COUNT(D); i++) if (tm->tm_mon + 1 == D[i].mon && tm->tm_mday == D[i].day) day_quip = D[i].say;
}

static void usage(FILE *f) {
    fputs(
        "Usage: anarchy-a [OPTIONS]\n\n"
        "Draw the Circle-A in your terminal. No permit required.\n\n"
        "What to watch\n"
        "  -x, --fx NAME[,NAME]  Play these effects after it is drawn (see --list)\n"
        "  -r, --rainbow         Rainbow finale, same as --fx rainbow\n"
        "  -p, --punk            The A breaks out of the circle, and the paint runs\n"
        "  -b, --bakunin         Builds it, blows it up, builds something better\n"
        "  -k, --kropotkin       Mutual aid: two symbols meet\n"
        "  -n, --nogods          No gods, no masters, no fire marshal\n"
        "      --malatesta       Draws it three times, then three more\n"
        "      --haymarket       Candles, for May 4, 1886\n"
        "  -P, --play            Playground: change everything live, press ? for keys\n"
        "      --show            Screensaver: every effect, shuffled, until a key is pressed\n"
        "      --learn           Learn to draw it, one stroke at a time\n\n"
        "How it looks\n"
        "  -c, --crass           Crass mode: all red, drawn faster\n"
        "  -t, --theme NAME      Color theme, or \"random\"\n"
        "      --style NAME      neon, spray or classic\n"
        "      --breakout        The A breaks out of the circle, no paint damage\n"
        "  -s, --scale N         Rows per unit, 0.25-8 (default: fit the terminal)\n"
        "      --tag TEXT        Your own words under it\n"
        "      --solid           Paint a black background instead of the terminal's own\n"
        "      --no-sparks       No spark particles\n"
        "      --plain           ASCII only, no color\n"
        "      --ascii           No Unicode, color is fine\n"
        "      --color MODE      auto, never, 16, 256 or truecolor\n\n"
        "Timing\n"
        "  -f, --fast            Skip the drawing: print the finished symbol and exit\n"
        "  -d, --delay USECS     Pen speed, microseconds per step (default: 30000)\n"
        "      --proudhon        Very slow. Contemplative. Look at that beard\n"
        "      --speed X         Effect speed, 0.2 to 4 (default: 1)\n"
        "      --fps N           Frames per second, 5-120 (default: 30)\n"
        "      --duration SECS   Exit by itself after this long\n"
        "      --seed N          Same number, same randomness\n\n"
        "  -l, --list            List effects, themes and styles\n"
        "  -V, --version         Print the version\n"
        "  -h, --help            Show this help\n\n"
        "Examples\n"
        "  anarchy-a                        the full experience\n"
        "  anarchy-a -c -b                  red, then rubble, then red\n"
        "  anarchy-a -x wall --tag \"MOM\"    tag it, get buffed, tag it again\n"
        "  anarchy-a -x pit,vinyl,wildcat   a triple feature\n"
        "  anarchy-a -f -s 0.5              a small one, made for .bashrc\n", f);
}

static double number(const char *opt, const char *s, double lo, double hi) {
    char *end;
    double v = strtod(s, &end);
    if (end == s || *end || !(v >= lo && v <= hi)) {
        fprintf(stderr, "anarchy-a: %s wants a number from %g to %g, not \"%s\"\n", opt, lo, hi, s);
        exit(1);
    }
    return v;
}
static int pick(const char *s, int what) {
    static const char *const K[] = { "effect", "theme", "style" };
    int i = find_name(s, what);
    if (i < 0) {
        fprintf(stderr, "anarchy-a: no %s called \"%s\". Try: anarchy-a --list\n", K[what], s);
        exit(1);
    }
    return i;
}

int main(int argc, char *argv[]) {
    enum { L_MALATESTA = 256, L_HAYMARKET, L_PROUDHON, L_BREAKOUT, L_SHOW, L_LEARN, L_STYLE, L_TAG, L_SOLID, L_NOSPARKS, L_PLAIN, L_ASCII, L_COLOR,
           L_SPEED, L_FPS, L_DURATION, L_SEED };
    static const struct option LONG[] = {
        { "fx", 1, 0, 'x' }, { "rainbow", 0, 0, 'r' }, { "crass", 0, 0, 'c' }, { "punk", 0, 0, 'p' }, { "bakunin", 0, 0, 'b' },
        { "kropotkin", 0, 0, 'k' }, { "nogods", 0, 0, 'n' }, { "malatesta", 0, 0, L_MALATESTA }, { "haymarket", 0, 0, L_HAYMARKET },
        { "proudhon", 0, 0, L_PROUDHON }, { "breakout", 0, 0, L_BREAKOUT },
        { "play", 0, 0, 'P' }, { "show", 0, 0, L_SHOW }, { "screensaver", 0, 0, L_SHOW }, { "learn", 0, 0, L_LEARN },
        { "theme", 1, 0, 't' }, { "style", 1, 0, L_STYLE }, { "scale", 1, 0, 's' }, { "tag", 1, 0, L_TAG },
        { "solid", 0, 0, L_SOLID }, { "no-sparks", 0, 0, L_NOSPARKS }, { "plain", 0, 0, L_PLAIN },
        { "ascii", 0, 0, L_ASCII }, { "color", 1, 0, L_COLOR }, { "fast", 0, 0, 'f' }, { "delay", 1, 0, 'd' },
        { "speed", 1, 0, L_SPEED }, { "fps", 1, 0, L_FPS }, { "duration", 1, 0, L_DURATION }, { "seed", 1, 0, L_SEED },
        { "list", 0, 0, 'l' }, { "version", 0, 0, 'V' }, { "help", 0, 0, 'h' }, { 0, 0, 0, 0 }
    };
    int is_tty = isatty(STDOUT_FILENO), fast = 0, rainbow_only = 1, style = -1, ascii = 0, plain = 0, crass = 0, slow = 0, c;
    double fps = 30, duration = 0;
    const char *color = "auto", *theme = NULL, *fx_arg[24], *add = NULL;
    int n_arg = 0;

    rng_state = (uint32_t)time(NULL) * 2654435761u ^ (uint32_t)getpid();
    if (!rng_state) rng_state = 1;
    while ((c = getopt_long(argc, argv, "x:rcpbknPt:s:fd:lVh", LONG, NULL)) != -1) {
        add = NULL;
        switch (c) {
        case 'x':
            for (char *p = strtok(optarg, ","); p; p = strtok(NULL, ",")) if (n_arg < 24) fx_arg[n_arg++] = p;
            rainbow_only = 0;
            break;
        case 'r': if (n_arg < 24) fx_arg[n_arg++] = "rainbow"; break;
        case 'p': O.out = 1; add = "bleed"; break;
        case 'b': add = "bakunin"; break;
        case 'k': add = "kropotkin"; break;
        case 'n': add = "nogods"; break;
        case L_MALATESTA: add = "malatesta"; break;
        case L_HAYMARKET: add = "haymarket"; break;
        case 'c': crass = 1; break;
        case L_PROUDHON: slow = 1; break;
        case L_BREAKOUT: O.out = 1; break;
        case 'P': A.play = 1; break;
        case L_SHOW: A.show = 1; break;
        case L_LEARN: A.learn = 1; break;
        case 't': theme = optarg; break;
        case L_STYLE: style = pick(optarg, 2); break;
        case 's': O.scale = (float)number("--scale", optarg, .25, 8); break;
        case L_TAG: {                            /* one cell per character, so printable ASCII only */
            int k = 0;
            for (const char *p = optarg; *p && k < (int)sizeof O.tag - 1; p++)
                if ((unsigned char)*p < 0x80) O.tag[k++] = *p >= ' ' && *p < 127 ? *p : ' ';
                else if (((unsigned char)*p & 0xc0) == 0xc0) O.tag[k++] = '?';
            O.tag[k] = 0;
            break;
        }
        case L_SOLID: O.solid = 1; break;
        case L_NOSPARKS: O.sparks = 0; break;
        case L_PLAIN: plain = 1; break;
        case L_ASCII: ascii = 1; break;
        case L_COLOR: color = optarg; break;
        case 'f': fast = 1; break;
        case 'd': O.unit_time = (float)(number("--delay", optarg, 0, 10e6) * .055 / 30000); break;
        case L_SPEED: O.speed = (float)number("--speed", optarg, .2, 4); break;
        case L_FPS: fps = number("--fps", optarg, 5, 120); break;
        case L_DURATION: duration = number("--duration", optarg, 0, 1e7); break;
        case L_SEED: rng_state = (uint32_t)number("--seed", optarg, 0, 4294967295.0) * 2654435761u ^ 0x1964u; if (!rng_state) rng_state = 1; break;
        case 'l':
            printf("Effects (--fx)\n");
            for (int i = 0; i < N_FX; i++) printf("  %-12s %s\n", FX[i].name, FX[i].desc);
            printf("\nThemes (--theme)\n ");
            for (int i = 0; i < N_THEMES; i++) printf("%s %s", i == 7 ? "\n " : "", THEMES[i].name);
            printf("\n\nStyles (--style)\n ");
            for (int i = 0; i < N_STYLES; i++) printf(" %s", STYLE_NAME[i]);
            printf("\n\nThe start of a name is enough, and \"random\" works for all three.\n");
            return 0;
        case 'V': printf("anarchy-a %s\n", ANARCHY_A_VERSION); return 0;
        case 'h': usage(stdout); return 0;
        default: fprintf(stderr, "Try: anarchy-a --help\n"); return 1;
        }
        if (add) { if (n_arg < 24) fx_arg[n_arg++] = add; rainbow_only = 0; }
    }
    if (optind < argc) {
        fprintf(stderr, "anarchy-a: did not expect \"%s\". Try: anarchy-a --help\n", argv[optind]);
        return 1;
    }
    if (crass) { O.theme = pick("crass", 1); O.unit_time *= .6f; }
    if (slow) { O.unit_time *= 6; O.speed *= .6f; day_quip = "anarchy is order without power. take your time."; }
    if (theme) O.theme = pick(theme, 1);
    for (int i = 0; i < n_arg; i++) A.queue[A.nq++] = pick(fx_arg[i], 0);

    detect_terminal(is_tty);
    if (!strcmp(color, "never") || !strcmp(color, "none")) O.colors = 0;
    else if (!strcmp(color, "16")) O.colors = 16;
    else if (!strcmp(color, "256")) O.colors = 256;
    else if (!strcmp(color, "truecolor") || !strcmp(color, "always")) O.colors = 1 << 24;
    else if (strcmp(color, "auto") != 0) { fprintf(stderr, "anarchy-a: --color is auto, never, 16, 256 or truecolor\n"); return 1; }
    if (plain) { O.colors = 0; ascii = 1; }
    if (ascii) O.utf8 = 0;
    O.style = style >= 0 ? style : O.utf8 && O.colors ? STYLE_NEON : STYLE_CLASSIC;
    if (O.style == STYLE_SPRAY && O.colors < 256) O.style = O.utf8 ? STYLE_NEON : STYLE_CLASSIC;

    int moving = A.play || A.show || A.learn || (A.nq && !rainbow_only);
    if (!is_tty || (fast && !moving)) {
        print_static(A.nq && A.queue[0] == FX_RAINBOW, is_tty);
        return out_dead;
    }
    if (!slow) check_calendar();
    if (O.tag[0] || day_quip) new_quip();
    A.hint = isatty(STDIN_FILENO);
    if (!A.hint && duration <= 0 && !A.show) duration = 20;   /* nobody can press a key */
    if (A.show) next_in_show();
    else if (fast && A.nq) { A.fx = A.queue[0]; begin(PH_FX); }
    else if (fast) begin(PH_FX);
    else begin(PH_DRAW);
    A.trans = 0;
    A.hud = 4;
    return run_ui(fps, duration);
}
#endif
