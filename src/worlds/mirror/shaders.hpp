#pragma once
// MIRROR's shaders (see mirror.cpp).
//
// COMMON: the room's light, all of it a function of the place: the wash on the seamless walls, the two tall openings
// behind us (only the mirrors and the glass ever show them), the sun's patch lying across the floor, stained by the
// glass it has crossed. SCENE: what a ray meets (the room as a plain box, the well's glass cell by cell), cheap enough
// for a mirror to look again and again. ROOM_FS draws the room itself (its cove, the step and the pillar, the polished
// floor); MIRROR_FS follows each ray of a side's two mirrors from one to the other until it leaves them: real
// reflections, to any order. CUBE_VS / CUBE_FS: the glass cubes. FINAL_FS: tone, bloom, grain.

namespace mirror_shaders {

// ---------------------------------------------------------------- common: the room's light
inline const char* COMMON = R"(
uniform vec3 uKeyDir, uKeyCol;              // toward the sun, its color
uniform vec3 uWashA, uWashB, uWashT;        // the wall's wash: the glow at its foot (left, right), its height
uniform vec3 uOpenA, uOpenB;                // the openings (left, the sun's; right)
uniform vec3 uFloor;                        // the floor's own color
uniform vec3 uPanelMin, uPanelMax, uPanelCol;
uniform float uPanelTrans;
uniform vec3 uEye;
uniform vec2 uRes;
const float FY = -10.02;
const vec3 LO = vec3(-42.0, FY, -36.0), HI = vec3(42.0, 60.0, 80.0);
float sq(float x) { return x * x; }
float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
// the seamless wall's light at p: a glow rising from behind its foot, one color on the left, another on the right
vec3 wash(vec3 p) {
    float h = max(p.y - FY, 0.0);
    float a = exp(-sq((p.x + 24.0) / 42.0) - sq((p.z + 36.0) / 55.0));
    float b = exp(-sq((p.x - 40.0) / 32.0) - sq((p.z + 24.0) / 40.0));
    vec3 c = uWashT * (0.5 + 0.5 * exp(-h / 16.0));
    c += uWashA * a * (0.62 * exp(-h / 7.5) + 0.30 * exp(-h / 22.0));
    c += uWashB * b * (0.7 * exp(-h / 9.0) + 0.3 * exp(-h / 22.0));
    return c;
}
// the tall openings, on the side walls ahead of the picture: the hour outside, pale over the horizon, deeper above, and
// what light they leave on the wall round them
vec3 openings(vec3 p, float soft) {
    float h = p.y - FY;
    vec3 sky = p.x < 0.0 ? uOpenA : uOpenB, deep = p.x < 0.0 ? uOpenB : uOpenA;
    vec2 d = vec2(abs(p.z - (p.x < 0.0 ? 31.0 : 27.0)) - 8.5, h - 25.0);
    float inside = smoothstep(soft, -soft, d.x) * smoothstep(soft, -soft, d.y);
    vec3 c = mix(sky * 1.05, mix(sky * 0.55, deep * 0.35, 0.5) * 0.8, smoothstep(1.0, 25.0, h));
    vec2 o = max(d, 0.0);
    return c * inside + sky * 0.10 * exp(-length(o) * 0.22) * (1.0 - inside);
}
// how much of the sun, through its opening, reaches p
float sunAt(vec3 p) {
    float s = (LO.x - p.x) / uKeyDir.x;
    if (s <= 0.0) return 0.0;
    vec3 q = p + uKeyDir * s;
    float soft = 0.1 + s * 0.022;
    return smoothstep(8.5 + soft, 8.5 - soft, abs(q.z - 31.0)) * smoothstep(FY + 25.0 + soft, FY + 25.0 - soft, q.y);
}
// the room as a plain box: its walls' light, its floor's
vec3 roomFar(vec3 ro, vec3 rd) {
    vec3 iv = 1.0 / mix(rd, vec3(1e-5), vec3(lessThan(abs(rd), vec3(1e-5))));
    vec3 t = max((LO - ro) * iv, (HI - ro) * iv);
    float tw = min(t.x, t.z), tm = min(tw, t.y);
    vec3 p = ro + rd * tm;
    vec3 w = wash(p);
    if (rd.y < 0.0 && t.y < tw) {
        float e = min(min(p.x - LO.x, HI.x - p.x), p.z - LO.z);
        vec3 f = uFloor * (uWashT * 0.8 + w * 0.5) + uFloor * uKeyCol * uKeyDir.y * sunAt(p);
        vec3 r = vec3(rd.x, -rd.y, rd.z);
        vec3 ti = max((LO - p) * vec3(iv.x, -iv.y, iv.z), (HI - p) * vec3(iv.x, -iv.y, iv.z));
        vec3 q = p + r * min(ti.x, ti.z);
        f += (wash(q) + (abs(q.x) > 41.0 ? openings(q, 2.0) : vec3(0.0))) * (0.05 + 0.5 * pow(1.0 - r.y, 4.0));
        return mix(w, f, smoothstep(0.0, 7.0, e));
    }
    if (t.x < t.z) w += openings(p, 0.35);
    return w;
}
)";

// ---------------------------------------------------------------- what a ray meets: the well's glass, cell by cell
inline const char* SCENE = R"(
uniform sampler2D uBoard;        // the board's glass, 10 x 20 (rgb: the tint, a: 1 a settled cube, 0.5 the falling piece's)
uniform sampler2D uBoardLin;     // the same, filtered (its light)
uniform float uBoardOn;
uniform vec4 uFall[4];           // the falling piece's cubes (w: shown)
uniform vec3 uFallTint;
uniform float uEmitR;            // the cubes' own light, as a mirror sees it
uniform float uPanelTransR;
uniform float uPxA;              // a pixel's angle

vec3 glassSeen(vec3 lp, vec3 n, vec3 tint, vec3 rd, vec3 bg, float px) {
    vec2 q = abs(n.z) > 0.5 ? lp.xy : abs(n.x) > 0.5 ? lp.zy : lp.xz;
    float e = 1.0 - max(abs(q.x), abs(q.y));
    float w = 0.10 + px;
    float bevel = 1.0 - smoothstep(0.0, w * 1.6, e);
    float core = smoothstep(0.0, 0.8, e);
    float k = abs(n.z) > 0.5 ? 1.0 : n.y > 0.5 ? 1.15 : 0.62;
    vec3 deep = tint * tint * (0.45 + 0.55 * tint);
    float gather = exp(-dot(q - vec2(0.35, -0.4), q - vec2(0.35, -0.4)) * 1.4);
    vec3 c = mix(deep, tint, 0.45 + 0.55 * gather) * uEmitR * (0.8 + 0.75 * gather) * k;
    c += bg * tint * 0.45;
    float top = smoothstep(-0.4, 0.9, abs(n.z) > 0.5 ? q.y - q.x * 0.4 : 0.6);
    c = mix(c, mix(deep * 0.6, mix(tint, vec3(1.0), 0.45) * 1.2, top) * uEmitR * 1.3 * k, bevel * 0.75 * min(1.0, 0.25 / (px + 0.1)));
    return c;
}
// the well's cubes met by a ray (in the well's own frame), those under `top`, each g of its size: how far, which face, what tint
float cubesAt(vec3 ro, vec3 rd, float g, float top, out vec3 hc, out vec3 hn, out vec3 ht) {
    float th = 1e9, H = 0.46 * g;
    hc = hn = ht = vec3(0.0);
    vec3 iv = 1.0 / mix(rd, vec3(1e-5), vec3(lessThan(abs(rd), vec3(1e-5))));
    vec3 bl = vec3(-5.0, -10.0, -0.93), bh = vec3(5.0, top, -0.01);
    vec3 a0 = (bl - ro) * iv, a1 = (bh - ro) * iv, mn = min(a0, a1), mx = max(a0, a1);
    float t0 = max(max(mn.x, mn.y), max(mn.z, 0.0)), t1 = min(mx.x, min(mx.y, mx.z));
    if (t0 >= t1) return th;
    vec2 p = ro.xy + rd.xy * (t0 + 1e-4) + vec2(5.0, 10.0);
    ivec2 c = ivec2(floor(p)), st = ivec2(sign(rd.xy));
    vec2 td = abs(iv.xy), tn = t0 + (vec2(c) + step(vec2(0.0), rd.xy) - p) * iv.xy;
    for (int i = 0; i < 24; i++) {
        if (c.x >= 0 && c.x < 10 && c.y >= 0 && c.y < 20) {
            vec4 b = texelFetch(uBoard, c, 0);
            if (b.a > 0.75) {
                vec3 cc = vec3(vec2(c) - vec2(4.5, 9.5), -0.47);
                vec3 u0 = (cc - H - ro) * iv, u1 = (cc + H - ro) * iv, um = min(u0, u1), uM = max(u0, u1);
                float ta = max(um.x, max(um.y, um.z)), tb = min(uM.x, min(uM.y, uM.z));
                if (ta < tb && ta > 0.0) {
                    th = ta; hc = cc; ht = b.rgb * b.rgb;
                    hn = vec3(equal(um, vec3(ta)));
                    break;
                }
            }
        }
        if (tn.x < tn.y) { if (tn.x > t1) break; c.x += st.x; tn.x += td.x; }
        else { if (tn.y > t1) break; c.y += st.y; tn.y += td.y; }
    }
    for (int i = 0; i < 4; i++) {
        if (uFall[i].w <= 0.0 || uFall[i].y > top) continue;
        vec3 u0 = (uFall[i].xyz - H - ro) * iv, u1 = (uFall[i].xyz + H - ro) * iv, um = min(u0, u1), uM = max(u0, u1);
        float ta = max(um.x, max(um.y, um.z)), tb = min(uM.x, min(uM.y, uM.z));
        if (ta < tb && ta > 0.0 && ta < th) { th = ta; hc = uFall[i].xyz; ht = uFallTint; hn = vec3(equal(um, vec3(ta))); }
    }
    return th;
}
// what stands at the well, over bg: the cubes and the smoked glass, whichever side they are seen from
vec3 wellOver(vec3 ro, vec3 rd, vec3 bg, float path) {
    if (uBoardOn < 0.5) return bg;
    float iz = 1.0 / (abs(rd.z) < 1e-5 ? 1e-5 : rd.z);
    // the smoked glass
    float tp = (uPanelMin.z - ro.z) * iz, inP = 0.0, rim = 0.0;
    if (tp > 0.0) {
        vec2 q = ro.xy + rd.xy * tp;
        float px = uPxA * (path + tp);
        vec2 a = min(q - uPanelMin.xy, uPanelMax.xy - q);
        float e = min(a.x, a.y);
        inP = smoothstep(-px, px, e);
        rim = inP * (1.0 - smoothstep(0.06, 0.08 + px, e)) * 0.08 / (0.08 + px);
    }
    vec3 hc, hn, ht;
    float th = cubesAt(ro, rd, 1.0, 11.5, hc, hn, ht);
    vec3 pc = uPanelCol * 0.6, rc = (uOpenA + uOpenB) * 0.10 + uWashT * 0.6;
    if (inP > 0.0 && tp > th) bg = mix(bg, bg * uPanelTransR + pc, inP) + rc * rim;
    if (th < 1e8) {
        vec3 lp = (ro + rd * th - hc) / 0.46;
        bg = glassSeen(lp, hn * -sign(rd), ht, rd, bg, uPxA * (path + th) * 2.0);
    }
    if (inP > 0.0 && tp <= th) bg = mix(bg, bg * uPanelTransR + pc, inP) + rc * rim;
    return bg;
}
vec3 look(vec3 ro, vec3 rd, float path) { return wellOver(ro, rd, roomFar(ro, rd), path); }

// ---- the mirrors: two a side, thin slabs of glass silvered on the face they look with (uMirN); seen from the back the
// glass is clear (a one-way mirror)
uniform vec3 uMirC[4], uMirR[4], uMirU[4], uMirN[4];
uniform vec2 uMirHalf;
uniform float uMirOn[4];
uniform vec3 uEdge[2];           // the light in the glass's edge, a side
)";

// ---------------------------------------------------------------- the room
inline const char* ROOM_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform float uTanH, uAspect;
uniform float uGlow, uRowsLight;
uniform vec4 uCol[10];           // each column's light (rgb) and the height of its top (w)
uniform float uHazeK;
uniform vec3 uHaze;
uniform vec3 uBridgeCol;
uniform float uBridge;

float sdBox(vec3 p, vec3 b, float r) { vec3 q = abs(p) - b + r; return length(max(q, 0.0)) + min(max(q.x, max(q.y, q.z)), 0.0) - r; }
float sdRound2(vec2 p, vec2 b, float r) { vec2 q = abs(p) - b + r; return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r; }
// the room: a cove (the floor curving into the walls, the walls rounding into each other), open toward the camera
float room(vec3 p) {
    float w = -sdRound2(p.xz - vec2(0.0, 22.0), vec2(42.0, 58.0), 18.0); // distance to the walls (inside > 0)
    vec2 q = vec2(w, p.y - FY);
    const float R = 9.0;
    return (q.x < R && q.y < R) ? R - length(vec2(R) - q) : min(q.x, q.y);
}
float vols(vec3 p) {
    float s = sdBox(p - vec3(25.0, FY + 1.1, -25.0), vec3(7.5, 1.1, 3.2), 0.12);       // a low step
    float s2 = sdBox(p - vec3(27.5, FY + 3.3, -28.5), vec3(5.0, 1.1, 2.0), 0.12);      // its second tread
    float c = sdBox(p - vec3(-27.0, FY + 23.0, -31.0), vec3(1.1, 23.0, 1.1), 0.08);    // a slim pillar
    return min(min(s, s2), c);
}
float scene(vec3 p) { return min(room(p), vols(p)); }
vec3 nrm(vec3 p, float e) {
    vec2 k = vec2(1.0, -1.0);
    return normalize(k.xyy * scene(p + k.xyy * e) + k.yyx * scene(p + k.yyx * e) + k.yxy * scene(p + k.yxy * e) + k.xxx * scene(p + k.xxx * e));
}
float volShadow(vec3 ro, vec3 rd) {
    // (only what is near the step can be in its shadow)
    if (ro.x < 14.0 || ro.z > -16.0) return 1.0;
    float res = 1.0, t = 0.12;
    for (int i = 0; i < 20; i++) {
        float h = vols(ro + rd * t);
        res = min(res, 12.0 * h / t);
        t += clamp(h, 0.2, 3.0);
        if (res < 0.01 || t > 26.0) break;
    }
    return clamp(res, 0.0, 1.0);
}
float ao(vec3 p, vec3 n) {
    float o = 0.0, w = 1.0;
    for (int i = 1; i <= 4; i++) {
        float h = 0.7 * float(i);
        o += w * (h - scene(p + n * h));
        w *= 0.62;
    }
    return clamp(1.0 - 0.16 * o, 0.0, 1.0);
}
// the sun after the well: the smoked glass, and the cubes staining it (their colors, a bright line inside each edge)
vec3 throughGlass(vec3 p) {
    vec3 T = vec3(1.0);
    if (uBoardOn < 0.5) return T;
    float sp = (uPanelMin.z - p.z) / uKeyDir.z;
    if (sp > 0.0) {
        vec3 q = p + uKeyDir * sp;
        float b = 0.05 + sp * 0.02;
        vec2 in2 = smoothstep(uPanelMin.xy - b, uPanelMin.xy + b, q.xy) * (1.0 - smoothstep(uPanelMax.xy - b, uPanelMax.xy + b, q.xy));
        T *= mix(1.0, 0.7, in2.x * in2.y);
    }
    float s = (-0.47 - p.z) / uKeyDir.z;
    if (s <= 0.0) return T;
    vec3 q = p + uKeyDir * s;
    vec2 cell = q.xy + vec2(5.0, 10.0);
    vec2 fw = max(abs(dFdx(p.xz)), abs(dFdy(p.xz)));   // (the floor runs away from us: a pixel sees a good length of it)
    float wide = fw.x + fw.y;
    if (cell.x < -1.5 || cell.x > 11.5 || cell.y < -1.5 || cell.y > 21.5) return T;
    float blur = 0.03 + s * 0.016 + wide * 0.65, fine = 1.0 / (1.0 + sq(wide * 5.0));
    vec3 acc = vec3(0.0);
    for (int i = 0; i < 9; i++) {
        vec2 o = vec2(float(i % 3) - 1.0, float(i / 3) - 1.0);
        vec2 c = cell + o * blur;
        vec4 b = mix(texture(uBoardLin, c / vec2(10.0, 20.0)), texture(uBoard, c / vec2(10.0, 20.0)), fine);
        vec2 f = fract(c);
        float e = min(min(f.x, 1.0 - f.x), min(f.y, 1.0 - f.y));
        float line = exp(-sq((e - 0.13) / 0.05)) * 1.6 + 0.5 * smoothstep(0.5, 0.0, length(f - vec2(0.62, 0.38)));
        vec3 g = b.rgb * b.rgb * (0.5 + mix(0.45, line, fine)) * mix(0.9, smoothstep(0.0, 0.05, e), fine) * 3.2;
        acc += mix(vec3(1.0), g, smoothstep(0.0, 0.5, b.a));
    }
    return T * acc / 9.0;
}
// the light the glass gives the floor: each column its color, up to its top
vec3 glassLight(vec3 p) {
    vec3 L = vec3(0.0);
    for (int i = 0; i < 10; i++) {
        vec4 cc = uCol[i];
        if (cc.w < FY) continue;
        vec3 l = vec3(-4.5 + float(i), clamp(p.y, FY + 0.5, cc.w - 0.3), -0.47) - p;
        L += cc.rgb * 0.34 / (1.0 + dot(l, l) / 3.0);
    }
    return L;
}
// the glass standing on the floor, mirrored in it, softer the higher it is
vec3 boardGlow(vec2 cell, float blur) {
    vec3 acc = vec3(0.0);
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++) {
            vec2 c = (cell + vec2(float(i), float(j)) * blur) / vec2(10.0, 20.0);
            vec4 b = mix(texture(uBoard, c), texture(uBoardLin, c), smoothstep(0.08, 0.3, blur));
            acc += b.rgb * b.rgb * smoothstep(0.0, 0.5, b.a);
        }
    return acc / 9.0;
}
vec3 floorAt(vec3 p, vec3 rd, float occ) {
    vec3 w = wash(p);
    vec3 c = uFloor * (uWashT * 0.8 + w * 0.5) * occ;
    float sun = sunAt(p);
    if (sun > 0.0) c += uFloor * uKeyCol * uKeyDir.y * sun * throughGlass(p) * volShadow(p + vec3(0.0, 0.03, 0.0), uKeyDir);
    c += uFloor * glassLight(p) * uGlow;
    for (int s = 0; s < 2; s++) {   // (the light of the mirrors' edges)
        vec3 l = (uMirC[s * 2] + uMirC[s * 2 + 1]) * 0.5 - p;
        c += uFloor * uEdge[s] * 1.6 / (1.0 + dot(l, l) / 40.0);
    }
    // polished: the room again, upside down
    vec3 rr = vec3(rd.x, abs(rd.y), rd.z);
    float fres = 0.05 + 0.75 * pow(1.0 - rr.y, 4.0);
    vec3 r = roomFar(p + vec3(0.0, 0.02, 0.0), rr);
    // the pillar and the step
    float tpz = (-30.0 - p.z) / rr.z;
    if (tpz > 0.0) {
        vec3 q = p + rr * tpz;
        float b = 0.15 + tpz * 0.02;
        r = mix(r, uWashT * 0.5 + wash(q) * 0.15, smoothstep(b, -b, abs(q.x + 27.0) - 1.1) * 0.85);
        r = mix(r, uFloor * (uWashT + wash(q) * 0.3), smoothstep(b, -b, max(abs(q.x - 26.0) - 7.5, q.y - FY - 3.4)) * 0.6);
    }
    for (int i = 0; i < 4; i++) {
        if (uMirOn[i] <= 0.0) continue;
        float den = dot(rr, uMirN[i]);
        float tm = dot(uMirC[i] - p, uMirN[i]) / den;
        if (tm <= 0.0) continue;
        vec3 q = p + rr * tm - uMirC[i];
        float b = 0.08 + tm * 0.03;
        vec2 e = uMirHalf - abs(vec2(dot(q, uMirR[i]), dot(q, uMirU[i])));
        float d = min(e.x, e.y);
        float in1 = smoothstep(-b, b, d) * uMirOn[i];
        if (in1 <= 0.0) continue;
        if (den < 0.0) r = mix(r, roomFar(p + rr * tm, reflect(rr, uMirN[i])) * 0.9, in1);
        r += (uEdge[i / 2] * 0.8 + uOpenA * 0.04) * in1 * (1.0 - smoothstep(0.1, 0.35 + b, d));
    }
    // the well
    if (uBoardOn > 0.5 && p.z > -1.1 && rr.z < -1e-3) {
        float sp = (uPanelMin.z - p.z) / rr.z;
        vec3 q = p + rr * sp;
        float b = 0.03 + sp * 0.03;
        vec2 in2 = smoothstep(uPanelMin.xy - b, uPanelMin.xy + b, q.xy) * (1.0 - smoothstep(uPanelMax.xy - b, uPanelMax.xy + b, q.xy));
        r = mix(r, r * uPanelTrans + uPanelCol, in2.x * in2.y);
        float s = max(0.0, -p.z / rr.z);
        q = p + rr * s;
        r += boardGlow(q.xy + vec2(5.0, 10.0), 0.06 + s * 0.10) * uGlow * 0.8 * exp(-s * 0.05);
    }
    return c + r * fres;
}
vec3 shade(vec3 p, vec3 rd, float t) {
    vec3 n = nrm(p, 0.002 * t + 0.01);
    float occ = ao(p, n);
    if (vols(p) < room(p)) {
        // the step, the pillar: the walls' light from where they face, the sun
        vec3 e = wash(p + n * 6.0) * (n.y > 0.5 ? 1.9 : n.z > 0.5 ? 0.6 : n.x > 0.0 ? 1.9 : 1.1) + uWashT * 0.5;
        vec3 c = uFloor * 2.0 * e * occ;
        c += uFloor * uKeyCol * max(dot(n, uKeyDir), 0.0) * sunAt(p) * volShadow(p + n * 0.05, uKeyDir);
        return c;
    }
    float up = smoothstep(0.55, 0.995, n.y);
    vec3 c = vec3(0.0);
    if (up < 1.0) {
        vec3 w = wash(p) * mix(1.0, occ, 0.5);
        float sun = sunAt(p);
        w += uFloor * uKeyCol * max(dot(n, uKeyDir), 0.0) * sun * (sun > 0.0 ? volShadow(p + n * 0.05, uKeyDir) : 0.0);
        c = w * (1.0 - up);
    }
    if (up > 0.0) c += floorAt(p, rd, occ) * up;
    return c;
}
)"
R"(void main() {
    vec2 ndc = vUv * 2.0 - 1.0;
    vec3 ro = uEye, rd = normalize(vec3(ndc.x * uTanH * uAspect, ndc.y * uTanH, -1.0));
    float t = 0.01;
    bool hit = false;
    for (int i = 0; i < 80; i++) {
        float d = scene(ro + rd * t);
        if (d < 0.0012 * t) { hit = true; break; }
        t += d;
        if (t > 200.0) break;
    }
    vec3 c = shade(ro + rd * t, rd, t);
    c = mix(c, uHaze, 1.0 - exp(-t * uHazeK));
    // the smoked glass behind the well
    if (uPanelTrans < 1.0) {
        float tp = (uPanelMin.z - ro.z) / rd.z;
        if (tp > 0.0 && tp < t) {
            vec3 q = ro + rd * tp;
            float px = uPxA * tp;
            vec2 a = min(q.xy - uPanelMin.xy, uPanelMax.xy - q.xy);
            float e = min(a.x, a.y);
            float inside = smoothstep(-px, px, e);
            float h = (q.y - uPanelMin.y) / (uPanelMax.y - uPanelMin.y);
            vec3 pcol = c * uPanelTrans + uPanelCol * (1.0 + 0.5 * h);
            float rim = (1.0 - smoothstep(0.03, 0.06 + px, e)) * step(-px, e);
            pcol += (uWashT * 0.9 + uOpenA * 0.05) * rim * (0.4 + 0.9 * h);
            c = mix(c, pcol, inside);
        }
    }
    c = mix(c, uBridgeCol, uBridge);
    frag = vec4(c, 0.0);
}
)";

// ---------------------------------------------------------------- the mirrors
inline const char* MIRROR_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform float uTanH, uAspect;
uniform vec4 uUvRect;            // the part of the screen covered
uniform int uSide, uSamples, uOrders;
uniform vec4 uMini;              // the stack's likeness hung between the two mirrors: its center, how much of it there is
uniform float uMiniS, uMiniTop;  // its scale, how high of it is shown
uniform float uSheen[4], uSheenK;
uniform vec3 uLine[14];          // the edges' light at each turn between the mirrors: older the farther
uniform float uHazeK;
uniform vec3 uHaze;
uniform vec3 uBridgeCol;
uniform float uBridge, uShow;

vec4 trace(vec3 ro, vec3 rd) {
    vec3 T = vec3(1.0), col = vec3(0.0);
    float path = 0.0;
    int bounces = 0, last = -1;
    int i0 = uSide * 2;
    float tFirst = -1.0;
    for (int ev = 0; ev < uOrders; ev++) {
        // the nearer of the two
        float t = 1e9; int hit = -1; vec3 lp = vec3(0.0); int face = 0;
        for (int k = 0; k < 2; k++) {
            int i = i0 + k;
            if (i == last || uMirOn[i] <= 0.0) continue;
            vec3 o = ro - uMirC[i];
            vec3 lo = vec3(dot(o, uMirR[i]), dot(o, uMirU[i]), dot(o, uMirN[i]));
            vec3 ld = vec3(dot(rd, uMirR[i]), dot(rd, uMirU[i]), dot(rd, uMirN[i]));
            vec3 iv = 1.0 / mix(ld, vec3(1e-5), vec3(lessThan(abs(ld), vec3(1e-5))));
            vec3 b = vec3(uMirHalf, 0.07);
            vec3 a0 = (-b - lo) * iv, a1 = (b - lo) * iv, mn = min(a0, a1), mx = max(a0, a1);
            float ta = max(mn.x, max(mn.y, mn.z)), tb = min(mx.x, min(mx.y, mx.z));
            if (ta < tb && ta > 0.0 && ta < t) {
                t = ta; hit = i; lp = lo + ld * ta;
                face = mn.z >= ta ? (ld.z < 0.0 ? 0 : 1) : 2;
            }
        }
        if (uMini.w > 0.0) {
            int b = i0 + 1;
            vec3 o = ro - uMini.xyz, hc, hn, ht;
            vec3 lo = vec3(dot(o, uMirR[b]), dot(o, uMirU[b]), dot(o, uMirN[b])) / uMiniS;
            vec3 ld = vec3(dot(rd, uMirR[b]), dot(rd, uMirU[b]), dot(rd, uMirN[b]));
            float tc = cubesAt(lo, ld, uMini.w, uMiniTop, hc, hn, ht);
            if (tc < 1e8 && tc * uMiniS < t) {
                vec3 c = glassSeen((lo + ld * tc - hc) / (0.46 * uMini.w), hn * -sign(ld), ht, ld, uWashT, uPxA * (path + tc * uMiniS) * 2.0 / uMiniS);
                col += T * c;
                T = vec3(0.0);
                if (tFirst < 0.0) tFirst = tc * uMiniS;
                break;
            }
        }
        if (hit < 0) break;
        if (tFirst < 0.0) tFirst = t;
        path += t;
        last = hit;
        vec3 p = ro + rd * t, N = uMirN[hit];
        vec2 e2 = uMirHalf - abs(lp.xy);
        float e = min(e2.x, e2.y), px = uPxA * path * 0.7;
        vec3 line = uLine[min(bounces, 13)];
        if (face == 2) { // the glass's thickness
            col += T * (line * 1.2 + roomFar(p, reflect(rd, N)) * 0.35 + (uOpenA + uOpenB) * 0.05);
            T = vec3(0.0);
            break;
        }
        // the edge: a fine bevel, its light held between two crisp lines
        float w = 0.24;
        float bevel = 1.0 - smoothstep(w - px, w + px, e);
        float lit = (1.0 - smoothstep(0.10, 0.13 + px, e)) * min(1.0, 0.13 / (px + 0.02));
        float glow = exp(-max(e, 0.0) * 1.5) * 0.16;
        col += T * line * (lit + glow);
        if (face == 1) { // clear, from the back
            col += T * roomFar(p, reflect(rd, -N)) * (0.03 + 0.10 * bevel);
            T *= mix(vec3(0.90, 0.92, 0.93), vec3(0.55), bevel * 0.6);
            ro = p;
            continue;
        }
        if (bevel > 0.0) {
            vec2 bd = e2.x < e2.y ? vec2(sign(lp.x), 0.0) : vec2(0.0, sign(lp.y));
            vec3 out3 = uMirR[hit] * bd.x + uMirU[hit] * bd.y;
            if (bounces == 0) {   // the polished cut at the very edge: each side catches another part of the room
                float cut = 1.0 - smoothstep(0.09 - px, 0.09 + px, e);
                if (cut > 0.0) {
                    vec3 g = roomFar(p, reflect(rd, normalize(N + out3 * 0.55)));
                    col += T * cut * (g * 1.3 + (uOpenA + uOpenB) * 0.05);
                    T *= 1.0 - cut;
                }
            }
            N = normalize(N + out3 * 0.16 * bevel);
        }
        rd = reflect(rd, N);
        ro = p;
        T *= vec3(0.90, 0.915, 0.92);
        if (bounces == 0) {
            float sw = uSheen[hit];
            if (sw > 0.0) col += T * (uOpenA + uOpenB) * 0.16 * uSheenK * exp(-sq(((lp.x + lp.y * 0.4) / uMirHalf.x - mix(-3.0, 3.0, sw)) / 0.4)) * sin(sw * 3.14159);
        }
        bounces++;
        if (max(T.x, max(T.y, T.z)) < 0.02) break;
    }
    if (tFirst < 0.0) return vec4(0.0);
    float a = bounces > 0 ? 1.0 : 1.0 - T.y;
    if (bounces > 0) col += T * look(ro, rd, path);
    col = mix(col, uHaze * a, 1.0 - exp(-tFirst * uHazeK));
    return vec4(col, a);
}
void main() {
    vec4 acc = vec4(0.0);
    vec2 px = 1.0 / uRes;
    for (int s = 0; s < uSamples; s++) {
        vec2 o = uSamples == 1 ? vec2(0.0) : (vec2(s == 0 ? 0.125 : s == 1 ? 0.875 : s == 2 ? 0.375 : 0.625, float(s) * 0.25 + 0.125) - 0.5);
        vec2 ndc = (uUvRect.xy + vUv * uUvRect.zw + o * px) * 2.0 - 1.0;
        acc += min(trace(uEye, normalize(vec3(ndc.x * uTanH * uAspect, ndc.y * uTanH, -1.0))), vec4(4.0));
    }
    acc /= float(uSamples);
    acc.rgb = mix(acc.rgb, uBridgeCol * acc.a, uBridge);
    // (the smoked glass and what is before it hide them: they never come over the well)
    frag = acc * uShow;
}
)";

// ---------------------------------------------------------------- glass cubes
inline const char* CUBE_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;     // the unit rounded cube ([-1, 1])
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec4 iPos;     // center, half size
layout(location = 3) in vec4 iRot;     // quaternion
layout(location = 4) in vec4 iTint;    // tint, kind (0 stack, 1 ghost, 2 falling, 3 preview, 4 shard)
layout(location = 5) in vec4 iFx;      // alpha, flash, frost, seed
uniform mat4 uVP;
out vec3 vWorld, vNrm, vLocal;
flat out vec4 vRot, vTint, vFx;
vec3 qrot(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
void main() {
    vec3 w = iPos.xyz + qrot(iRot, aPos * iPos.w);
    vWorld = w;
    vNrm = qrot(iRot, aNrm);
    vLocal = aPos;
    vRot = iRot;
    vTint = iTint;
    vFx = iFx;
    gl_Position = uVP * vec4(w, 1.0);
}
)";
inline const char* CUBE_FS = R"(#version 330 core
in vec3 vWorld, vNrm, vLocal;
flat in vec4 vRot, vTint, vFx;
out vec4 frag;
uniform sampler2D uScene;
uniform float uEmit;
uniform vec3 uInk;
uniform float uBridge;
vec3 qrot(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
vec3 qinv(vec4 q, vec3 v) { return qrot(vec4(-q.xyz, q.w), v); }
void main() {
    vec3 N = normalize(vNrm), V = normalize(uEye - vWorld);
    if (dot(N, V) < 0.0) N = -N;
    vec3 I = -V, tint = vTint.rgb;
    float kind = vTint.w, alpha = vFx.x, flash = vFx.y, frost = vFx.z;
    float ndv = max(dot(N, V), 0.0);
    float F = 0.04 + 0.96 * pow(1.0 - ndv, 5.0);
    // the ray inside the cube, to its far side
    vec3 Rd = refract(I, N, 1.0 / 1.5);
    vec3 lr = qinv(vRot, Rd), lp = clamp(vLocal, -0.999, 0.999);
    vec3 lrs = mix(lr, vec3(1e-4), vec3(lessThan(abs(lr), vec3(1e-4))));
    vec3 tt = (sign(lrs) - lp) / lrs;
    float te = min(tt.x, min(tt.y, tt.z));
    vec3 pe = lp + lr * te, a = 1.0 - abs(pe);
    float e1 = min(a.x, min(a.y, a.z)), e2 = a.x + a.y + a.z - e1 - max(a.x, max(a.y, a.z));
    // behind: the room, bent
    vec3 bg = texture(uScene, gl_FragCoord.xy / uRes + (Rd.xy - I.xy) * 0.03).rgb;
    vec3 deep = tint * tint * (0.45 + 0.55 * tint);
    // the key light comes from the upper left and gathers low on the right, inside
    vec2 q = lp.xy;
    float gather = exp(-dot(q - vec2(0.42, -0.42), q - vec2(0.42, -0.42)) * 1.5);
    float dusk = smoothstep(1.5, -1.3, q.x * 0.6 - q.y * 0.8 + 0.1);
    vec3 col = bg * tint * 0.5 * (1.0 - F);
    col += mix(deep, tint, 0.35 + 0.65 * gather) * uEmit * (0.72 + 0.75 * gather);
    col += mix(tint, vec3(1.0), 0.18) * uEmit * 0.25 * gather * gather;
    // its far edges, through the glass
    float far = exp(-sq(e2 / 0.085));
    col += (mix(tint, vec3(1.0), 0.12) * 0.42 - deep * 0.25) * uEmit * far;
    // the bevels: lit where they turn to the light, deep where they turn away
    vec3 edg = smoothstep(0.80, 0.90, abs(vLocal));
    float bevel = max(max(min(edg.x, edg.y), min(edg.x, edg.z)), min(edg.y, edg.z));
    vec3 ln = qinv(vRot, N);
    float toward = dot(N, normalize(vec3(-0.55, 0.75, 0.38)));
    vec3 lit = mix(tint, vec3(1.0), 0.55) * smoothstep(0.35, 0.95, toward);
    vec3 shy = deep * 0.55;
    vec3 bev = mix(shy, lit * 1.25, smoothstep(0.1, 0.75, toward));
    col = mix(col, bev * (uEmit * 1.35 + 0.05) + bg * tint * 0.15, bevel * 0.88);
    // the room in its polish: the openings slide over the bevels
    col += roomFar(vWorld, reflect(I, N)) * F * 0.8;
    vec3 H = normalize(normalize(vec3(-0.55, 0.65, 0.6)) + V);
    col += (uOpenA * 0.12 + vec3(0.10)) * pow(max(dot(N, H), 0.0), 160.0) * 2.0;
    // the sides, away from us, are deeper: the front face reads as one clean square
    float side = 1.0 - smoothstep(0.55, 0.9, abs(ln.z));
    col *= mix(1.0, ln.y > 0.0 ? 0.95 : 0.62, side * (1.0 - bevel));
    if (kind > 3.5) col += (tint * 0.6 + 0.4) * flash;
    float lum = dot(tint, vec3(0.3, 0.5, 0.2));
    col = mix(col, (tint * 0.25 + 0.55) * (uWashT * 2.5 + vec3(0.10)) * (0.8 + 0.5 * bevel) + roomFar(vWorld, reflect(I, N)) * F, frost * 0.85);
    float outA = 1.0;
    if (kind > 0.5 && kind < 1.5) {
        // the ghost: a breath of glass, its edges
        float e = max(abs(vLocal.x), abs(vLocal.y));
        float px = fwidth(e);
        float ring = smoothstep(0.86 - px, 0.86 + px, e);
        col = mix(tint, vec3(1.0), 0.25) * uEmit * (0.10 + 1.0 * ring);
        outA = 0.10 + 0.55 * ring;
        if (vLocal.z < 0.85) outA = 0.0;   // (its front face alone)
    }
    col = mix(col, uInk * (0.6 + 0.4 * bevel), uBridge);
    // (the stack over the well's top: fainter; it is drawn with no blending, the room shows through it here)
    if (kind < 0.5) { col = mix(texture(uScene, gl_FragCoord.xy / uRes).rgb, col, alpha); alpha = 1.0; }
    frag = vec4(col, outA * alpha);
}
)";

// ---------------------------------------------------------------- copy, final
inline const char* COPY_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
void main() { frag = vec4(texture(uTex, vUv).rgb, 1.0); }
)";
inline const char* FINAL_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uSceneT, uRoom;
uniform vec4 uWell;              // the well on screen (uv): no bloom on it
uniform float uDim, uFade, uBloom, uSlow;
uniform vec3 uSlowTint;
float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
void main() {
    vec3 c = texture(uSceneT, vUv).rgb;
    vec3 b = textureLod(uRoom, vUv, 3.0).rgb * 0.4 + textureLod(uRoom, vUv, 4.5).rgb * 0.35 + textureLod(uRoom, vUv, 6.0).rgb * 0.25;
    vec2 w = max(uWell.xy - vUv, vUv - uWell.zw);
    c += max(b - 0.22, 0.0) * uBloom * smoothstep(0.0, 0.03, max(w.x, w.y));
    vec3 x = max(c, 0.0);
    c = x / (1.0 + max(x - 0.7, 0.0) * 1.1);
    c = mix(c, c * uSlowTint, uSlow);
    vec2 q = vUv - 0.5;
    c *= 1.0 - 0.22 * smoothstep(0.35, 0.95, length(q * vec2(1.0, 0.85)));
    c *= (1.0 - 0.5 * uDim) * uFade;
    c = pow(max(c, 0.0), vec3(1.0 / 2.2));
    c += (hash12(gl_FragCoord.xy) - 0.5) / 255.0 * 1.5;
    frag = vec4(c, 1.0);
}
)";

inline const char* PANEL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
uniform vec2 uRes;
void main() { gl_Position = vec4(aPos.x / uRes.x * 2.0 - 1.0, 1.0 - aPos.y / uRes.y * 2.0, 0.0, 1.0); }
)";
inline const char* PANEL_FS = R"(#version 330 core
out vec4 frag;
uniform vec4 uColor;
void main() { frag = uColor; }
)";

} // namespace mirror_shaders
