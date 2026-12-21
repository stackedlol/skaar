// skaar.lol: the lab behind the page. GPLv2 or later.
// A tiny software renderer drawn in 4x4 ordered dither, the same look as surf's own frames.
// Each line of the list is a specimen: hover or tap it to load it, click the scene to poke it, or press 1-4.

const canvas = document.getElementById('lab');
const ctx = canvas.getContext('2d');
const figEl = document.getElementById('fig');
const readoutEl = document.getElementById('readout');
const panel = document.querySelector('.panel');
const mark = document.querySelector('.mark');
const reduceMotion = matchMedia('(prefers-reduced-motion: reduce)').matches;
const verb = matchMedia('(pointer: coarse)').matches ? 'tap' : 'click';

// ---------------------------------------------------------------- pixels

const BAYER = new Float32Array([0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5].map((v) => (v + 0.5) / 16));
const rgba = (r, g, b, a) => ((a << 24) | (b << 16) | (g << 8) | r) >>> 0;
const CREAM = 0;
const GOLD = 1;
const COLORS = [rgba(0xeb, 0xe6, 0xdb, 84), rgba(0xd4, 0xa8, 0x4b, 170)];

let W = 0;
let H = 0;
let F = 1; // focal length in canvas pixels
let F0 = 1; // the same, before a specimen's zoom
let image = null;
let buf = null;
let zbuf = null;

// ---------------------------------------------------------------- triangles for this frame

let T = new Float32Array(9 * 2048);
let TA = new Float32Array(2048); // albedo
let TC = new Uint8Array(2048); // colour index
let nTri = 0;

function tri(ax, ay, az, bx, by, bz, cx, cy, cz, alb, col) {
  if (nTri === TA.length) {
    const t = new Float32Array(T.length * 2); t.set(T); T = t;
    const a = new Float32Array(TA.length * 2); a.set(TA); TA = a;
    const c = new Uint8Array(TC.length * 2); c.set(TC); TC = c;
  }
  const o = nTri * 9;
  T[o] = ax; T[o + 1] = ay; T[o + 2] = az;
  T[o + 3] = bx; T[o + 4] = by; T[o + 5] = bz;
  T[o + 6] = cx; T[o + 7] = cy; T[o + 8] = cz;
  TA[nTri] = alb;
  TC[nTri] = col;
  nTri++;
}

function quad(a, b, c, d, alb = 1, col = CREAM) {
  tri(a[0], a[1], a[2], b[0], b[1], b[2], c[0], c[1], c[2], alb, col);
  tri(a[0], a[1], a[2], c[0], c[1], c[2], d[0], d[1], d[2], alb, col);
}

function box(x0, y0, z0, x1, y1, z1, alb = 1, col = CREAM) {
  const p = (x, y, z) => [x ? x1 : x0, y ? y1 : y0, z ? z1 : z0];
  quad(p(0, 0, 0), p(1, 0, 0), p(1, 1, 0), p(0, 1, 0), alb, col); // front
  quad(p(0, 0, 1), p(0, 1, 1), p(1, 1, 1), p(1, 0, 1), alb, col); // back
  quad(p(0, 0, 0), p(0, 1, 0), p(0, 1, 1), p(0, 0, 1), alb, col); // left
  quad(p(1, 0, 0), p(1, 0, 1), p(1, 1, 1), p(1, 1, 0), alb, col); // right
  quad(p(0, 1, 0), p(1, 1, 0), p(1, 1, 1), p(0, 1, 1), alb, col); // top
  quad(p(0, 0, 0), p(0, 0, 1), p(1, 0, 1), p(1, 0, 0), alb, col); // bottom
}

// A box on its own axes: centre, unit up (u), unit forward (f, perpendicular to u), half sizes across, up, along.
function obox(cx, cy, cz, ux, uy, uz, fx, fy, fz, a, b, d, alb = 1, col = CREAM) {
  const rx = uy * fz - uz * fy, ry = uz * fx - ux * fz, rz = ux * fy - uy * fx;
  const p = (i, j, k) => [cx + rx * a * i + ux * b * j + fx * d * k, cy + ry * a * i + uy * b * j + fy * d * k,
    cz + rz * a * i + uz * b * j + fz * d * k];
  const c = [p(-1, -1, -1), p(1, -1, -1), p(1, 1, -1), p(-1, 1, -1), p(-1, -1, 1), p(1, -1, 1), p(1, 1, 1), p(-1, 1, 1)];
  quad(c[0], c[1], c[2], c[3], alb, col);
  quad(c[4], c[7], c[6], c[5], alb, col);
  quad(c[0], c[3], c[7], c[4], alb, col);
  quad(c[1], c[5], c[6], c[2], alb, col);
  quad(c[3], c[2], c[6], c[7], alb, col);
  quad(c[0], c[4], c[5], c[1], alb, col);
}

// A surf ramp: a long triangular prism, apex up, its faces laid in tiles that alternate in tone.
function wedge(x, y, z0, z1, hw, ht, tiles = 8, alb = 1, col = CREAM) {
  for (let i = 0; i < tiles; i++) {
    const za = z0 + ((z1 - z0) * i) / tiles, zb = z0 + ((z1 - z0) * (i + 1)) / tiles;
    const a = alb * (i % 2 ? 0.8 : 1);
    quad([x - hw, y, za], [x, y + ht, za], [x, y + ht, zb], [x - hw, y, zb], a, col);
    quad([x, y + ht, za], [x + hw, y, za], [x + hw, y, zb], [x, y + ht, zb], a, col);
  }
  tri(x - hw, y, z0, x, y + ht, z0, x + hw, y, z0, alb, col);
  tri(x - hw, y, z1, x, y + ht, z1, x + hw, y, z1, alb, col);
}

// Turn the camera to look at a point.
function lookAt(x, y, z) {
  const dx = x - cam.x, dy = y - cam.y, dz = z - cam.z;
  cam.yaw = Math.atan2(dx, dz);
  cam.pitch = Math.atan2(dy, Math.hypot(dx, dz));
}

// Unit icosphere, subdivided once: 80 faces.
const SPHERE = (() => {
  const norm = (v) => { const l = Math.hypot(v[0], v[1], v[2]); return [v[0] / l, v[1] / l, v[2] / l]; };
  const mid = (a, b) => norm([(a[0] + b[0]) / 2, (a[1] + b[1]) / 2, (a[2] + b[2]) / 2]);
  const t = (1 + Math.sqrt(5)) / 2;
  const v = [[-1, t, 0], [1, t, 0], [-1, -t, 0], [1, -t, 0], [0, -1, t], [0, 1, t], [0, -1, -t], [0, 1, -t],
    [t, 0, -1], [t, 0, 1], [-t, 0, -1], [-t, 0, 1]].map(norm);
  const f = [[0, 11, 5], [0, 5, 1], [0, 1, 7], [0, 7, 10], [0, 10, 11], [1, 5, 9], [5, 11, 4], [11, 10, 2], [10, 7, 6],
    [7, 1, 8], [3, 9, 4], [3, 4, 2], [3, 2, 6], [3, 6, 8], [3, 8, 9], [4, 9, 5], [2, 4, 11], [6, 2, 10], [8, 6, 7], [9, 8, 1]];
  const out = [];
  for (const [i, j, k] of f) {
    const a = v[i], b = v[j], c = v[k];
    const ab = mid(a, b), bc = mid(b, c), ca = mid(c, a);
    out.push([a, ab, ca], [b, bc, ab], [c, ca, bc], [ab, bc, ca]);
  }
  return out;
})();

function sphere(x, y, z, r, alb = 1, col = CREAM) {
  for (const [a, b, c] of SPHERE) {
    tri(x + a[0] * r, y + a[1] * r, z + a[2] * r, x + b[0] * r, y + b[1] * r, z + b[2] * r,
      x + c[0] * r, y + c[1] * r, z + c[2] * r, alb, col);
  }
}

// ---------------------------------------------------------------- camera and renderer

const cam = { x: 0, y: 0, z: 0, yaw: 0, pitch: 0, roll: 0 };
const NEAR = 4;
const LIGHT = (() => { const v = [-0.5, 0.78, -0.42]; const l = Math.hypot(...v); return v.map((c) => c / l); })();
let fogNear = 200;
let fogFar = 6000;
let fade = 1; // dissolve between specimens
let clearA = 0; // geometry nearer than clearA is invisible, fading in by clearB
let clearB = 0;

// The last frame's view, for hit tests.
let cyw = 1, syw = 0, cp = 1, sp = 0, cr = 1, sr = 0;

function toView(x, y, z, out, o) {
  const dx = x - cam.x, dy = y - cam.y, dz = z - cam.z;
  const x1 = dx * cyw - dz * syw;
  const z1 = dx * syw + dz * cyw;
  const y2 = dy * cp - z1 * sp;
  const z2 = dy * sp + z1 * cp;
  out[o] = x1 * cr - y2 * sr;
  out[o + 1] = x1 * sr + y2 * cr;
  out[o + 2] = z2;
}

const P = new Float32Array(3);
function project(x, y, z) {
  toView(x, y, z, P, 0);
  if (P[2] < NEAR) return null;
  return { x: W / 2 + (P[0] * F) / P[2], y: H / 2 - (P[1] * F) / P[2], z: P[2] };
}

const V = new Float32Array(9);
const C = new Float32Array(12);
const S = new Float32Array(12);

function render() {
  buf.fill(0);
  zbuf.fill(0);
  cyw = Math.cos(cam.yaw); syw = Math.sin(cam.yaw);
  cp = Math.cos(cam.pitch); sp = Math.sin(cam.pitch);
  cr = Math.cos(cam.roll); sr = Math.sin(cam.roll);

  // The light is fixed in the world: rotate it into view space once.
  const lx0 = LIGHT[0] * cyw - LIGHT[2] * syw;
  const lz0 = LIGHT[0] * syw + LIGHT[2] * cyw;
  const ly1 = LIGHT[1] * cp - lz0 * sp;
  const Lz = LIGHT[1] * sp + lz0 * cp;
  const Lx = lx0 * cr - ly1 * sr;
  const Ly = lx0 * sr + ly1 * cr;
  const fogInv = 1 / (fogFar - fogNear);

  for (let i = 0; i < nTri; i++) {
    const o = i * 9;
    toView(T[o], T[o + 1], T[o + 2], V, 0);
    toView(T[o + 3], T[o + 4], T[o + 5], V, 3);
    toView(T[o + 6], T[o + 7], T[o + 8], V, 6);
    const z0 = V[2], z1 = V[5], z2 = V[8];
    if (z0 < NEAR && z1 < NEAR && z2 < NEAR) continue;
    if (z0 > fogFar && z1 > fogFar && z2 > fogFar) continue;

    // Two-sided flat shading: the normal always faces the camera.
    const ux = V[3] - V[0], uy = V[4] - V[1], uz = V[5] - V[2];
    const vx = V[6] - V[0], vy = V[7] - V[1], vz = V[8] - V[2];
    let nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
    const nl = Math.hypot(nx, ny, nz);
    if (nl === 0) continue;
    nx /= nl; ny /= nl; nz /= nl;
    if (nx * V[0] + ny * V[1] + nz * V[2] > 0) { nx = -nx; ny = -ny; nz = -nz; }
    const lam = nx * Lx + ny * Ly + nz * Lz;
    const shade = TA[i] * (0.24 + 0.76 * (lam > 0 ? lam : 0)) * fade;
    if (shade <= 0.02) continue;

    // Clip against the near plane (Sutherland-Hodgman, one plane: 3 in, at most 4 out).
    let n = 0;
    for (let k = 0; k < 3; k++) {
      const a = k * 3, b = ((k + 1) % 3) * 3;
      const za = V[a + 2], zb = V[b + 2];
      const ina = za >= NEAR, inb = zb >= NEAR;
      if (ina) { C[n * 3] = V[a]; C[n * 3 + 1] = V[a + 1]; C[n * 3 + 2] = za; n++; }
      if (ina !== inb) {
        const t = (NEAR - za) / (zb - za);
        C[n * 3] = V[a] + (V[b] - V[a]) * t;
        C[n * 3 + 1] = V[a + 1] + (V[b + 1] - V[a + 1]) * t;
        C[n * 3 + 2] = NEAR;
        n++;
      }
    }
    for (let k = 0; k < n; k++) {
      const z = C[k * 3 + 2];
      S[k * 3] = W / 2 + (C[k * 3] * F) / z;
      S[k * 3 + 1] = H / 2 - (C[k * 3 + 1] * F) / z;
      S[k * 3 + 2] = 1 / z;
    }
    const col = COLORS[TC[i]];
    raster(S[0], S[1], S[2], S[3], S[4], S[5], S[6], S[7], S[8], shade, col, fogInv);
    if (n === 4) raster(S[0], S[1], S[2], S[6], S[7], S[8], S[9], S[10], S[11], shade, col, fogInv);
  }
  ctx.putImageData(image, 0, 0);
}

// Scanline fill with a 1/z depth buffer. Fog fades to black, and the dither turns light into pixel density.
function raster(ax, ay, az, bx, by, bz, cx, cy, cz, shade, color, fogInv) {
  let t;
  if (ay > by) { t = ax; ax = bx; bx = t; t = ay; ay = by; by = t; t = az; az = bz; bz = t; }
  if (ay > cy) { t = ax; ax = cx; cx = t; t = ay; ay = cy; cy = t; t = az; az = cz; cz = t; }
  if (by > cy) { t = bx; bx = cx; cx = t; t = by; by = cy; cy = t; t = bz; bz = cz; cz = t; }
  const dyAC = cy - ay;
  if (dyAC <= 0) return;
  const y0 = Math.max(0, Math.ceil(ay));
  const y1 = Math.min(H, Math.ceil(cy));
  const far = fogFar;
  for (let y = y0; y < y1; y++) {
    const s = (y - ay) / dyAC;
    let xl = ax + (cx - ax) * s;
    let zl = az + (cz - az) * s;
    let xr, zr;
    if (y < by) {
      const d = by - ay; const q = d > 0 ? (y - ay) / d : 0;
      xr = ax + (bx - ax) * q; zr = az + (bz - az) * q;
    } else {
      const d = cy - by; const q = d > 0 ? (y - by) / d : 0;
      xr = bx + (cx - bx) * q; zr = bz + (cz - bz) * q;
    }
    if (xl > xr) { t = xl; xl = xr; xr = t; t = zl; zl = zr; zr = t; }
    const x0 = Math.max(0, Math.ceil(xl));
    const x1 = Math.min(W, Math.ceil(xr));
    if (x0 >= x1) continue;
    const dz = xr > xl ? (zr - zl) / (xr - xl) : 0;
    let iz = zl + (x0 - xl) * dz;
    let idx = y * W + x0;
    const row = (y & 3) << 2;
    for (let x = x0; x < x1; x++, idx++, iz += dz) {
      if (iz <= zbuf[idx]) continue;
      zbuf[idx] = iz;
      let f = (far - 1 / iz) * fogInv;
      if (f > 1) f = 1;
      if (clearB > 0) { const g = (1 / iz - clearA) / (clearB - clearA); if (g < 1) f *= g > 0 ? g : 0; }
      buf[idx] = f > 0 && shade * f * f > BAYER[row | (x & 3)] ? color : 0;
    }
  }
}

// ---------------------------------------------------------------- helpers

const hash = (k) => { const x = Math.sin(k * 127.1 + 311.7) * 43758.5453; return x - Math.floor(x); };
const lerp = (a, b, t) => a + (b - a) * t;
const smooth = (e0, e1, x) => { const t = Math.min(1, Math.max(0, (x - e0) / (e1 - e0))); return t * t * (3 - 2 * t); };
const fmt = (n) => Math.round(n).toLocaleString('en-US');
// Half the panel's width in canvas pixels, so targets spawn beside the text, not under it.
const panelHalf = () => ((panel.getBoundingClientRect().width / 2 + 24) * W) / innerWidth;

// A dark floor laid in tiles, so it reads as a surface going away and not as noise.
function floor(y, x0, x1, z0, z1, size, alb) {
  for (let x = x0; x < x1; x += size) {
    for (let z = z0; z < z1; z += size) {
      const a = ((Math.round((x - x0) / size) + Math.round((z - z0) / size)) & 1) ? alb : alb * 0.6;
      quad([x, y, z], [x + size, y, z], [x + size, y, z + size], [x, y, z + size], a);
    }
  }
}

// ---------------------------------------------------------------- specimens

// 01: aim range. Spheres float beside the text; click them.
const aim = {
  fig: 'fig. 01 — aim range',
  fog: [0, 3800],
  targets: [],
  hits: 0,
  shots: 0,
  spawn(i) {
    const z = 520 + Math.random() * 480;
    const side = i % 2 ? 1 : -1;
    const ph = panelHalf();
    const room = Math.max(30, W / 2 - ph - 40);
    const sx = side * (ph + 20 + Math.random() * room);
    const sy = (Math.random() * 1.3 - 0.65) * (H / 2) * 0.8;
    return { x: (sx * z) / F, y: (-sy * z) / F, z, r: 22 + Math.random() * 10, ph: Math.random() * 6.28, pop: 0 };
  },
  enter() {
    if (!this.targets.length) for (let i = 0; i < 6; i++) this.targets.push(this.spawn(i));
  },
  frame(t, dt) {
    cam.x = 0; cam.y = 0; cam.z = 0; cam.yaw = 0; cam.pitch = 0; cam.roll = 0;
    floor(-260, -1500, 1500, 0, 3600, 300, 0.22);
    quad([-1500, -260, 0], [-1500, 700, 0], [-1500, 700, 3600], [-1500, -260, 3600], 0.3);
    quad([1500, -260, 0], [1500, -260, 3600], [1500, 700, 3600], [1500, 700, 0], 0.3);
    this.targets.forEach((g, i) => {
      if (g.pop > 0) {
        g.pop -= dt * 2.6;
        if (g.pop <= 0) { this.targets[i] = this.spawn(i); return; }
        sphere(g.x, g.y, g.z, g.r * (1 + (1 - g.pop) * 0.7), g.pop, GOLD);
        return;
      }
      const x = g.x + Math.sin(t * 0.5 + g.ph) * 18;
      const y = g.y + Math.sin(t * 0.9 + g.ph * 2) * 12;
      sphere(x, y, g.z, g.r, 1);
    });
  },
  poke(sx, sy) {
    this.shots++;
    for (const g of this.targets) {
      if (g.pop > 0) continue;
      const p = project(g.x + Math.sin(clock * 0.5 + g.ph) * 18, g.y + Math.sin(clock * 0.9 + g.ph * 2) * 12, g.z);
      if (!p) continue;
      const r = (g.r * F) / p.z + 2;
      if ((sx - p.x) ** 2 + (sy - p.y) ** 2 <= r * r) { g.pop = 1; this.hits++; return; }
    }
  },
  readout() {
    if (!this.shots) return `${verb} the spheres`;
    return `hits ${this.hits} · ${Math.round((100 * this.hits) / this.shots)}%`;
  },
};

// 02: movement lab. Bunny hops down a parking deck; click to double jump.
const move = {
  fig: 'fig. 02 — movement lab',
  fog: [0, 5200],
  z: 0,
  v: 480,
  boost: 0,
  poked: false,
  top: (k) => -64 - hash(k) * 36,
  frame(t, dt) {
    const GAP = 340;
    this.v = 560 + 200 * Math.sin(t * 0.23) + this.boost * 2;
    this.boost *= Math.exp(-dt * 1.6);
    this.z += this.v * dt;
    const k = Math.floor(this.z / GAP);
    const u = this.z / GAP - k;
    for (let j = k - 1; j <= k + 15; j++) {
      const z = j * GAP;
      box(-56, -900, z - 56, 56, this.top(j), z + 56, 1);
      if (j % 2 === 0) {
        box(-470, -900, z - 30, -410, 520, z + 30, 0.7);
        box(410, -900, z - 30, 470, 520, z + 30, 0.7);
        box(-470, 480, z - 22, 470, 520, z + 22, 0.55);
      }
    }
    const hop = 46 + this.boost;
    const phase = (k + u) * Math.PI;
    cam.x = Math.sin(phase) * 22;
    cam.y = lerp(this.top(k), this.top(k + 1), u) + 64 + hop * 4 * u * (1 - u);
    cam.z = this.z;
    cam.yaw = 0.13 * Math.cos(phase);
    cam.pitch = -0.2;
    cam.roll = -0.045 * Math.cos(phase);
  },
  poke() { this.boost = 70; this.poked = true; },
  readout() { return `${fmt(this.v)} ups${this.poked ? '' : ` · ${verb} to double jump`}`; },
};

// 03: tac range. Dummies down a lane; click to fire. The view kicks up, then sways. A headshot, and every
// other hit, bursts the dummy into gold fragments that thin out through the dither; it dithers back in.
const tac = {
  fig: 'fig. 03 — tac range',
  fog: [0, 3600],
  ammo: 30,
  reload: 0,
  kick: 0,
  sway: 0,
  hits: 0,
  shots: 0,
  dummies: [],
  // Dummies stand in two lanes either side of the text, at staggered depths.
  enter() {
    const ph = panelHalf();
    this.dummies = [420, 560, 720, 900, 1120, 1400].map((z, i) => {
      const side = i % 2 ? 1 : -1;
      const room = Math.max(40, W / 2 - ph - 30);
      const sx = side * (ph + 10 + hash(i + 7) * room * 0.8);
      return { x: (sx * z) / F, z, down: 0, boom: null, form: 1 };
    });
  },
  frame(t, dt) {
    this.kick *= Math.exp(-dt * 5);
    this.sway *= Math.exp(-dt * 5);
    if (this.reload > 0 && (this.reload -= dt) <= 0) { this.reload = 0; this.ammo = 30; }
    cam.x = 0; cam.y = 64; cam.z = 0;
    cam.yaw = this.sway; cam.pitch = 0.12 + this.kick; cam.roll = 0;
    floor(0, -2400, 2400, 0, 3600, 300, 0.22);
    for (let z = 260; z < 3400; z += 420) {
      box(-700, 0, z, -560, 46, z + 220, 0.8);
      box(560, 0, z + 140, 700, 46, z + 360, 0.8);
    }
    box(-180, 0, 520, -60, 90, 580, 0.9);
    box(260, 0, 1180, 400, 120, 1240, 0.9);
    for (const d of this.dummies) {
      if (d.boom) { this.burst(d, dt); continue; }
      if (d.form < 1) d.form = Math.min(1, d.form + dt * 1.4);
      if (d.down > 0) d.down -= dt * 0.7;
      const sink = d.down > 0 ? Math.min(1, d.down * 3) * 120 : 0;
      const col = d.down > 0.5 ? GOLD : CREAM;
      const f = d.form * d.form;
      box(d.x - 14, -sink, d.z - 10, d.x + 14, 40 - sink, d.z + 10, 0.9 * f, col);
      box(d.x - 20, 40 - sink, d.z - 12, d.x + 20, 96 - sink, d.z + 12, f, col);
      box(d.x - 10, 100 - sink, d.z - 10, d.x + 10, 120 - sink, d.z + 10, f, col);
    }
  },
  // Break a dummy into cubes about the size of a dither cell, pushed away from the shot.
  explode(d, hitY) {
    const parts = [];
    const fill = (x0, y0, z0, x1, y1, z1, nx, ny, nz) => {
      for (let i = 0; i < nx; i++) for (let j = 0; j < ny; j++) for (let k = 0; k < nz; k++) {
        const x = d.x + lerp(x0, x1, (i + 0.5) / nx), y = lerp(y0, y1, (j + 0.5) / ny), z = d.z + lerp(z0, z1, (k + 0.5) / nz);
        const n = parts.length + d.z;
        const dx = x - d.x, dy = y - hitY, dz = z - d.z + 14;
        const l = Math.hypot(dx, dy, dz) || 1, sp = 300 + hash(n) * 520;
        parts.push({
          x, y, z, s: 6 + hash(n + 0.5) * 5,
          vx: (dx / l) * sp + (hash(n + 0.1) - 0.5) * 160,
          vy: (dy / l) * sp * 0.6 + 340 + hash(n + 0.2) * 360,
          vz: (dz / l) * sp * 0.6 + 60 + hash(n + 0.3) * 160,
          a: hash(n + 0.4) * 6, b: hash(n + 0.6) * 6, wa: (hash(n + 0.7) - 0.5) * 22, wb: (hash(n + 0.8) - 0.5) * 22,
        });
      }
    };
    fill(-14, 0, -10, 14, 40, 10, 2, 3, 2);
    fill(-20, 40, -12, 20, 96, 12, 3, 4, 2);
    fill(-10, 100, -10, 10, 120, 10, 2, 2, 2);
    d.boom = { t: 0, y: hitY, parts };
  },
  burst(d, dt) {
    const b = d.boom;
    b.t += dt;
    // A flash: a shell of light that swells and thins out in a third of a second.
    if (b.t < 0.4) sphere(d.x, b.y, d.z, 16 + 130 * (1 - (1 - b.t / 0.4) ** 3), 0.95 * (1 - b.t / 0.4) ** 1.5, GOLD);
    const alb = 1 - smooth(0.4, 2.1, b.t);
    for (const p of b.parts) {
      p.vy -= 1150 * dt;
      p.x += p.vx * dt; p.y += p.vy * dt; p.z += p.vz * dt;
      if (p.y < p.s) { p.y = p.s; p.vy *= -0.32; p.vx *= 0.6; p.vz *= 0.6; p.wa *= 0.6; p.wb *= 0.6; }
      p.a += p.wa * dt; p.b += p.wb * dt;
      const ca = Math.cos(p.a), sa = Math.sin(p.a), cb = Math.cos(p.b), sb = Math.sin(p.b);
      // forward (ca·sb, sa, ca·cb) and up (-sa·sb, ca, -sa·cb) stay perpendicular as they tumble
      obox(p.x, p.y, p.z, -sa * sb, ca, -sa * cb, ca * sb, sa, ca * cb, p.s, p.s, p.s, alb, GOLD);
    }
    if (b.t > 2.2) { d.boom = null; d.form = 0; }
  },
  poke(sx, sy) {
    if (this.reload > 0) return;
    this.shots++;
    for (const d of this.dummies) {
      if (d.down > 0 || d.boom || d.form < 0.6) continue;
      const p = project(d.x, 70, d.z);
      if (!p) continue;
      const hx = (24 * F) / p.z, hy = (62 * F) / p.z;
      if (Math.abs(sx - p.x) <= hx && Math.abs(sy - p.y + (12 * F) / p.z) <= hy) {
        this.hits++;
        const head = project(d.x, 110, d.z);
        const headshot = head && Math.abs(sx - head.x) <= (12 * F) / head.z && Math.abs(sy - head.y) <= (12 * F) / head.z;
        if (!reduceMotion && (headshot || this.hits % 2)) this.explode(d, headshot ? 110 : 70 - ((sy - p.y) * p.z) / F);
        else d.down = 1;
        break;
      }
    }
    const n = 30 - this.ammo;
    this.kick += n < 9 ? 0.016 : 0.004;
    this.sway += n < 9 ? 0 : Math.sin(n * 0.8) * 0.012;
    if (--this.ammo === 0) this.reload = 1.6;
  },
  readout() {
    if (!this.shots) return `${verb} to fire`;
    return this.reload > 0 ? `reloading · hits ${this.hits}` : `${this.ammo} / 30 · hits ${this.hits}`;
  },
};

// 04: surf. A line of ramps falls away into fog. You carve the near face of each, pop off the end, fly the
// gap and land on the next; a trail shows the line you took. You're in gold; your ghost rides ahead, pale.
// A spectator camera flies alongside on a soft spring, so pumps and landings read as weight.
const surf = {
  fig: 'fig. 04 — surf',
  fog: [0, 17000],
  clear: [700, 1500],
  z: 0,
  v: 1100,
  pump: 0,
  poked: false,
  zoom: 1,
  eye: null,
  L: 2000, // ramp pitch
  RL: 1480, // ramp length; the rest of the pitch is the gap you fly
  DROP: 300, // each ramp sits this much below the last
  P: 16, // the line repeats every P ramps, so distance can wrap and never lose precision
  CARVE: (Math.PI * 2 * 10) / (16 * 2000), // ten carves per repeat
  ramp(k) {
    const m = ((k % this.P) + this.P) % this.P;
    return { x: Math.sin((m / this.P) * Math.PI * 2) * 320, y: -k * this.DROP, hw: 230, ht: 330 };
  },
  // Where a rider is at distance z: on the near face of a ramp, or in the air between two. phase sets their carve.
  pose(z, phase) {
    const k = Math.floor(z / this.L);
    const s = z - k * this.L;
    const at = (kk, zz) => {
      const r = this.ramp(kk);
      const d = (zz - kk * this.L) / this.RL;
      // How far down the face from the top: a slow carve, then a climb before the pop off the end.
      // (The carve's wavelength divides the line's period, so wrapping distance never jumps it.)
      const u = 0.46 + 0.15 * Math.sin(zz * this.CARVE + phase) - 0.2 * smooth(0.72, 1, d);
      return [r.x - r.hw * u, r.y + r.ht * (1 - u)];
    };
    if (s <= this.RL) { const [x, y] = at(k, z); return { x, y, z, air: 0 }; }
    // In the air: a Hermite curve from the take-off to the landing that matches the velocity on
    // both ramps, so neither the rider nor the camera following them ever jerks.
    const g = this.L - this.RL, h = 4;
    const za = k * this.L + this.RL, zb = za + g;
    const [x0, y0] = at(k, za), [xa, ya] = at(k, za - h);
    const [x1, y1] = at(k + 1, zb), [xb, yb] = at(k + 1, zb + h);
    const q = (s - this.RL) / g, q2 = q * q, q3 = q2 * q;
    const h00 = 2 * q3 - 3 * q2 + 1, h10 = q3 - 2 * q2 + q, h01 = 3 * q2 - 2 * q3, h11 = q3 - q2;
    const sq = Math.sin(q * Math.PI), air = sq * sq;
    return {
      x: h00 * x0 + h10 * ((x0 - xa) / h) * g + h01 * x1 + h11 * ((xb - x1) / h) * g,
      y: h00 * y0 + h10 * ((y0 - ya) / h) * g + h01 * y1 + h11 * ((yb - y1) / h) * g + air * 80,
      z,
      air,
    };
  },
  // A rider stands on the face, leaning into it, and straightens up in the air.
  rider(p, alb, col) {
    const r = this.ramp(0);
    const nl = Math.hypot(r.ht, r.hw);
    const lean = 0.6 * (1 - p.air);
    let ux = (-r.ht / nl) * lean, uy = lerp(1, r.hw / nl, lean);
    const l = Math.hypot(ux, uy); ux /= l; uy /= l;
    obox(p.x + ux * 40, p.y + uy * 40, p.z, ux, uy, 0, 0, 0, 1, 17, 39, 12, alb, col);
    obox(p.x + ux * 94, p.y + uy * 94, p.z, ux, uy, 0, 0, 0, 1, 13, 13, 13, alb, col);
  },
  // The line a rider took: a ribbon laid on the face behind them, fading out.
  trail(z, phase, alb, col) {
    const r = this.ramp(0), nl = Math.hypot(r.ht, r.hw);
    const nx = (-r.ht / nl) * 3, ny = (r.hw / nl) * 3; // lift off the face
    const tx = (-r.hw / nl) * 34, ty = (-r.ht / nl) * 34; // width, down the face
    // Sample on a grid fixed in the world, so the ribbon stays put instead of swimming.
    let a = this.pose(z, phase);
    let zi = Math.floor(z / 80) * 80;
    for (let i = 0; i < 30; i++, zi -= 80) {
      const b = this.pose(zi, phase);
      const f = alb * (1 - (z - zi) / 2400);
      if (f <= 0) break;
      quad([a.x + nx, a.y + ny, a.z], [b.x + nx, b.y + ny, b.z], [b.x + nx + tx, b.y + ny + ty, b.z],
        [a.x + nx + tx, a.y + ny + ty, a.z], f, col);
      a = b;
    }
  },
  enter() { this.eye = null; },
  frame(t, dt) {
    this.v = 1100 + 220 * Math.sin(t * 0.17) + this.pump;
    this.pump *= Math.exp(-dt * 0.8);
    // A tall screen's field of view is all height: zoom in there, then widen a little on a pump.
    this.zoom = (H > W ? 2.2 : 1) * (1 - 0.14 * Math.min(1, this.pump / 600));
    this.z += this.v * dt;
    const span = this.P * this.L;
    if (this.z > span * 2) {
      this.z -= span;
      if (this.eye) { this.eye.z -= span; this.eye.y += this.P * this.DROP; }
    }
    const me = this.pose(this.z, 0);
    const k = Math.floor(this.z / this.L);
    for (let j = k - 1; j <= k + 8; j++) {
      const r = this.ramp(j);
      const z0 = j * this.L, z1 = z0 + this.RL;
      wedge(r.x, r.y, z0, z1, r.hw, r.ht, 10, 0.46);
      // A bright edge along the top, so each ramp reads as its own prism.
      quad([r.x, r.y + r.ht + 1, z0], [r.x, r.y + r.ht + 1, z1], [r.x - r.hw * 0.07, r.y + r.ht * 0.93 + 1, z1],
        [r.x - r.hw * 0.07, r.y + r.ht * 0.93 + 1, z0], 1);
      box(r.x - 10, r.y - 2600, z0 + 140, r.x + 10, r.y, z0 + 160, 0.4);
      box(r.x - 10, r.y - 2600, z1 - 160, r.x + 10, r.y, z1 - 140, 0.4);
    }
    // Specks hanging in the air, fixed in the world, so speed reads as parallax.
    const c0 = Math.floor(this.z / 250);
    for (let c = c0 - 1; c < c0 + 30; c++) {
      const m = ((c % 128) + 128) % 128;
      const r = this.ramp(Math.floor((c * 250) / this.L));
      const x = r.x + (hash(m + 0.3) - 0.35) * 2600, y = r.y + (hash(m + 0.7) - 0.3) * 1800, z = c * 250 + hash(m + 0.9) * 250;
      quad([x, y, z], [x + 9, y, z], [x + 9, y + 9, z], [x, y + 9, z], 0.8);
    }
    // You in gold; your ghost ahead, pale, on its own carve.
    this.trail(this.z, 0, 1, GOLD);
    this.rider(me, 1, GOLD);
    const gz = this.z + 900 + Math.sin(t * 0.29) * 380;
    this.trail(gz, 2.2, 0.9, CREAM);
    this.rider(this.pose(gz, 2.2), 0.9, CREAM);
    // The camera chases from behind, a little left and above, on a spring, turned left of the line
    // so the line runs off into the fog just right of the text.
    // On a tall screen the text fills the middle: come closer and put the line in the lower half.
    const tall = H > W, near = tall ? 0.8 : 1;
    const want = [me.x - 780 * near, me.y + 700 * near, this.z - 1520 * near];
    // A critically damped spring: its acceleration is continuous, so landings and pumps read as
    // weight, never as a jolt. It trails a target moving at v by 2v/w.
    const w = 3.2;
    const e = this.eye || (this.eye = { x: want[0], y: want[1], z: want[2] - (2 * this.v) / w, vx: 0, vy: 0, vz: this.v });
    const sdt = Math.min(dt, 1 / 30);
    e.vx += (w * w * (want[0] - e.x) - 2 * w * e.vx) * sdt; e.x += e.vx * sdt;
    e.vy += (w * w * (want[1] - e.y) - 2 * w * e.vy) * sdt; e.y += e.vy * sdt;
    e.vz += (w * w * (want[2] - e.z) - 2 * w * e.vz) * sdt; e.z += e.vz * sdt;
    cam.x = e.x; cam.y = e.y; cam.z = e.z;
    // Turn with the line ahead, softly, so the curve reads without the camera swinging.
    const turn = Math.atan2(this.pose(this.z + 6000, 0).x - me.x, 6000) * 0.6;
    e.yaw = e.yaw === undefined ? turn : e.yaw + (turn - e.yaw) * (1 - Math.exp(-dt * 1.2));
    cam.yaw = (tall ? 0.2 : -0.27) + e.yaw;
    cam.pitch = (tall ? 0.27 : -0.27) + Math.max(-0.06, Math.min(0.06, e.vy * 0.0001));
    cam.roll = 0.05 + me.air * 0.025;
  },
  poke() { this.pump = 600; this.poked = true; },
  readout() { return `${fmt(this.v)} ups${this.poked ? '' : ` · ${verb} to pump`}`; },
};

const scenes = { aim, move, tac, surf };
const order = ['aim', 'move', 'tac', 'surf'];

// ---------------------------------------------------------------- loop

let current = surf;
let pending = null;
let clock = 0;
let last = 0;
let hudAt = 0;
let frameCap = 0; // ms between frames: none, until drawing proves slow
let slow = 0;
const look = { x: 0, y: 0, tx: 0, ty: 0 };
const items = [...document.querySelectorAll('.list li[data-fig]')];

function draw(dt) {
  nTri = 0;
  current.frame(clock, dt);
  look.x += (look.tx - look.x) * Math.min(1, dt * 4);
  look.y += (look.ty - look.y) * Math.min(1, dt * 4);
  cam.yaw += look.x * 0.16;
  cam.pitch -= look.y * 0.1;
  [fogNear, fogFar] = current.fog;
  [clearA, clearB] = current.clear || [0, 0];
  F = F0 * (current.zoom ?? 1);
  render();
}

function hud(force) {
  const now = performance.now();
  if (!force && now - hudAt < 120) return;
  hudAt = now;
  figEl.textContent = (pending || current).fig;
  readoutEl.textContent = current.readout();
}

function step(now) {
  requestAnimationFrame(step);
  if (now - last < frameCap - 1) return;
  const dt = Math.min(0.05, (now - last) / 1000);
  last = now;
  if (pending) {
    fade -= dt * 5;
    if (fade <= 0) { fade = 0; current = pending; pending = null; current.enter?.(); hud(true); }
  } else if (fade < 1) {
    fade = Math.min(1, fade + dt * 3);
  }
  clock += dt;
  const t0 = performance.now();
  draw(dt);
  // A slow machine drops to 30 fps rather than stutter.
  slow = slow * 0.95 + (performance.now() - t0) * 0.05;
  if (slow > 11) frameCap = 1000 / 30;
  else if (slow > 6 && frameCap < 1000 / 60) frameCap = 1000 / 60;
  hud();
}

function setScene(name) {
  const next = scenes[name];
  if (!next) return;
  for (const li of items) li.classList.toggle('active', li.dataset.fig === name);
  if (next === (pending || current)) return;
  if (reduceMotion) { current = next; next.enter?.(); draw(0); hud(true); return; }
  pending = next === current ? null : next;
  hud(true);
}

function resize() {
  const pixel = Math.max(2, Math.ceil(innerWidth / 840));
  W = Math.ceil(innerWidth / pixel);
  H = Math.ceil(innerHeight / pixel);
  canvas.width = W;
  canvas.height = H;
  image = ctx.createImageData(W, H);
  buf = new Uint32Array(image.data.buffer);
  zbuf = new Float32Array(W * H);
  F0 = Math.min((H / 2) / Math.tan((31 * Math.PI) / 180), (W / 2) / Math.tan((50 * Math.PI) / 180));
  F = F0;
  aim.targets.length = 0;
  current.enter?.();
  draw(0);
}

// ---------------------------------------------------------------- input

for (const li of items) {
  li.tabIndex = 0;
  li.addEventListener('pointerenter', () => setScene(li.dataset.fig));
  li.addEventListener('focus', () => setScene(li.dataset.fig));
  li.addEventListener('click', (e) => { if (!e.target.closest('a')) setScene(li.dataset.fig); });
}

addEventListener('keydown', (e) => {
  if (e.metaKey || e.ctrlKey || e.altKey) return;
  const i = '1234'.indexOf(e.key);
  if (i >= 0) setScene(order[i]);
});

addEventListener('pointermove', (e) => {
  const x = e.clientX / innerWidth - 0.5;
  const y = e.clientY / innerHeight - 0.5;
  look.tx = x;
  look.ty = y;
  mark.style.setProperty('--ry', `${(x * 18).toFixed(2)}deg`);
  mark.style.setProperty('--rx', `${(-y * 14).toFixed(2)}deg`);
});

addEventListener('pointerdown', (e) => {
  if (e.button !== 0 || panel.contains(e.target)) return;
  current.poke?.((e.clientX * W) / innerWidth, (e.clientY * H) / innerHeight);
  if (reduceMotion) draw(0);
  hud(true);
});

const get = document.querySelector('.get');
const copied = get.querySelector('.copied');
get.addEventListener('click', async () => {
  try {
    await navigator.clipboard.writeText(get.dataset.copy);
    copied.textContent = 'copied';
  } catch {
    getSelection().selectAllChildren(get);
    copied.textContent = 'press copy';
  }
  clearTimeout(get.timer);
  get.timer = setTimeout(() => { copied.textContent = ''; }, 1600);
});

// skaar.lol/#aim opens on that specimen.
const start = order.includes(location.hash.slice(1)) ? location.hash.slice(1) : 'surf';
current = scenes[start];
addEventListener('hashchange', () => setScene(location.hash.slice(1)));
addEventListener('resize', resize);
resize();
setScene(start);
hud(true);
if (!reduceMotion) requestAnimationFrame((now) => { last = now; step(now); });
