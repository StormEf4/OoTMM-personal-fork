/* Fork: the Gun's model (Hylian Flintlock), built from simple parts instead of a model file.
 *
 * The parts list is the one shown to Elijah on the model options page (/mnt/project-files/gun/gun-model-options.html).
 * Units are centimeters: X runs along the barrel (forward), Y is up and Z is the thickness. Every face is flat shaded and
 * the colors come from the finish (no textures), so the model is a few KB. See docs/custom/gun.md.
 */
import { mat4, vec3 } from 'gl-matrix';

export type GunRole = 'wood' | 'metal' | 'brass' | 'paper' | 'lead';
type V3 = [number, number, number];
type Tri = { v: [V3, V3, V3]; r: GunRole };

/* Walnut and brass, the default finish */
export const GUN_FINISH: Record<GunRole, [number, number, number]> = {
  wood: [0x7b, 0x45, 0x26],
  metal: [0x54, 0x5a, 0x62],
  brass: [0xcc, 0x9d, 0x3c],
  paper: [0xe8, 0xdc, 0xbe],
  lead: [0x6e, 0x72, 0x78],
};

const sub = (a: V3, b: V3): V3 => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
const cross = (a: V3, b: V3): V3 => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const dot = (a: V3, b: V3) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];

/* Ear clipping for the small, simple polygons of the profiles (counter-clockwise input) */
function triangulate(P: [number, number][]): [number, number, number][] {
  const idx = P.map((_, i) => i);
  const out: [number, number, number][] = [];
  const area = (a: [number, number], b: [number, number], c: [number, number]) => (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
  const inside = (p: [number, number], a: [number, number], b: [number, number], c: [number, number]) =>
    area(a, b, p) >= 0 && area(b, c, p) >= 0 && area(c, a, p) >= 0;
  let guard = 0;
  while (idx.length > 3 && guard++ < 1000) {
    let clipped = false;
    for (let i = 0; i < idx.length; ++i) {
      const ia = idx[(i + idx.length - 1) % idx.length], ib = idx[i], ic = idx[(i + 1) % idx.length];
      const a = P[ia], b = P[ib], c = P[ic];
      if (area(a, b, c) <= 1e-9) continue;
      let ok = true;
      for (const j of idx) {
        if (j === ia || j === ib || j === ic) continue;
        if (inside(P[j], a, b, c)) { ok = false; break; }
      }
      if (!ok) continue;
      out.push([ia, ib, ic]);
      idx.splice(i, 1);
      clipped = true;
      break;
    }
    if (!clipped) throw new Error('gun-model: could not triangulate a profile');
  }
  out.push([idx[0], idx[1], idx[2]]);
  return out;
}

class PartsBuilder {
  readonly tris: Tri[] = [];

  private orient(t: [V3, V3, V3], c: V3): [V3, V3, V3] {
    const n = cross(sub(t[1], t[0]), sub(t[2], t[0]));
    const g: V3 = [(t[0][0] + t[1][0] + t[2][0]) / 3, (t[0][1] + t[1][1] + t[2][1]) / 3, (t[0][2] + t[1][2] + t[2][2]) / 3];
    return dot(n, sub(g, c)) < 0 ? [t[0], t[2], t[1]] : t;
  }

  /* Extrude an XY profile between z0 and z1 */
  ext(pts: [number, number][], z0: number, z1: number, r: GunRole) {
    let P = pts.map(p => [p[0], p[1]] as [number, number]);
    let A = 0;
    for (let i = 0; i < P.length; i++) {
      const j = (i + 1) % P.length;
      A += P[i][0] * P[j][1] - P[j][0] * P[i][1];
    }
    if (A < 0) P = P.reverse();
    for (const f of triangulate(P)) {
      const t = [P[f[0]], P[f[1]], P[f[2]]];
      this.tris.push({ v: [[t[0][0], t[0][1], z1], [t[1][0], t[1][1], z1], [t[2][0], t[2][1], z1]], r });
      this.tris.push({ v: [[t[0][0], t[0][1], z0], [t[2][0], t[2][1], z0], [t[1][0], t[1][1], z0]], r });
    }
    for (let i = 0; i < P.length; i++) {
      const a = P[i], c = P[(i + 1) % P.length];
      const A1: V3 = [a[0], a[1], z0], B1: V3 = [c[0], c[1], z0], C1: V3 = [c[0], c[1], z1], D1: V3 = [a[0], a[1], z1];
      this.tris.push({ v: [A1, B1, C1], r }, { v: [A1, C1, D1], r });
    }
  }

  /* Box centered at (cx, cy, cz), turned by rz around Z */
  box(cx: number, cy: number, cz: number, sx: number, sy: number, sz: number, r: GunRole, rz = 0) {
    const co = Math.cos(rz), si = Math.sin(rz);
    const h: [number, number][] = [[-sx / 2, -sy / 2], [sx / 2, -sy / 2], [sx / 2, sy / 2], [-sx / 2, sy / 2]];
    this.ext(h.map(([x, y]) => [cx + x * co - y * si, cy + x * si + y * co]), cz - sz / 2, cz + sz / 2, r);
  }

  /* Cylinder (or cone) along an axis, from t0 to t1, centered at (u, v) in the other two axes */
  cyl(ax: 'x' | 'y' | 'z', t0: number, t1: number, u: number, v: number, r0: number, r1: number, n: number, r: GunRole) {
    const map = (t: number, a: number, rad: number): V3 => {
      const cu = rad * Math.cos(a), cv = rad * Math.sin(a);
      return ax === 'x' ? [t, u + cu, v + cv] : ax === 'y' ? [u + cu, t, v + cv] : [u + cu, v + cv, t];
    };
    const R0: V3[] = [], R1: V3[] = [];
    for (let i = 0; i < n; i++) {
      const a = Math.PI / n + i * 2 * Math.PI / n;
      R0.push(map(t0, a, r0));
      R1.push(map(t1, a, r1));
    }
    const c = map((t0 + t1) / 2, 0, 0);
    const L: [V3, V3, V3][] = [];
    for (let i = 0; i < n; i++) {
      const j = (i + 1) % n;
      if (r0 > 0) L.push([R0[i], R0[j], R1[j]]);
      if (r1 > 0) L.push([R0[i], R1[j], R1[i]]);
    }
    for (let i = 1; i < n - 1; i++) {
      if (r0 > 0) L.push([R0[0], R0[i], R0[i + 1]]);
      if (r1 > 0) L.push([R1[0], R1[i + 1], R1[i]]);
    }
    for (const t of L) this.tris.push({ v: this.orient(t, c), r });
  }
}

/* The Hylian Flintlock, as picked on the model options page */
export function flintlockParts(): Tri[] {
  const b = new PartsBuilder();
  b.cyl('x', -3, 20, 3.2, 0, 1.0, 1.0, 8, 'metal'); /* Barrel */
  b.cyl('x', 19.2, 20.1, 3.2, 0, 1.22, 1.22, 8, 'brass'); /* Muzzle band */
  b.cyl('x', 11.6, 12.3, 3.2, 0, 1.18, 1.18, 8, 'brass');
  b.cyl('x', 5.6, 6.3, 3.2, 0, 1.18, 1.18, 8, 'brass');
  b.ext([[16, 3.0], [0, 3.0], [-3, 3.4], [-6, 2.2], [-10, -1.2], [-13.5, -4.6], [-15, -6.4], [-14.2, -8.4], [-11.2, -8.2], [-9.2, -5.8], [-6.6, -2.6], [-4.2, -0.4], [-1, 0.6], [4, 1.6], [16, 2.0]], -1.2, 1.2, 'wood'); /* Stock */
  b.cyl('x', 3.5, 19.5, 1.65, 0, 0.26, 0.26, 5, 'metal'); /* Ramrod */
  b.box(19.5, 4.35, 0, 0.5, 0.4, 0.22, 'brass'); /* Front sight */
  b.box(-12.7, -8.45, 0, 3.6, 0.7, 2.6, 'brass', 0.066); /* Butt cap */
  b.box(-1.4, 2.0, 1.25, 5.2, 1.4, 0.16, 'metal'); /* Lock plate */
  b.ext([[-3.6, 2.5], [-2.8, 2.5], [-3.0, 3.9], [-4.0, 4.9], [-4.6, 4.6], [-3.9, 3.8]], 1.0, 1.55, 'metal'); /* Hammer */
  b.box(-0.2, 3.7, 1.1, 0.5, 1.6, 0.5, 'metal', 0.15); /* Frizzen */
  b.box(-0.6, 2.95, 1.2, 1.2, 0.3, 0.6, 'metal'); /* Pan */
  b.box(-1.4, -1.25, 0, 5.0, 0.35, 0.55, 'brass', 0.03); /* Trigger guard */
  b.box(1.25, -0.15, 0, 0.35, 2.1, 0.55, 'brass', -0.25);
  b.box(-3.9, -0.85, 0, 0.35, 1.0, 0.55, 'brass', 0.3);
  b.box(-1.2, -0.35, 0, 0.32, 1.5, 0.3, 'metal', 0.3); /* Trigger */
  return b.tris;
}

/* Three paper cartridges with lead balls, for the bullets get-item model */
export function bulletsParts(): Tri[] {
  const b = new PartsBuilder();
  const at: [number, number][] = [[-1.1, 0], [1.1, 0], [0, 1.9]];
  for (const [u, v] of at) {
    b.cyl('y', -3.5, 1.5, u, v, 0.95, 0.95, 8, 'paper');
    b.cyl('y', 1.5, 2.6, u, v, 0.95, 0.8, 8, 'lead');
    b.cyl('y', 2.6, 3.2, u, v, 0.8, 0.0, 8, 'lead');
  }
  return b.tris;
}

/* F3DEX2 display list writer */
const G_VTX = 0x01, G_TRI1 = 0x05, G_TRI2 = 0x06, G_TEXTURE = 0xd7, G_GEOMETRYMODE = 0xd9, G_ENDDL = 0xdf;
const G_RDPPIPESYNC = 0xe7, G_SETPRIMCOLOR = 0xfa, G_SETCOMBINE = 0xfc;
const G_SHADE = 0x4, G_CULL_FRONT = 0x200, G_CULL_BACK = 0x400, G_LIGHTING = 0x20000;
const G_TEXTURE_GEN = 0x40000, G_TEXTURE_GEN_LINEAR = 0x80000, G_SHADING_SMOOTH = 0x200000;

/* (PRIMITIVE - 0) * SHADE + 0, alpha PRIMITIVE; second cycle passes it on */
function combinePrimShade(): [number, number] {
  const a0 = 3, b0 = 15, c0 = 4, d0 = 7;
  const Aa0 = 7, Ab0 = 7, Ac0 = 7, Ad0 = 3;
  const a1 = 15, b1 = 15, c1 = 31, d1 = 0;
  const Aa1 = 7, Ab1 = 7, Ac1 = 7, Ad1 = 0;
  const w0 = (G_SETCOMBINE << 24) | ((a0 & 0xf) << 20) | ((c0 & 0x1f) << 15) | ((Aa0 & 0x7) << 12) | ((Ac0 & 0x7) << 9) | ((a1 & 0xf) << 5) | (c1 & 0x1f);
  const w1 = ((b0 & 0xf) << 28) | ((b1 & 0xf) << 24) | ((Aa1 & 0x7) << 21) | ((Ac1 & 0x7) << 18) | ((d0 & 0x7) << 15) | ((Ab0 & 0x7) << 12) | ((Ad0 & 0x7) << 9) | ((d1 & 0x7) << 6) | ((Ab1 & 0x7) << 3) | (Ad1 & 0x7);
  return [w0 >>> 0, w1 >>> 0];
}

type MeshOut = { data: Uint8Array; offsets: number[] };

/* Build one object holding one display list per transform. Each list draws the parts with lighting on, one primitive
 * color per material, and leaves the geometry mode as Link's limbs expect it (lighting on, back faces culled). */
export function buildPartsObject(segment: number, tris: Tri[], transforms: mat4[], finish: Record<GunRole, [number, number, number]> = GUN_FINISH): MeshOut {
  const chunks: Uint8Array[] = [];
  let size = 0;
  const offsets: number[] = [];
  const push = (b: Uint8Array) => {
    const off = size;
    chunks.push(b);
    size += b.length;
    if (size % 16) {
      const pad = 16 - (size % 16);
      chunks.push(new Uint8Array(pad));
      size += pad;
    }
    return off;
  };

  for (const m of transforms) {
    const normalMat = mat4.create();
    mat4.invert(normalMat, m);
    mat4.transpose(normalMat, normalMat);

    /* Group by material, keep the first-seen order */
    const roles: GunRole[] = [];
    for (const t of tris) if (!roles.includes(t.r)) roles.push(t.r);

    const dl: number[] = [];
    const cmd = (w0: number, w1: number) => dl.push(w0 >>> 0, w1 >>> 0);
    const vtxRefs: { at: number; data: Uint8Array }[] = [];

    cmd(G_RDPPIPESYNC << 24, 0);
    cmd(G_TEXTURE << 24, 0);
    cmd((G_GEOMETRYMODE << 24) | (~(G_TEXTURE_GEN | G_TEXTURE_GEN_LINEAR | G_CULL_FRONT) & 0xffffff), G_SHADE | G_LIGHTING | G_CULL_BACK | G_SHADING_SMOOTH);
    const [cw0, cw1] = combinePrimShade();
    cmd(cw0, cw1);

    for (const role of roles) {
      const c = finish[role];
      cmd(G_RDPPIPESYNC << 24, 0);
      cmd(G_SETPRIMCOLOR << 24, ((c[0] << 24) | (c[1] << 16) | (c[2] << 8) | 0xff) >>> 0);

      /* Flat shading: every triangle gets its own three vertices with the face normal */
      const faces = tris.filter(t => t.r === role).map(t => {
        const p = t.v.map(v => {
          const o = vec3.create();
          vec3.transformMat4(o, vec3.fromValues(v[0], v[1], v[2]), m);
          return o;
        });
        const n = vec3.create();
        vec3.cross(n, vec3.sub(vec3.create(), p[1], p[0]), vec3.sub(vec3.create(), p[2], p[0]));
        vec3.normalize(n, n);
        return { p, n };
      });

      /* Batches of up to 30 vertices; faces sharing a corner and a normal share the vertex */
      let fi = 0;
      while (fi < faces.length) {
        const verts: { p: vec3; n: vec3 }[] = [];
        const key = (p: vec3, n: vec3) => [...p, ...n].map(x => Math.round(x * 64)).join();
        const keys = new Map<string, number>();
        const triIdx: number[][] = [];
        while (fi < faces.length) {
          const f = faces[fi];
          const need = f.p.filter(p => !keys.has(key(p, f.n))).length;
          if (verts.length + need > 30) break;
          triIdx.push(f.p.map(p => {
            const k = key(p, f.n);
            let id = keys.get(k);
            if (id === undefined) {
              id = verts.length;
              keys.set(k, id);
              verts.push({ p, n: f.n });
            }
            return id;
          }));
          fi++;
        }
        const vtx = new Uint8Array(verts.length * 16);
        const dv = new DataView(vtx.buffer);
        verts.forEach((v, vi) => {
          const o = vi * 16;
          dv.setInt16(o + 0, Math.round(v.p[0]));
          dv.setInt16(o + 2, Math.round(v.p[1]));
          dv.setInt16(o + 4, Math.round(v.p[2]));
          dv.setInt8(o + 12, Math.max(-127, Math.min(127, Math.round(v.n[0] * 127))));
          dv.setInt8(o + 13, Math.max(-127, Math.min(127, Math.round(v.n[1] * 127))));
          dv.setInt8(o + 14, Math.max(-127, Math.min(127, Math.round(v.n[2] * 127))));
          dv.setUint8(o + 15, 0xff);
        });
        const count = verts.length;
        vtxRefs.push({ at: dl.length + 1, data: vtx });
        cmd((G_VTX << 24) | (count << 12) | (count << 1), 0);
        const tw = (t: number[]) => ((t[0] * 2) << 16) | ((t[1] * 2) << 8) | (t[2] * 2);
        for (let t = 0; t < triIdx.length; t += 2) {
          if (t + 1 < triIdx.length)
            cmd((G_TRI2 << 24) | tw(triIdx[t]), tw(triIdx[t + 1]));
          else
            cmd((G_TRI1 << 24) | tw(triIdx[t]), 0);
        }
      }
    }
    cmd(G_RDPPIPESYNC << 24, 0);
    cmd(G_ENDDL << 24, 0);

    for (const ref of vtxRefs)
      dl[ref.at] = ((segment << 24) | push(ref.data)) >>> 0;
    const dlBytes = new Uint8Array(dl.length * 4);
    const dlView = new DataView(dlBytes.buffer);
    dl.forEach((w, i) => dlView.setUint32(i * 4, w));
    offsets.push(((segment << 24) | push(dlBytes)) >>> 0);
  }

  const data = new Uint8Array(size);
  let off = 0;
  for (const c of chunks) { data.set(c, off); off += c.length; }
  return { data, offsets };
}

/* Where the gun sits in Link's right fist. The fist closes around its own X axis and Link points along +Y (see the
 * hookshot and slingshot in his hand), so the barrel goes to +Y and the top of the gun to +X. The grip is turned a little
 * forward so the barrel lines up with the arm. */
function handTransform(scale: number, fist: V3): mat4 {
  const m = mat4.create();
  mat4.translate(m, m, fist);
  /* Model axes to hand axes: X (barrel) -> +Y, Y (up) -> +X, Z -> -Z */
  const axes = mat4.fromValues(
    0, 1, 0, 0,
    1, 0, 0, 0,
    0, 0, -1, 0,
    0, 0, 0, 1,
  );
  mat4.multiply(m, m, axes);
  mat4.scale(m, m, [scale, scale, scale]);
  mat4.rotateZ(m, m, 0.26);
  mat4.translate(m, m, [9.5, 3.0, 0]); /* Middle of the grip */
  return m;
}

export function gunHandTransforms() {
  return {
    child: handTransform(32, [8, 224, 0]),
    adult: handTransform(48, [5, 300, -7]),
  };
}

export function gunGiTransform(): mat4 {
  const m = mat4.create();
  mat4.scale(m, m, [34, 34, 34]);
  mat4.translate(m, m, [-2.5, 0.5, 0]);
  return m;
}

export function bulletsGiTransform(): mat4 {
  const m = mat4.create();
  mat4.scale(m, m, [70, 70, 70]);
  mat4.translate(m, m, [0, 0, -0.6]);
  return m;
}
