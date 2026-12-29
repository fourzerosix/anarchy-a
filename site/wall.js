// The wall: spray cans, chalk, a stencil, drips, the city, and somebody with a flashlight.
'use strict';
{
  const $ = (id) => document.getElementById(id), NS = 'http://www.w3.org/2000/svg';
  const box = $('bricks'), view = $('paint'), show = view.getContext('2d');
  const cv = document.createElement('canvas'), g = cv.getContext('2d');   // the paint itself; `view` is that paint lying on rough brick
  const bricks = new Image(); let shade = null, dirty = null;
  const CANS = [['Red', '#d9101f'], ['White', '#f4f3ee'], ['Black', '#131216'], ['Yellow', '#ffd60a'], ['Pink', '#ff4fa0'], ['Cyan', '#19c3e6'], ['Green', '#3fc43a'], ['Chrome', '#b9c0c8']];
  const CAPS = [10, 19, 34], GREYS = ['#8b8a84', '#9a958a', '#7c8285', '#8f8c90'];
  const TILE = [768, 537.6], CELL = 8;
  const rand = (a = 1, b = 0) => b + Math.random() * (a - b), clamp = (v, a, b) => Math.max(a, Math.min(b, v));

  // The symbol, same geometry as the program: a circle of radius 8, and an A that touches it.
  const leg = (ax, ay, bx, by) => (t) => [ax + (bx - ax) * t, ay + (by - ay) * t];
  const arc = (from) => (t) => [8 * Math.cos(Math.PI * (from + t)), 8 * Math.sin(Math.PI * (from + t))];
  const STROKES = [arc(1), arc(0), leg(-5, 6.245, 0, -8), leg(0, -8, 5, 6.245), leg(-3.37, 1.6, 3.37, 1.6)];
  const COUNT = [26, 26, 15, 15, 7], LABEL = [[-1.6, -8.9], [0, 7.1], [-3.9, -.6], [3.9, -.6], [0, 3.6]];

  let w = 0, h = 0, k = 1, u = 20, cx = 0, cy = 0;                // wall size in CSS pixels, and where the chalk is
  let color = 0, cap = 1, brush = [], undo = [], heavy, gw = 0, drips = [];
  let down = false, at = null, from = null, raf = 0;
  let pts = [], start = 0, stamps = 0, stray = 0, helped = false, finished = false, buffs = 0;
  let auto = null, buff = null, night = null, card = null;

  const say = (t) => { $('w-say').textContent = t; };
  const pad2 = (s) => s.toFixed(1);

  /* ---- paint on a surface ---- */
  function tiles(x) {                                              // same origin and scale as the page background
    const ox = (w / 2 - TILE[0] / 2) % TILE[0] - TILE[0], oy = -((box.getBoundingClientRect().top + scrollY) % TILE[1]);
    x.save(); x.scale(k, k);
    for (let y = oy; y < h; y += TILE[1]) for (let q = ox; q < w; q += TILE[0]) x.drawImage(bricks, q, y, TILE[0], TILE[1]);
    x.restore();
  }
  function makeShade() {                                           // black where the wall is dark: mortar shadows, pits, burnt bricks
    if (!w || !bricks.naturalWidth) return;
    shade = document.createElement('canvas'); shade.width = cv.width; shade.height = cv.height;
    const x = shade.getContext('2d', { willReadFrequently: true });
    tiles(x);
    const im = x.getImageData(0, 0, shade.width, shade.height), d = im.data;
    for (let i = 0; i < d.length; i += 4) { const l = d[i] * .3 + d[i + 1] * .59 + d[i + 2] * .11; d[i] = d[i + 1] = d[i + 2] = 0; d[i + 3] = clamp(165 - l * 1.75, 0, 150); }
    x.putImageData(im, 0, 0);
    touch(0, 0, w, h);
  }
  function touch(x0, y0, x1, y1) {
    dirty = dirty ? [Math.min(dirty[0], x0), Math.min(dirty[1], y0), Math.max(dirty[2], x1), Math.max(dirty[3], y1)] : [x0, y0, x1, y1];
    wake();
  }
  function flush() {
    if (!dirty) return;
    const x = Math.max(0, Math.floor(dirty[0] * k) - 1), y = Math.max(0, Math.floor(dirty[1] * k) - 1), a = Math.min(cv.width, Math.ceil(dirty[2] * k) + 1) - x, b = Math.min(cv.height, Math.ceil(dirty[3] * k) + 1) - y;
    dirty = null;
    if (a <= 0 || b <= 0) return;
    show.clearRect(x, y, a, b); show.drawImage(cv, x, y, a, b, x, y, a, b);
    if (shade) { show.globalCompositeOperation = 'source-atop'; show.drawImage(shade, x, y, a, b, x, y, a, b); show.globalCompositeOperation = 'source-over'; }
  }

  /* ---- the can ---- */
  function makeBrush() {                                           // a few noisy dots, picked at random
    const r = CAPS[cap] * clamp(w / 900, .62, 1), R = Math.ceil(r * 1.7 * k), [cr, cg, cb] = CANS[color][1].match(/\w\w/g).map((x) => parseInt(x, 16));
    brush = Array.from({ length: 6 }, () => {
      const c = document.createElement('canvas'); c.width = c.height = R * 2;
      const x = c.getContext('2d'), im = x.createImageData(R * 2, R * 2);
      for (let i = 0; i < R * R * 4; i++) {
        const d = Math.hypot(i % (R * 2) - R + .5, (i / (R * 2) | 0) - R + .5) / (r * k);
        const p = d < .55 ? .62 : d < 1 ? .62 * ((1 - d) / .45) ** 1.3 + .05 : .05 * Math.max(0, 1 - (d - 1) / .7);
        const a = Math.random() < p + .12 * (d < .8) ? rand(1, .35) : 0;
        im.data.set([cr, cg, cb, a * 255], i * 4);
      }
      x.putImageData(im, 0, 0);
      return c;
    });
    brush.r = r;
  }
  function stamp(x, y, thin) {
    const b = brush[Math.random() * brush.length | 0], R = b.width / k;
    const draw = (c) => c.drawImage(b, x - R / 2, y - R / 2, R, R);
    if (card) {
      g.save(); g.clip(card.outside, 'evenodd'); draw(g); g.restore();
      const c = card.ctx; c.save(); c.translate(-card.x, -card.y); c.clip(card.board, 'evenodd'); draw(c); c.restore();
    } else draw(g);
    touch(x - R * 1.6, y - R * 1.6, x + R * 1.6, y + R * 1.6);
    if (Math.random() < .25) {                                     // spatter
      const a = rand(7), d = brush.r * rand(2.6, 1.2);
      if (!card) { g.fillStyle = CANS[color][1]; g.globalAlpha = .8; g.beginPath(); g.arc(x + Math.cos(a) * d, y + Math.sin(a) * d, rand(1.7, .4), 0, 7); g.fill(); g.globalAlpha = 1; }
    }
    if (!card && !thin) {                                          // too much in one place, and it runs
      const c = (y / CELL | 0) * gw + (x / CELL | 0);
      heavy[c] += 1;
      if (heavy[c] > 9 && Math.random() < .10) {
        heavy[c] = 3;
        drips.push({ x: x + rand(.5, -.5) * brush.r, y: y + brush.r * .5, left: rand(26, 6) + rand() ** 3 * h * .28, v: rand(1.5, .5), r: rand(1, .55) * clamp(brush.r * .16, 1.3, 3.6), c: CANS[color][1] });
      }
    }
    judge(x, y);
  }
  function lineTo(p) {
    const d = from ? Math.hypot(p[0] - from[0], p[1] - from[1]) : 0, step = brush.r * .3, n = Math.min(400, Math.floor(d / step));
    for (let i = 1; i <= n; i++) stamp(from[0] + (p[0] - from[0]) * i / n, from[1] + (p[1] - from[1]) * i / n, n > 5);
    if (!n) stamp(p[0], p[1]);
    from = p;
  }
  function drip(d) {
    const v = Math.min(d.left, d.v * (d.left > 14 ? 1 : .4));
    g.strokeStyle = d.c; g.lineWidth = d.r * 2; g.lineCap = 'round';
    g.beginPath(); g.moveTo(d.x, d.y); g.lineTo(d.x, d.y + v); g.stroke();
    touch(d.x - 9, d.y - 9, d.x + 9, d.y + v + 9);
    d.y += v; d.left -= Math.max(v, .1);
    return d.left > 0 && d.y < h + 9;
  }

  /* ---- the chalk ---- */
  const wall = ([x, y]) => [cx + x * u, cy + y * u];
  function chalk() {
    const s = $('chalk');
    s.setAttribute('viewBox', `0 0 ${w} ${h}`);
    s.replaceChildren(...STROKES.flatMap((f, i) => {
      const p = document.createElementNS(NS, 'path'), t = document.createElementNS(NS, 'text');
      p.setAttribute('d', 'M' + Array.from({ length: i < 2 ? 49 : 2 }, (_, j) => wall(f(j / (i < 2 ? 48 : 1))).map((v) => v.toFixed(1)).join(' ')).join('L'));
      const [x, y] = wall(LABEL[i]); t.setAttribute('x', x); t.setAttribute('y', y + 8); t.textContent = i + 1;
      return [p, t];
    }));
    fresh();
  }
  function fresh() {
    pts = STROKES.flatMap((f, i) => Array.from({ length: COUNT[i] }, (_, j) => ({ p: wall(f((j + .5) / COUNT[i])), i, hit: false })));
    start = stamps = stray = 0; helped = finished = false;
    $('chalk').classList.remove('done');
    for (const n of $('chalk').children) n.classList.remove('got');
  }
  function judge(x, y) {
    if (finished) return;
    start ||= performance.now();
    stamps++;
    let near = 1e9;
    for (const q of pts) {
      const d = Math.hypot(q.p[0] - x, q.p[1] - y);
      near = Math.min(near, d);
      if (!q.hit && d < brush.r * .6 + u * .45) {
        q.hit = true;
        if (pts.every((o) => o.i !== q.i || o.hit)) { $('chalk').children[q.i * 2].classList.add('got'); $('chalk').children[q.i * 2 + 1].classList.add('got'); }
      }
    }
    if (near > brush.r * .5 + u * 1.3) stray++;
    if (pts.filter((q) => q.hit).length >= pts.length * .95) done();
  }
  function done() {
    finished = true;
    const secs = (performance.now() - start) / 1000, wild = stray / stamps;
    $('chalk').classList.add('done');
    if (night) {
      let best = null;
      try { best = +localStorage.getItem('anarchy-a-night') || null; if (!best || secs < best) localStorage.setItem('anarchy-a-night', pad2(secs)); } catch { /* private mode */ }
      stopNight();
      return say(`Nobody saw a thing. ${pad2(secs)} seconds.${best && best <= secs ? ` Your best is ${best}.` : best ? ' New personal best.' : ''}`);
    }
    if (helped) return say('That is how it goes. Five strokes. Buff it and do your own.');
    say(`${wild < .03 ? 'Very clean. Do you own a ruler?' : wild < .15 ? 'That is a Circle-A, and nobody approved it.' : wild < .4 ? 'Loud, crooked, correct.' : 'Mostly overspray. The good ones are.'} ${pad2(secs)} seconds.`);
  }

  /* ---- the frame loop only runs while something moves ---- */
  function wake() { if (!raf) raf = requestAnimationFrame(tick); }
  function tick(t) {
    raf = 0;
    if (down && at) lineTo(at);
    if (auto) stepAuto(t);
    if (buff) stepBuff(t);
    if (night) stepNight(t);
    if (!buff) drips = drips.filter(drip);
    flush();
    if (down || auto || buff || night || drips.length) wake();
  }

  /* ---- show me ---- */
  function stepAuto(t) {
    auto.t0 ??= t;
    const e = (t - auto.t0) / 1000 / .72, i = Math.floor(e);
    if (i !== auto.i) { auto.i = i; from = null; }
    if (i >= 5) { auto = null; hiss(0); if (!finished) done(); return; }
    const last = auto.e ?? 0;
    for (let q = Math.max(last, i); q <= e; q += .02) lineTo(wall(STROKES[i](Math.min(1, (q - i) * 1.15))).map((v) => v + rand(1.5, -1.5)));
    auto.e = e;
  }

  /* ---- the city ---- */
  function stepBuff(t) {
    buff.t0 ??= t;
    const R = u * 9.6, lanes = 5, lw = R * 2 / lanes, p = Math.min(lanes, (t - buff.t0) / 1000 / .42), roll = $('roller');
    while (buff.done < p) {
      const i = Math.floor(buff.done), end = Math.min(p, i + 1), y = (q) => cy - R + (i & 1 ? 1 - (q - i) : q - i) * R * 2, a = Math.min(y(buff.done), y(end)), b = Math.max(y(buff.done), y(end));
      g.fillStyle = buff.c; g.globalAlpha = .96;
      g.fillRect(cx - R + i * lw - 2, a - 3, lw + 4, b - a + 6);
      g.globalAlpha = .5;
      for (let q = a; q < b; q += 3) { g.fillRect(cx - R + i * lw - rand(9), q, 8, 3); g.fillRect(cx - R + i * lw + lw, q, rand(9), 3); }
      g.globalAlpha = 1;
      touch(cx - R + i * lw - 12, a - 6, cx - R + i * lw + lw + 12, b + 6);
      roll.style.transform = `translate(${cx - R + i * lw}px, ${y(end) - 15}px)`;
      buff.done = end;
    }
    if (p >= lanes) {
      buff = null; roll.hidden = true; buffs++; heavy.fill(0); fresh(); $('w-buff').disabled = false;
      say(buffs === 1 ? 'All gone. The wall looks worse now, somehow. Your move.' : `Buffed ${buffs} times. The city has ${['a lot of', 'endless', 'exactly one kind of'][buffs % 3]} grey paint.`);
    }
  }
  function startBuff(why) {
    if (buff) return;
    save(); auto = null; down = false; drips = []; hiss(0); dropCard();
    buff = { done: 0, c: GREYS[buffs % GREYS.length] };
    $('roller').style.width = `${u * 9.6 * 2 / 5}px`; $('roller').hidden = false; $('w-buff').disabled = true;
    say(why || 'The city has arrived.');
    wake();
  }

  /* ---- night shift ---- */
  function startNight() {
    dropCard(); fresh(); auto = null;
    night = { next: performance.now() + 2200, x: null };
    $('night').hidden = false; $('w-night').setAttribute('aria-pressed', 'true');
    $('night').style.setProperty('--x', '-600px');
    say('Finish all five strokes. When the light comes, let go of the can.');
    wake();
  }
  function stopNight() { night = null; $('night').hidden = true; $('w-night').setAttribute('aria-pressed', 'false'); }
  function stepNight(t) {
    const n = night, dt = Math.min(50, t - (n.last ?? t)); n.last = t;
    if (n.x === null) {
      if (t > n.next - 900 && !n.warned) { n.warned = true; if (start) say('Footsteps.'); }
      if (t < n.next) return;
      n.dir = Math.random() < .5 ? 1 : -1; n.x = n.dir > 0 ? -260 : w + 260; n.y = rand(.75, .25) * h; n.v = w / rand(2600, 1500) + .1; n.phase = rand(6);
    }
    n.x += n.dir * n.v * dt;
    const y = n.y + Math.sin(t / 420 + n.phase) * h * .16;
    $('night').style.setProperty('--x', `${n.x}px`); $('night').style.setProperty('--y', `${y}px`);
    if (down && at && ((at[0] - n.x) / 190) ** 2 + ((at[1] - y) / 155) ** 2 < 1) {
      stopNight();
      return startBuff('Busted. Community service: painting over your own work.');
    }
    if (n.dir > 0 ? n.x > w + 300 : n.x < -300) { n.x = null; n.warned = false; n.next = t + rand(3400, 1500); }
  }

  /* ---- the stencil: cardboard with bridges, so the middle of the A does not fall out ---- */
  function holes() {
    const o = [], P = (a, r) => `${(r * Math.cos(a)).toFixed(3)} ${(r * Math.sin(a)).toFixed(3)}`;
    for (let i = 0; i < 4; i++) {
      const a = Math.PI * (i / 2 + .25) + .06, b = a + Math.PI / 2 - .12;
      o.push(`M${P(a, 8.9)}A8.9 8.9 0 0 1 ${P(b, 8.9)}L${P(b, 7.15)}A7.15 7.15 0 0 0 ${P(a, 7.15)}Z`);
    }
    o.push('M-1.9-6.2H-.2L-4.04 5.2L-5.3 3.87Z', 'M1.9-6.2H.2L4.04 5.2L5.3 3.87Z', 'M-2.1.6H2.1L2.6 2.1H-2.6Z');
    return o.join('');
  }
  function placeCard(x, y) {
    const S = u * 23;
    card.x = clamp(x, -S * .5, w - S * .5); card.y = clamp(y, -S * .4, h - S * .5);
    Object.assign($('card').style, { width: `${S}px`, height: `${S}px`, left: `${card.x}px`, top: `${card.y}px` });
    const cut = new Path2D(), sheet = new Path2D(), m = new DOMMatrix([u, 0, 0, u, card.x + S / 2, card.y + S * .53]);
    cut.addPath(new Path2D(holes()), m); sheet.rect(card.x, card.y, S, S);
    card.board = new Path2D(sheet); card.board.addPath(cut);
    card.outside = new Path2D(card.board); card.outside.rect(-99, -99, w + 198, h + 198);
  }
  function holdCard() {
    const S = u * 23, c = $('card-paint');
    c.width = c.height = Math.round(S * k);
    card = { ctx: c.getContext('2d') }; card.ctx.scale(k, k);
    $('card-svg').setAttribute('viewBox', '-11.5 -12.19 23 23');
    $('card-svg').innerHTML = `<path fill="#c39a63" fill-rule="evenodd" d="M-11.5-12.19h23v23h-23z${holes()}"/><path fill="none" stroke="#a37c49" stroke-width=".09" d="M-11.5-3.4h23M-11.5 4.3h23M-3.8-12.19v3M3.9 10.8v-1.6"/>`;
    $('card').classList.remove('away'); $('card').hidden = false; $('w-card').setAttribute('aria-pressed', 'true'); $('chalk').style.visibility = 'hidden';
    placeCard(cx - S / 2, cy - S * .53);
    say('Hold it flat and spray the holes. Press Stencil again to peel it off.');
  }
  function dropCard() {
    if (!card) return;
    card = null; $('card').classList.add('away'); $('w-card').setAttribute('aria-pressed', 'false'); $('chalk').style.visibility = '';
    setTimeout(() => { if (!card) $('card').hidden = true; }, 460);
  }

  /* ---- sound, only if asked ---- */
  let ac, gain, loud = false;
  function hiss(on) { if (loud && gain) gain.gain.setTargetAtTime(on ? .10 : 0, ac.currentTime, on ? .015 : .04); }
  function rattle() {
    if (!loud) return;
    for (let i = 0; i < 6; i++) {
      const o = ac.createOscillator(), v = ac.createGain(), t = ac.currentTime + i * .085 + rand(.02);
      o.type = 'triangle'; o.frequency.value = rand(2600, 1900); v.gain.setValueAtTime(.09, t); v.gain.exponentialRampToValueAtTime(.0008, t + .05);
      o.connect(v).connect(ac.destination); o.start(t); o.stop(t + .06);
    }
  }
  function sound() {
    loud = !loud; $('w-sound').setAttribute('aria-pressed', loud);
    if (!loud) { if (gain) gain.gain.value = 0; return; }
    if (!ac) {
      ac = new AudioContext(); gain = ac.createGain(); gain.gain.value = 0;
      const b = ac.createBuffer(1, ac.sampleRate * 2, ac.sampleRate), d = b.getChannelData(0), s = ac.createBufferSource(), f = ac.createBiquadFilter();
      for (let i = 0; i < d.length; i++) d[i] = rand(1, -1);
      f.type = 'bandpass'; f.frequency.value = 6200; f.Q.value = .6; s.buffer = b; s.loop = true;
      s.connect(f).connect(gain).connect(ac.destination); s.start();
    }
    ac.resume(); rattle();
  }

  /* ---- undo, save, resize ---- */
  const copy = () => { const c = document.createElement('canvas'); c.width = cv.width; c.height = cv.height; c.getContext('2d').drawImage(cv, 0, 0); return c; };
  function save() { undo.push(copy()); if (undo.length > 6) undo.shift(); $('w-undo').disabled = false; }
  function put(c, dx = 0) { g.save(); g.setTransform(1, 0, 0, 1, 0, 0); g.clearRect(0, 0, cv.width, cv.height); g.drawImage(c, dx, 0); g.restore(); touch(0, 0, w, h); }

  async function photo() {
    await bricks.decode(); flush();
    const out = document.createElement('canvas'); out.width = cv.width; out.height = cv.height;
    const x = out.getContext('2d');
    tiles(x); x.drawImage(view, 0, 0);
    const a = document.createElement('a'); a.download = 'my-wall.png'; a.href = out.toDataURL('image/png'); a.click();
    say('Photo saved. The wall never happened.');
  }

  function size() {
    const nw = box.clientWidth, nh = box.clientHeight;
    if (nw === w && nh === h) return;
    const old = w ? copy() : null, ow = w;
    w = nw; h = nh; k = Math.min(devicePixelRatio || 1, 2, Math.sqrt(5e6 / (w * h)));
    cv.width = view.width = Math.round(w * k); cv.height = view.height = Math.round(h * k); g.setTransform(k, 0, 0, k, 0, 0);
    if (old) put(old, Math.round((w - ow) / 2 * k));
    undo = []; $('w-undo').disabled = true;
    u = Math.min((h - 122) / 19.6, w * .46 / 9.4); cx = w / 2; cy = (h + 8) / 2;
    gw = Math.ceil(w / CELL) + 1; heavy = new Float32Array(gw * (Math.ceil(h / CELL) + 1));
    if (card) dropCard();
    drips = []; auto = null; chalk(); makeBrush(); makeShade();
  }

  /* ---- hands ---- */
  const where = (e) => { const r = view.getBoundingClientRect(); return [clamp(e.clientX - r.left, 0, w - 1), clamp(e.clientY - r.top, 0, h - 1)]; };
  view.addEventListener('pointerdown', (e) => {
    if (buff || e.button) return;
    e.preventDefault(); view.setPointerCapture(e.pointerId); auto = null; save();
    if (finished && !night && !card) $('w-say').textContent = 'Freestyle. Nobody is counting.';
    down = true; at = where(e); from = null; hiss(1); wake();
  });
  view.addEventListener('pointermove', (e) => { if (down) for (const ev of e.getCoalescedEvents?.() ?? [e]) { at = where(ev); lineTo(at); } });
  for (const x of ['pointerup', 'pointercancel', 'lostpointercapture']) view.addEventListener(x, () => { down = false; from = null; hiss(0); });

  CANS.forEach(([name, c], i) => {
    const b = document.createElement('button');
    b.type = 'button'; b.setAttribute('aria-label', name); b.setAttribute('aria-pressed', i === color); b.title = name;
    b.innerHTML = `<svg viewBox="0 0 40 92" aria-hidden="true"><rect x="14" y="2" width="12" height="11" rx="2" fill="${c}"/><rect x="15.5" y="5" width="3" height="2.5" fill="#000" opacity=".6"/><path d="M8 22q0-9 12-9t12 9z" fill="#d5d8db"/><rect x="4" y="21" width="32" height="69" rx="3" fill="#dfe1e3"/><rect x="4" y="33" width="32" height="44" fill="${c}"/><circle cx="20" cy="55" r="9" fill="none" stroke="${i === 2 ? '#fff' : '#161514'}" stroke-width="2.2"/><path d="M14.5 62.5L20 45.5L25.5 62.5M15.5 57.5h9" fill="none" stroke="${i === 2 ? '#fff' : '#161514'}" stroke-width="2.2"/><rect x="4" y="21" width="7" height="69" rx="3" fill="#fff" opacity=".35"/><rect x="29" y="21" width="7" height="69" rx="3" fill="#000" opacity=".22"/></svg>`;
    b.onclick = () => { color = i; [...$('cans').children].forEach((n, j) => n.setAttribute('aria-pressed', j === i)); makeBrush(); rattle(); };
    $('cans').append(b);
  });
  [...$('caps').children].forEach((b, i) => { b.onclick = () => { cap = i; [...$('caps').children].forEach((n, j) => n.setAttribute('aria-pressed', j === i)); makeBrush(); }; });
  $('w-card').onclick = () => { if (buff || night) return; if (card) { dropCard(); say('Crisp.'); } else holdCard(); };
  $('w-auto').onclick = () => { if (buff || night) return; dropCard(); save(); fresh(); helped = true; auto = { i: -1 }; hiss(1); say('Over the top, back underneath, up the leg, down the leg, across.'); wake(); };
  $('w-undo').onclick = () => { if (buff || !undo.length) return; auto = null; drips = []; hiss(0); put(undo.pop()); $('w-undo').disabled = !undo.length; if (!night) { fresh(); say('That never happened.'); } };
  $('w-buff').onclick = () => { if (night) stopNight(); startBuff(); };
  $('w-night').onclick = () => { if (buff) return; if (night) { stopNight(); say('Gone home.'); } else startNight(); };
  $('w-sound').onclick = sound;
  $('w-save').onclick = photo;
  {
    const m = $('card-move'); let grab = null;
    m.addEventListener('pointerdown', (e) => { grab = [e.clientX - card.x, e.clientY - card.y]; m.setPointerCapture(e.pointerId); });
    m.addEventListener('pointermove', (e) => { if (grab && card) placeCard(e.clientX - grab[0], e.clientY - grab[1]); });
    for (const x of ['pointerup', 'pointercancel']) m.addEventListener(x, () => { grab = null; });
    m.addEventListener('keydown', (e) => { const d = { ArrowLeft: [-12, 0], ArrowRight: [12, 0], ArrowUp: [0, -12], ArrowDown: [0, 12] }[e.key]; if (d && card) { e.preventDefault(); placeCard(card.x + d[0], card.y + d[1]); } });
  }
  document.addEventListener('visibilitychange', () => { if (document.hidden) { down = false; hiss(0); if (night) { stopNight(); say('Gone home.'); } } });
  bricks.onload = makeShade; bricks.src = 'bricks.webp';
  new ResizeObserver(size).observe(box);
  size();
}
