#pragma once
// DOCKS' drop, OPEN SHUTTER: a long exposure of the port. The world darkens, the stars stretch into arcs about the pole
// that lengthen for as long as it lasts, and every light at work draws its path in the air: the trucks round the corners of
// the quay, the cranes' hooks, on each beat a sheaf of colored lights thrown from the quay over the basin to a ship (one
// side, then the other; both on the bars), and on the bars burning steel wool whirled at each side, its sparks bouncing on
// the quay. Drawn after the port, its light added, mirrored in the basin; gone in a second at its end.
#include <cmath>
#include <vector>

#include "ugl.hpp"
#include "universes/docks/docks.hpp"
#include "universes/docks/world.hpp"

namespace docks_shutter {

inline const char* RIBBON_VS = R"(#version 330 core
layout(location = 0) in vec3 aP;
layout(location = 1) in vec2 aUV;
layout(location = 2) in vec4 aCol;
uniform mat4 uVP;
uniform float uClipY, uEyeZ;
out vec2 vUV;
out vec4 vCol;
out float vY;
void main() {
    vUV = aUV;
    vCol = aCol;
    vY = aP.y - uClipY;
    float sx = abs(aP.x) * uEyeZ / max(uEyeZ - aP.z, 1.0);
    if (aP.y < 14.0) vCol.a *= mix(0.16, 1.0, smoothstep(9.8, 12.2, sx));
    gl_Position = uVP * vec4(aP, 1.0);
}
)";
inline const char* RIBBON_FS = R"(#version 330 core
in vec2 vUV;
in vec4 vCol;
in float vY;
out vec4 frag;
void main() {
    if (vY < 0.0) discard;
    float u = abs(vUV.x);
    float w = fwidth(vUV.x);
    float core = 1.0 - smoothstep(0.1, 0.16 + 1.2 * w, u);
    float halo = exp(-u * u * 9.0) * (1.0 - u);
    vec3 hot = mix(vCol.rgb, vec3(1.0), 0.16);
    frag = vec4((hot * core * 1.5 + vCol.rgb * halo * 0.4) * vCol.a, 0.0);
}
)";

} // namespace docks_shutter

struct DocksShutter {
    using U = DocksUniverse;

    bool on = false;
    float t = 99.f;      // seconds since the hit
    float out = 99.f;    // since the end
    float amt = 0.f;     // how far in, 0..1 (linear: in fast, out in a second)
    float r = 0.f;       // beats since the hit
    int beatI = -1;
    float spb = 0.46f;   // seconds a beat
    vec3 eye;
    float side[2] = {0.f, 0.f}; // the light its trails throw on the stack, from the left and the right
    bool live() const { return amt > 0.f; }
    float k() const { return smoothstepf(0.f, 1.f, amt); }
    float arc() const { return 0.05f * saturate(t / 0.35f) + 0.02f * t; } // the stars' arcs

    DocksShutter() {
        prog_ = ugl::program(docks_shutter::RIBBON_VS, docks_shutter::RIBBON_FS, "docks trails");
        glGenVertexArrays(1, &vao_);
        glGenBuffers(1, &vbo_);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        const int st = 9 * sizeof(float);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, st, nullptr);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, st, (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, st, (void*)(5 * sizeof(float)));
        glBindVertexArray(0);
    }
    ~DocksShutter() {
        glDeleteProgram(prog_);
        glDeleteVertexArrays(1, &vao_);
        glDeleteBuffers(1, &vbo_);
    }

    void hit() {
        on = true;
        t = 0.f;
        beatI = -1;
        side[0] = side[1] = glow_[0] = glow_[1] = 0.f;
        trails.clear();
        sparks.clear();
    }

    // The clock, and what each beat throws.
    void update(const U& u, float dt) {
        using namespace docks_world;
        if (on && !u.dropMode_) { on = false; out = 0.f; }
        t += dt;
        out += dt;
        amt = on ? std::min(1.f, amt + dt / 0.12f) : std::max(0.f, amt - dt / 1.1f);
        if (!live()) return;
        for (int s = 0; s < 2; s++) {
            glow_[s] = std::max(0.f, glow_[s] - dt / (2.4f * spb));
            side[s] += (glow_[s] * k() - side[s]) * (1.f - std::exp(-dt * 16.f));
        }
        const int b = (int)std::floor(u.beat_ + 0.02f);
        if (beatI < 0) beatI = b, r = 0.f;
        const int before = (int)std::floor(r + 1e-3f);
        r = std::max(r, u.beat_ - (float)beatI);
        const int now = (int)std::floor(r + 1e-3f);
        const bool first = t <= dt + 1e-4f, newBeat = on && (first || now > before);
        const vec3 A = u.pal_.lampA, B = u.pal_.lampB, red(1.f, 0.07f, 0.03f), green(0.1f, 1.f, 0.45f);
        if (newBeat) {
            // the cranes' loads swung out over the basin: a sheaf of lights drawn in one gesture
            const bool big = now % 4 == 0;
            for (int s = -1; s <= 1; s += 2) {
                if (!big && s != ((now & 1) ? -1 : 1)) continue;
                glow_[s > 0] = 1.f;
                const int sheafs = first ? 3 : big ? 2 : 1;
                for (int q = 0; q < sheafs; q++) {
                    const vec3 a(s * rng.range(13.f, 23.f), Y_Q + 0.6f, rng.range(-2.f, 9.f));
                    const vec3 d(s * rng.range(31.f, 54.f), DECK_Y + 4.f, SHIP_Z + rng.range(-3.f, 3.f));
                    const float top = rng.range(9.f, 19.f), swing = s * rng.range(4.f, 16.f);
                    const int lights = 5;
                    for (int k = 0; k < lights; k++) {
                        Trail tr;
                        const vec3 o((k - 2) * 0.42f, 0.25f * std::sin(k * 2.1f), 0.35f * std::cos(k * 1.7f));
                        for (int i = 0; i <= 40; i++) {
                            const float v = i / 40.f, w = 1.f - v;
                            const vec3 b1(a.x + swing, top + 8.f, a.z - 6.f), b2(d.x + swing * 0.5f, top, d.z + 14.f);
                            const float tw = std::sin(v * 9.f + q) * 0.5f;
                            const vec3 oo(o.x * std::cos(tw) - o.y * std::sin(tw), o.x * std::sin(tw) + o.y * std::cos(tw), o.z);
                            tr.p.push_back(a * (w * w * w) + b1 * (3 * w * w * v) + b2 * (3 * w * v * v) + d * (v * v * v) + oo * (1.f + 1.5f * std::sin(v * PI)));
                        }
                        tr.col = k == 2 ? red : k == 0 && q == 1 ? green : (k & 1) ? B : A;
                        tr.w = k == 2 ? 0.1f : 0.16f;
                        tr.birth = t + 0.012f * k;
                        tr.draw = 0.32f;
                        tr.life = 3.4f * spb;
                        trails.push_back(std::move(tr));
                    }
                }
            }
        }
        // burning steel wool whirled on its cable at each side, a bar's first beat and a half
        const float fb = r - 4.f * std::floor(r / 4.f);
        if (on && fb < 1.5f) {
            for (int s = -1; s <= 1; s += 2)
                for (int k = 0; k < (int)(dt * 420.f + 0.5f); k++) {
                    const float an = (t + dt * rng.uniform()) * 17.f * s + (k & 1) * PI;
                    const vec3 dir(std::cos(an), std::sin(an), 0.f), tan(-std::sin(an) * s, std::cos(an) * s, 0.f);
                    Spark sp;
                    sp.p = vec3(s * 17.f, 2.5f, -11.f) + dir * 2.6f;
                    sp.v = tan * rng.range(9.f, 17.f) + dir * rng.range(1.f, 6.f) + vec3(0.f, 0.f, rng.range(-3.f, 3.f));
                    sp.age = 0.f;
                    sp.life = rng.range(0.5f, 1.25f);
                    sparks.push_back(sp);
                }
        }
        for (Spark& s : sparks) {
            s.age += dt;
            s.v.y -= 15.f * dt;
            s.p = s.p + s.v * dt;
            if (s.p.y < Y_Q + 0.05f && s.v.y < 0.f) { s.p.y = Y_Q + 0.05f; s.v.y *= -0.45f; s.v.x *= 0.7f; }
        }
        sparks.erase(std::remove_if(sparks.begin(), sparks.end(), [](const Spark& s) { return s.age > s.life; }), sparks.end());
        trails.erase(std::remove_if(trails.begin(), trails.end(), [&](const Trail& a) { return t > a.birth + a.life; }), trails.end());
    }

    // This frame's strips.
    void build(const U& u) {
        using namespace docks_world;
        // ---- OPEN SHUTTER
        ribbon.clear();
        const vec3 A = u.pal_.lampA, W = u.pal_.lampB, red(1.f, 0.06f, 0.03f);
        const float draw = easeOut(t / 0.3f), leave = on ? 1.f : 1.f - smoothstepf(0.f, 1.f, out);
        // the trucks: from under our feet along the quay, turning along its edge
        for (int s = -1; s <= 1; s += 2)
            for (int k = 0; k < 7; k++) {
                std::vector<vec3> p;
                const float lane = 12.6f + 1.15f * k, zt = -11.6f + 0.9f * k, y = Y_Q + (k & 1 ? 0.7f : 0.45f);
                const float R = 5.f;
                for (int i = 0; i <= 14; i++) p.push_back(vec3(s * lane, y, lerpf(26.f, zt + R, i / 14.f)));
                for (int i = 1; i <= 12; i++) {
                    const float a = i / 12.f * PI * 0.5f;
                    p.push_back(vec3(s * (lane + R - R * std::cos(a)), y, zt + R - R * std::sin(a)));
                }
                for (int i = 1; i <= 14; i++) p.push_back(vec3(s * (lane + R + 40.f * i / 14.f), y, zt));
                addRibbon(p, 0.f, draw, 0.13f, k % 3 == 1 ? red : k % 3 == 2 ? W : A, 0.8f * leave, true);
            }
        // the far quay's carriers, long streaks at the cranes' feet and through the yard
        for (int k = 0; k < 9; k++) {
            std::vector<vec3> p;
            const float z = -67.f - 3.2f * k, y = Y_F + 0.6f + 0.35f * (k % 3);
            for (int i = 0; i <= 40; i++) p.push_back(vec3(lerpf(-95.f, 95.f, i / 40.f), y + 0.25f * std::sin(i * 0.9f + k), z));
            if (k & 1) std::reverse(p.begin(), p.end());
            addRibbon(p, 0.f, draw, 0.2f, k % 3 == 0 ? red : k % 3 == 1 ? A : W, 0.65f * leave, true);
        }
        // the cranes' hooks: every trip up, across and down, one over another
        for (size_t c = 0; c < u.cranes_.size(); c++) {
            const U::Crane& cr = u.cranes_[c];
            if (cr.raise > 0.5f) continue;
            for (int k = 0; k < 4; k++) {
                std::vector<vec3> p;
                const float h = hash2((int)c, k), x0 = cr.x - 2.4f + 1.6f * k, x1 = cr.x + (h - 0.5f) * 9.f;
                const float top = BOOM_Y - 1.6f - 0.8f * k;
                for (int i = 0; i <= 36; i++) {
                    const float v = i / 36.f;
                    const float up = smoothstepf(0.f, 0.3f, v), dn = smoothstepf(0.7f, 1.f, v), ac = smoothstepf(0.15f, 0.85f, v);
                    p.push_back(vec3(lerpf(x0, x1, ac) + 0.5f * std::sin(v * 13.f + k), Y_F + 1.f + (top - Y_F - 1.f) * up - (top - DECK_Y - 4.f) * dn, lerpf(-72.f, -52.f, ac)));
                }
                const float f = saturate(r * 0.5f - 0.25f * k + (k ? 0.f : 1.f));
                addRibbon(p, 0.f, f, 0.12f, k == 0 ? W : k == 1 ? A : k == 2 ? red : A, 0.5f * leave);
            }
        }
        for (const Trail& tr : trails) {
            const float a = t - tr.birth;
            if (a <= 0.f) continue;
            const float head = easeOut(a / tr.draw), tail = smoothstepf(tr.life * 0.45f, tr.life, a);
            addRibbon(tr.p, tail * 0.98f, head, tr.w, tr.col, 0.75f * (1.f - 0.75f * tail) * leave);
        }
        for (const Spark& s : sparks) {
            const float k = 1.f - s.age / s.life;
            std::vector<vec3> p = {s.p - s.v * 0.045f, s.p};
            addRibbon(p, 0.f, 1.f, 0.045f, lerp(vec3(1.f, 0.25f, 0.04f), vec3(1.f, 0.8f, 0.45f), k), 1.3f * std::sqrt(k) * leave);
        }
        const float fb = r - 4.f * std::floor(r / 4.f);
        if (on && fb < 1.6f)
            for (int s = -1; s <= 1; s += 2)
                for (int q = 0; q < 2; q++) {
                    std::vector<vec3> p;
                    for (int i = 0; i <= 24; i++) {
                        const float an = (t - 0.2f * (1.f - i / 24.f)) * 17.f * s + q * PI;
                        p.push_back(vec3(s * 17.f + 2.6f * std::cos(an), 2.5f + 2.6f * std::sin(an), -11.f));
                    }
                    addRibbon(p, 0.f, 1.f, 0.16f, vec3(1.f, 0.55f, 0.2f), 1.2f * (1.f - smoothstepf(1.3f, 1.6f, fb)));
                }
    }

    void draw(const mat4& vp, float clipY, bool upload) {
        if (ribbon.empty()) return;
        glUseProgram(prog_);
        ugl::setMat(prog_, "uVP", vp);
        ugl::set1f(prog_, "uClipY", clipY);
        ugl::set1f(prog_, "uEyeZ", eye.z);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        if (upload) glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(ribbon.size() * sizeof(float)), ribbon.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(ribbon.size() / 9));
    }

private:
    float glow_[2] = {0.f, 0.f};
    static float hash2(int a, int b, int c = 0) {
        return (splitmix64((uint64_t)(a + 512) * 73856093ull ^ (uint64_t)(b + 512) * 19349663ull ^ (uint64_t)(c + 512) * 83492791ull) >> 40) * (1.0f / 16777216.0f);
    }
    static float easeOut(float x) { x = 1.f - saturate(x); return 1.f - x * x * x; }
    struct Trail { std::vector<vec3> p; vec3 col; float w, birth, draw, life; };
    std::vector<Trail> trails;
    struct Spark { vec3 p, v; float age, life; };
    std::vector<Spark> sparks;
    std::vector<float> ribbon; // triangles: position, across + along, color + alpha
    GLuint prog_ = 0, vao_ = 0, vbo_ = 0;
    Rng rng{0xD40B};
    // A trail, as a strip facing the eye.
    void addRibbon(const std::vector<vec3>& p, float from, float to, float w, const vec3& col, float a, bool flow = false) {
        const int m = (int)p.size();
        if (m < 2 || a <= 0.003f || to <= from) return;
        auto at = [&](float u) {
            const float x = saturate(u) * (m - 1);
            const int i = std::min(m - 2, (int)x);
            return lerp(p[i], p[i + 1], x - i);
        };
        const int seg = std::max(1, (int)std::ceil((to - from) * (m - 1)));
        vec3 pl, pr;
        float pa = 0.f;
        for (int i = 0; i <= seg; i++) {
            const float s = i / (float)seg, u = lerpf(from, to, s);
            const vec3 c = at(u);
            vec3 d = at(u + 0.01f) - at(u - 0.01f);
            const vec3 sd = cross(d, eye - c);
            const float L = length(sd);
            const vec3 side = L > 1e-5f ? sd * (1.f / L) : vec3(1, 0, 0);
            // (thin trails far off keep a pixel or two)
            const float ww = std::max(w, 0.0022f * length(eye - c));
            const vec3 l = c - side * ww, rr = c + side * ww;
            float k = a * (flow ? 0.35f + 0.65f * std::pow(0.5f + 0.5f * std::sin(u * 40.f - t * 16.f), 3.f) : 0.12f + 0.88f * s * s);
            if (flow) k *= smoothstepf(0.f, 0.05f, u) * (1.f - smoothstepf(0.93f, 1.f, u));
            if (i) {
                auto v = [&](const vec3& q, float ax, float al) { ribbon.insert(ribbon.end(), {q.x, q.y, q.z, ax, al, col.x, col.y, col.z, al}); };
                v(pl, -1, pa); v(pr, 1, pa); v(rr, 1, k);
                v(pl, -1, pa); v(rr, 1, k); v(l, -1, k);
            }
            pl = l; pr = rr; pa = k;
        }
    }
};
