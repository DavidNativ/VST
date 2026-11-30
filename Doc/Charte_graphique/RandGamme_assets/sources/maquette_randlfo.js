// Code de la maquette RandLFO : générateurs de fonds (vagues, contours, points, taches, attracteurs
// de Lorenz / Rössler / Aizawa, versions psy) et courbe du LFO. Référence pour un portage C++.

class Component extends DCLogic {
  rng(seed) {
    let a = (seed * 2654435761) >>> 0;
    return () => { a = (a + 0x6D2B79F5) | 0; let t = Math.imul(a ^ (a >>> 15), 1 | a); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
  }
  pol(c, r, deg) { const a = (deg - 90) * Math.PI / 180; return [c + r * Math.cos(a), c + r * Math.sin(a)]; }
  arc(c, r, a0, a1) {
    if (a1 < a0) { const t = a0; a0 = a1; a1 = t; }
    if (a1 - a0 < 0.5) a1 = a0 + 0.5;
    const p = this.pol(c, r, a0), q = this.pol(c, r, a1);
    return 'M' + p[0].toFixed(2) + ' ' + p[1].toFixed(2) + ' A' + r + ' ' + r + ' 0 ' + (a1 - a0 > 180 ? 1 : 0) + ' 1 ' + q[0].toFixed(2) + ' ' + q[1].toFixed(2);
  }
  knob(label, val, n, B, ac, bip) {
    const C = Math.round(B * 0.7), o = (B - C) / 2, c = B / 2, r = B / 2 - 2, ang = -135 + 270 * n;
    return {
      label, val, b: B, vb: '0 0 ' + B + ' ' + B, ac,
      box: 'position: relative; width: ' + B + 'px; height: ' + B + 'px',
      track: this.arc(c, r, -135, 135),
      arc: bip ? this.arc(c, r, 0, ang) : this.arc(c, r, -135, ang),
      glow: 'filter: drop-shadow(0 0 3px ' + ac + ')',
      cap: 'position: absolute; left: ' + o + 'px; top: ' + o + 'px; width: ' + C + 'px; height: ' + C + 'px; border-radius: 50%; background: radial-gradient(circle at 50% 50%, rgba(0,0,0,0) 56%, rgba(0,0,0,0.45) 100%), radial-gradient(circle at 34% 26%, rgba(255,255,255,0.85) 0, rgba(255,255,255,0) 38%), conic-gradient(from 20deg, #c9ccd1, #6f737a, #e6e8eb, #7c8087, #c9ccd1, #6f737a, #e6e8eb, #7c8087, #c9ccd1); box-shadow: 0 4px 8px rgba(0,0,0,0.75), 0 0 0 3px #19191c, 0 0 0 4px #000, inset 0 1px 1px rgba(255,255,255,0.7)',
      ptr: 'position: absolute; left: ' + o + 'px; top: ' + o + 'px; width: ' + C + 'px; height: ' + C + 'px; transform: rotate(' + ang.toFixed(1) + 'deg)',
      line: 'position: absolute; left: calc(50% - 1.5px); top: ' + Math.round(C * 0.07) + 'px; width: 3px; height: ' + Math.round(C * 0.34) + 'px; border-radius: 2px; background: #111214; box-shadow: 0 1px 0 rgba(255,255,255,0.35)'
    };
  }
  waves(seed, k) {
    const R = this.rng(seed + 11), out = [];
    const ribbons = [
      { y: 400, a1: 150, a2: 70, s: 1, n: 18, op: 1 },
      { y: 150, a1: 90, a2: 50, s: 0.7, n: 11, op: 0.55 }
    ];
    ribbons.forEach((rb) => {
      const p1 = R() * 6.28, p2 = R() * 6.28, p3 = R() * 6.28, p4 = R() * 6.28, f1 = 170 + R() * 60, f2 = 70 + R() * 30;
      for (let i = -rb.n; i <= rb.n; i++) {
        let d = '';
        for (let x = -10; x <= 1010; x += 15) {
          const sp = (1 + 0.55 * Math.sin(x / 140 + p3)) * rb.s;
          const y = rb.y + rb.a1 * Math.sin(x / f1 + p1) + rb.a2 * Math.sin(x / f2 + p2) + i * 9 * sp + 4 * Math.sin(x / 33 + i * 0.6 + p4);
          d += (d ? ' L' : 'M') + x + ' ' + y.toFixed(1);
        }
        const e = 1 - Math.abs(i) / (rb.n + 1);
        const hot = e > 0.75;
        out.push({ d, c: hot ? '#ff5a24' : (e > 0.4 ? '#e2261a' : '#8f0e08'), sw: 3.4, o: (Math.pow(e, 1.2) * rb.op * k).toFixed(3) });
      }
    });
    return out;
  }
  topo(seed, k, psy) {
    const R = this.rng(seed + 29), out = [];
    const pal = ['#ff2bd6', '#35e0ff', '#2b18c9', '#ff8be6', '#7a2cff'];
    const n = psy ? 9 : 8;
    for (let c = 0; c < n; c++) {
      const cx = R() * 1000, cy = R() * 700, p1 = R() * 6.28, p2 = R() * 6.28, rings = psy ? 7 : 9, st = psy ? 22 : 17, sx = 1 + R() * 0.6;
      for (let j = rings; j >= 1; j--) {
        const r = 10 + j * st; let d = '';
        for (let i = 0; i <= 64; i++) {
          const a = i / 64 * 6.2832;
          const rr = r * (1 + 0.2 * Math.sin(3 * a + p1) + 0.1 * Math.sin(5 * a + p2 + j * 0.25) + 0.05 * Math.sin(2 * a + j));
          d += (d ? ' L' : 'M') + (cx + rr * Math.cos(a) * sx).toFixed(1) + ' ' + (cy + rr * Math.sin(a)).toFixed(1);
        }
        d += ' Z';
        if (psy) out.push({ d, f: pal[(j + c) % 5], fo: (0.95 * k).toFixed(2), c: j % 3 === 0 ? '#ffe14a' : '#1a0b5e', sw: j % 3 === 0 ? 2.2 : 1.2, o: (0.9 * k).toFixed(2) });
        else {
          const o = (0.35 + 0.65 * (j / rings)) * k;
          out.push({ d, f: 'none', fo: 0, c: '#1e5bff', sw: 9, o: (o * 0.18).toFixed(3) });
          out.push({ d, f: 'none', fo: 0, c: j % 2 ? '#3d8bff' : '#62a8ff', sw: 2.4, o: o.toFixed(3) });
        }
      }
    }
    return out;
  }
  splat(seed, k) {
    const R = this.rng(seed + 41), out = [], pal = ['#c13cff', '#ff3fcf', '#3a2bd6', '#2ec8ff', '#9a6bff', '#e7ff6a'];
    for (let i = 0; i < 70; i++) {
      const x = R() * 1000, y = R() * 700, r = 20 + R() * 90; let d = '';
      for (let a = 0; a <= 24; a++) { const t = a / 24 * 6.2832, rr = r * (0.6 + 0.5 * R()); d += (d ? ' L' : 'M') + (x + rr * Math.cos(t)).toFixed(1) + ' ' + (y + rr * Math.sin(t)).toFixed(1); }
      out.push({ d: d + ' Z', f: pal[Math.floor(R() * 6)], fo: (0.55 * k).toFixed(2), c: 'none', sw: 0, o: 0 });
    }
    return out;
  }
  points(seed, k) {
    const R = this.rng(seed + 53), out = [], p1 = R() * 6.28, p2 = R() * 6.28, cx = 380 + R() * 240, cy = 260 + R() * 180;
    for (let y = 8; y < 700; y += 20) for (let x = 8 + ((y / 20) % 2) * 10; x < 1000; x += 20) {
      const v = 0.5 + 0.5 * Math.sin(x / 55 + 2.2 * Math.sin(y / 70 + p1) + p2);
      const dd = Math.hypot((x - cx) / 1.5, y - cy), g = Math.exp(-dd / 230);
      const b = Math.pow(v, 3) * (0.35 + 0.65 * g) + 0.5 * g * g;
      if (b < 0.08) continue;
      const warm = g > 0.45 ? (R() < 0.6 ? '#ffb05a' : '#ff6a2a') : (R() < 0.5 ? '#dff4ff' : '#7fd6ff');
      out.push({ x, y, r: (0.8 + 2.6 * b).toFixed(2), c: warm, o: (Math.min(1, b) * k).toFixed(2) });
    }
    return out;
  }
  scratches(seed, col) {
    const R = this.rng(seed + 67), lines = [], specks = [];
    for (let c = 0; c < 7; c++) {
      const cx = R() * 1000, cy = R() * 700, n = 2 + Math.floor(R() * 5);
      for (let i = 0; i < n; i++) {
        const a = R() * 3.14, l = 60 + R() * 380, ox = (R() - 0.5) * 40, oy = (R() - 0.5) * 40;
        lines.push({ d: 'M' + (cx + ox - Math.cos(a) * l / 2).toFixed(1) + ' ' + (cy + oy - Math.sin(a) * l / 2).toFixed(1) + ' L' + (cx + ox + Math.cos(a) * l / 2).toFixed(1) + ' ' + (cy + oy + Math.sin(a) * l / 2).toFixed(1), f: 'none', fo: 0, c: col, sw: (0.6 + R() * 1.4).toFixed(2), o: 0.35 });
      }
    }
    for (let i = 0; i < 260; i++) specks.push({ x: (R() * 1000).toFixed(1), y: (R() * 700).toFixed(1), r: (0.5 + R() * 1.3).toFixed(2), c: col, o: 0.4 });
    return { lines, specks };
  }
  attractor(kind, seed) {
    const R = this.rng(seed + 83);
    const P = {
      lorenz: { f: (x, y, z) => [10 * (y - x), x * (28 - z) - y, x * y - 8 / 3 * z], dt: 0.005, s0: [1, 1, 20], sp: 2, proj: (x, y, z, c, sn) => [x * c + y * sn, -z] },
      rossler: { f: (x, y, z) => [-y - z, x + 0.2 * y, 0.2 + z * (x - 5.7)], dt: 0.02, s0: [1, 1, 0], sp: 1.5, proj: (x, y, z, c, sn) => [x * c + y * sn, -(y * 0.75 + z * 0.45)] },
      aizawa: { f: (x, y, z) => [(z - 0.7) * x - 3.5 * y, 3.5 * x + (z - 0.7) * y, 0.6 + 0.95 * z - z * z * z / 3 - (x * x + y * y) * (1 + 0.25 * z) + 0.1 * z * x * x * x], dt: 0.01, s0: [0.1, 0, 0], sp: 0.3, proj: (x, y, z, c, sn) => [x * c + y * sn, -(z * 0.95 + (y * c - x * sn) * 0.35)] }
    }[kind] || null;
    const ang = (R() - 0.5) * 0.9, c = Math.cos(ang), sn = Math.sin(ang), strands = [];
    for (let k = 0; k < 16; k++) {
      let x = P.s0[0] + (R() - 0.5) * P.sp, y = P.s0[1] + (R() - 0.5) * P.sp, z = P.s0[2] + (R() - 0.5) * P.sp;
      const pts = [], steps = 3800 + Math.floor(R() * 1400);
      for (let i = 0; i < steps; i++) {
        const h = P.dt, a = P.f(x, y, z), b = P.f(x + a[0] * h / 2, y + a[1] * h / 2, z + a[2] * h / 2), d = P.f(x + b[0] * h / 2, y + b[1] * h / 2, z + b[2] * h / 2), e = P.f(x + d[0] * h, y + d[1] * h, z + d[2] * h);
        x += h / 6 * (a[0] + 2 * b[0] + 2 * d[0] + e[0]); y += h / 6 * (a[1] + 2 * b[1] + 2 * d[1] + e[1]); z += h / 6 * (a[2] + 2 * b[2] + 2 * d[2] + e[2]);
        if (i > 600 && i % 5 === 0) pts.push(P.proj(x, y, z, c, sn));
      }
      strands.push(pts);
    }
    return { strands, R };
  }
  fitPts(strands, W, H, zoom, ox, oy) {
    let x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
    strands.forEach((st) => st.forEach((p) => { if (p[0] < x0) x0 = p[0]; if (p[0] > x1) x1 = p[0]; if (p[1] < y0) y0 = p[1]; if (p[1] > y1) y1 = p[1]; }));
    const sc = Math.min(W / (x1 - x0), H / (y1 - y0)) * zoom, cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    return strands.map((st) => st.map((p) => [(W / 2 + ox + (p[0] - cx) * sc).toFixed(1), (H / 2 + oy + (p[1] - cy) * sc).toFixed(1)]));
  }
  fitPaths(strands, W, H, zoom, ox, oy) {
    let x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
    strands.forEach((st) => st.forEach((p) => { if (p[0] < x0) x0 = p[0]; if (p[0] > x1) x1 = p[0]; if (p[1] < y0) y0 = p[1]; if (p[1] > y1) y1 = p[1]; }));
    const sc = Math.min(W / (x1 - x0), H / (y1 - y0)) * zoom, cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
    return strands.map((st) => st.map((p, i) => (i ? 'L' : 'M') + (W / 2 + ox + (p[0] - cx) * sc).toFixed(1) + ' ' + (H / 2 + oy + (p[1] - cy) * sc).toFixed(1)).join(' '));
  }
  chaos(kind, seed, k, psy) {
    if (psy && psy !== 'non') return this.chaosPsy(kind, seed, k, psy);
    const pal = { lorenz: ['#1d4fd8', '#2f86e8', '#47b4f0', '#8fe0ff', '#3a6bff'], rossler: ['#e0303f', '#ff6b6b', '#f4f1ee', '#b8202e', '#ff9a9a'], aizawa: ['#2bb89a', '#5fe0c0', '#a9f0dc', '#e9e0c4', '#1f8f7a'] }[kind];
    const A = this.attractor(kind, seed), R = A.R, zoom = { lorenz: 1.45, rossler: 1.25, aizawa: 1.2 }[kind];
    const ds = this.fitPaths(A.strands, 1000, 700, zoom, (R() - 0.5) * 160, (R() - 0.5) * 80), out = [];
    ds.forEach((d, i) => {
      const col = pal[Math.floor(R() * pal.length)];
      if (i < 3) out.push({ d, f: 'none', fo: 0, c: col, sw: 5, o: (0.12 * k).toFixed(3) });
      out.push({ d, f: 'none', fo: 0, c: col, sw: (0.7 + R() * 1.1).toFixed(2), o: ((0.4 + 0.55 * R()) * k).toFixed(3) });
    });
    return out;
  }
  chaosPsy(kind, seed, k, psy) {
    const A = this.attractor(kind, seed), R = A.R, zoom = { lorenz: 1.45, rossler: 1.25, aizawa: 1.2 }[kind];
    const pts = this.fitPts(A.strands, 1000, 700, zoom, (R() - 0.5) * 160, (R() - 0.5) * 80);
    let out = [];
    const line = (ps) => ps.map((q, i) => (i ? 'L' : 'M') + q[0] + ' ' + q[1]).join(' ');
    if (psy === 'arcenciel') {
      pts.forEach((st, si) => {
        const h0 = R() * 360, w = (0.9 + R() * 1.2).toFixed(2), o = ((0.55 + 0.4 * R()) * k).toFixed(3);
        for (let j = 0; j + 1 < st.length; j += 36) {
          const ch = st.slice(j, j + 37), hue = (h0 + j * 0.9) % 360;
          if (si < 4) out.push({ d: line(ch), f: 'none', fo: 0, c: 'hsl(' + hue.toFixed(0) + ', 100%, 60%)', sw: 6, o: (0.13 * k).toFixed(3) });
          out.push({ d: line(ch), f: 'none', fo: 0, c: 'hsl(' + hue.toFixed(0) + ', 100%, 64%)', sw: w, o });
        }
      });
      return out;
    }
    const neon = ['#ff2bd6', '#35e0ff', '#b44bff', '#ffe14a', '#ff8be6'], light = ['#f6f2ff', '#35e0ff', '#ffe14a', '#ff8be6', '#c9a6ff'];
    if (psy === 'taches') out = this.splat(seed, k * 0.5);
    const pal = psy === 'taches' ? light : neon;
    pts.forEach((st, i) => {
      const col = pal[Math.floor(R() * pal.length)], d = line(st);
      if (i < (psy === 'neon' ? 7 : 3)) out.push({ d, f: 'none', fo: 0, c: col, sw: 7, o: (0.14 * k).toFixed(3) });
      out.push({ d, f: 'none', fo: 0, c: col, sw: (0.8 + R() * 1.2).toFixed(2), o: ((0.5 + 0.45 * R()) * k).toFixed(3) });
    });
    return out;
  }
  glyph(kind, seed) {
    const A = this.attractor(kind, seed);
    return this.fitPaths([A.strands[0].slice(0, 260)], 110, 44, 0.92, 0, 0)[0];
  }
  curve(seed) {
    const R = this.rng(seed + 3), W = 566, H = 176, mid = 88;
    const weights = [70, 45, 30, 20, 55, 15], tot = weights.reduce((a, b) => a + b, 0);
    const ev = []; let t = -3.6;
    while (t < 1.2) {
      const dur = 0.12 + 0.78 * Math.pow(R(), 1.6);
      let u = R() * tot, sh = 0; while (u > weights[sh]) { u -= weights[sh]; sh++; }
      const hold = []; for (let i = 0; i < 40; i++) hold.push(R() * 2 - 1);
      ev.push({ t0: t, t1: t + dur, sh, amp: 0.2 + 0.7 * R(), f: 1.2 + 2.6 * R(), hold });
      t += dur;
    }
    const val = (tt) => {
      const e = ev.find((x) => tt >= x.t0 && tt < x.t1) || ev[ev.length - 1];
      const p = (tt - e.t0) * e.f, fr = p - Math.floor(p);
      let v = 0;
      if (e.sh === 0) v = Math.sin(2 * Math.PI * p);
      else if (e.sh === 1) v = 1 - 4 * Math.abs(fr - 0.5);
      else if (e.sh === 2) v = 2 * fr - 1;
      else if (e.sh === 3) v = fr < 0.5 ? 1 : -1;
      else if (e.sh === 4) v = e.hold[Math.floor(p) % 40];
      return v * e.amp;
    };
    let past = '', fut = '';
    for (let i = 0; i <= 400; i++) {
      const tt = -3 + 4 * i / 400, x = (W * i / 400).toFixed(1), y = (mid - val(tt) * 70).toFixed(1);
      if (tt <= 0.0001) past += (past ? ' L' : 'M') + x + ' ' + y;
      if (tt >= -0.0001) fut += (fut ? ' L' : 'M') + x + ' ' + y;
    }
    const ticks = ev.filter((e) => e.t0 > -3 && e.t0 < 1).map((e) => ({ x: ((e.t0 + 3) / 4 * W).toFixed(1) }));
    return { past, fut, ticks };
  }
  renderVals() {
    const seed = this.state.seed ?? this.props.graine ?? 427;
    const theme = this.props.theme ?? 'vagues';
    const attr = this.props.attracteur ?? 'lorenz';
    const TA = { lorenz: ['#5cc8ff', '#1f6fd6', '#141414'], rossler: ['#ff6b78', '#c8283c', '#141414'], aizawa: ['#5fe0c0', '#1b9a82', '#141414'] }[attr];
    const psy = this.props.psy ?? 'non';
    const TP = { neon: ['#3fe9ff', '#d61fb0', '#10051f'], taches: ['#3fe9ff', '#d61fb0', '#2a0c55'], arcenciel: ['#ffe14a', '#d61fb0', '#0b0612'] }[psy];
    const TH = { attracteur: TP || TA, vagues: ['#3fd8f2', '#c2321b', '#070707'], contours: ['#5fb0ff', '#1f5cff', '#03040a'], points: ['#8fe3ff', '#e0702a', '#050505'], psyche: ['#3fe9ff', '#d61fb0', '#4b14b8'] }[theme] || ['#3fd8f2', '#c2321b', '#070707'];
    const ac = this.props.accent ?? TH[0];
    const fond = this.props.fond ?? 0.9;
    let shapes = [], dots = [];
    if (theme === 'contours') shapes = this.topo(seed, fond, false);
    else if (theme === 'points') dots = this.points(seed, fond);
    else if (theme === 'attracteur') shapes = this.chaos(attr, seed, fond, psy);
    else if (theme === 'psyche') shapes = this.splat(seed, fond).concat(this.topo(seed, fond, true));
    else shapes = this.waves(seed, fond).map((w) => ({ d: w.d, f: 'none', fo: 0, c: w.c, sw: w.sw, o: w.o }));
    if (this.props.rayures) { const sc = this.scratches(seed, theme === 'psyche' ? '#0a0612' : '#f2eee8'); shapes = shapes.concat(sc.lines); dots = dots.concat(sc.specks); }
    const cv = this.curve(seed);
    const grid = []; for (let i = 1; i < 8; i++) grid.push({ x: (566 * i / 8).toFixed(1), o: i % 2 === 0 ? 0.09 : 0.04 });
    const K = (l, v, n, bip) => this.knob(l, v, n, 62, ac, bip), S = (l, v, n, bip) => this.knob(l, v, n, 40, ac, bip);
    const icons = ['M1 7 C4 -1 9 -1 13 7 S22 15 25 7', 'M1 12 L7 2 L13 12 L19 2 L25 12', 'M1 12 L12 2 L12 12 L24 2 L24 12', 'M1 12 L1 2 L9 2 L9 12 L17 12 L17 2 L25 2', 'M1 9 L5 9 L5 3 L10 3 L10 11 L15 11 L15 5 L20 5 L20 8 L25 8', 'M1 7 L25 7'];
    const wl = [['SINUS', 70], ['TRI', 45], ['RAMPE', 30], ['CARRÉ', 20], ['ALÉA', 55], ['SILENCE', 15]];
    return {
      accent: ac,
      seedTxt: String(seed).padStart(4, '0'),
      reseed: () => this.setState({ seed: (seed * 7919 + 1013) % 10000 }),
      bg: TH[2], shapes, dots,
      poster: (this.props.entete ?? 'sombre') === 'affiche',
      glyph: (this.props.entete ?? 'sombre') === 'affiche' ? this.glyph(theme === 'attracteur' ? attr : 'lorenz', seed) : '',
      hdrStyle: (this.props.entete ?? 'sombre') === 'affiche' ? 'height: 64px; box-sizing: border-box; display: flex; align-items: center; justify-content: space-between; padding: 0 12px 0 18px; background: #e9e8e5; border-radius: 8px; box-shadow: 0 10px 30px rgba(0,0,0,0.45)' : 'height: 56px; display: flex; align-items: center; justify-content: space-between; padding: 0 6px',
      ttlBlock: (this.props.entete ?? 'sombre') === 'affiche' ? 'display: flex; flex-direction: column; gap: 3px; border-bottom: 1.5px solid #141414; padding-bottom: 4px; min-width: 300px' : 'display: flex; align-items: baseline; gap: 14px',
      ttlStyle: (this.props.entete ?? 'sombre') === 'affiche' ? 'font-weight: 800; font-size: 28px; letter-spacing: 0.06em; line-height: 1; color: #141414' : 'font-weight: 800; font-size: 38px; letter-spacing: 0.08em; line-height: 1; text-shadow: 0 2px 12px rgba(0,0,0,0.8)',
      subStyle: (this.props.entete ?? 'sombre') === 'affiche' ? 'font-weight: 600; font-size: 12px; letter-spacing: 0.18em; color: #3a3a3a; text-transform: uppercase' : 'font-weight: 500; font-size: 14px; letter-spacing: 0.18em; color: #e4ded6; text-transform: uppercase; text-shadow: 0 1px 6px rgba(0,0,0,0.9)',
      resetStyle: 'height: 34px; padding: 0 16px; border-radius: 6px; border: 1px solid rgba(0,0,0,0.5); background: ' + TH[1] + '; color: #ffffff; font: 600 13px \'Barlow Condensed\', sans-serif; letter-spacing: 0.18em; box-shadow: inset 0 1px 0 rgba(255,255,255,0.25), 0 0 14px ' + TH[1] + '80; cursor: pointer',
      past: cv.past, future: cv.fut, ticks: cv.ticks, grid, nowX: 424.5,
      forme: [K('FRÉQ.', '2,4 Hz', 0.42), K('AMP MIN', '20 %', 0.2), K('AMP MAX', '90 %', 0.9), K('LISSAGE', '35 %', 0.35), K('RAPPEL', '50 %', 0.5), K('DÉPART', '0°', 0)],
      temps: [K('DURÉE MIN', '120 ms', 0.15), K('DURÉE MAX', '900 ms', 0.55), K('DISTRIB.', '0,35', 0.35), K('AVANCE', '0,5 s', 0.5)],
      weights: wl.map((w, i) => ({ label: w[0], icon: icons[i],
        fill: 'position: absolute; left: 0; bottom: 0; width: 8px; height: ' + Math.round(62 * w[1] / 100) + 'px; border-radius: 4px; background: ' + ac + '; box-shadow: 0 0 6px ' + ac,
        thumb: 'position: absolute; left: -7px; bottom: ' + (Math.round(62 * w[1] / 100) - 5) + 'px; width: 22px; height: 10px; border-radius: 3px; background: linear-gradient(#e6e8eb, #7c8087); box-shadow: 0 2px 4px rgba(0,0,0,0.8)' })),
      slots: [
        { n: '1', target: 'Auto Filter · Freq', tc: '#ece9e4', knobs: [S('PROF.', '+60 %', 0.8, true), S('OFFSET', '50 %', 0.5), S('MIN', '0 %', 0), S('MAX', '100 %', 1)] },
        { n: '2', target: 'Non assigné', tc: '#8e8b86', knobs: [S('PROF.', '−25 %', 0.375, true), S('OFFSET', '30 %', 0.3), S('MIN', '10 %', 0.1), S('MAX', '70 %', 0.7)] },
        { n: '3', target: 'Non assigné', tc: '#8e8b86', knobs: [S('PROF.', '0 %', 0.5, true), S('OFFSET', '50 %', 0.5), S('MIN', '0 %', 0), S('MAX', '100 %', 1)] }
      ]
    };
  }
}
