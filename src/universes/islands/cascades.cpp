// ISLANDS' cascades: white water off the islands' cliffs down to the sea, a flat ribbon each, and the foam at its foot,
// plain round puffs that swell and go.
#include <algorithm>
#include <cmath>

#include "universes/islands/islands.hpp"
#include "universes/islands/shaders.hpp"

void IslandsUniverse::foamPuff(const vec3& p, float r, float tone) {
    if (r > 0.02f) foam_.push_back({p - eye_, r, tone});
}

void IslandsUniverse::buildCascades() {
    falls_.clear();
    foam_.clear();
    const float reach = gfx::effectsLow() ? 1800.f : 3200.f;
    for (const Draw& d : draws_) {
        const isl::Island& I = *d.I;
        if (d.dist > reach) continue;
        // (the water broken round an island coming loose, or back onto the sea)
        const float broke = stir_ * (1.f - smoothstepf(0.05f, 0.45f, d.up)) * smoothstepf(0.f, 0.03f, lift_.x);
        if (broke > 0.02f && d.dist < 1700.f && world_->mayFly(*d.I)) {
            const int n = gfx::effectsLow() ? 14 : 26;
            for (int k = 0; k < n; k++) {
                const float h = isl::hashf(I.seed * 11u + (uint32_t)k * 17u), a = TAU * ((float)k + 0.5f * h) / (float)n;
                const float ph = worldTime_ * (0.4f + 0.2f * h) + h * 7.f, u = ph - std::floor(ph), r = I.R * (1.08f + 0.1f * u);
                foamPuff(vec3(I.x + std::cos(a) * r, I.R * 0.05f * u, I.z + std::sin(a) * r), I.R * (0.03f + 0.05f * h * h) * std::sin(PI * u) * broke);
            }
        }
        const float near = 1.f - smoothstepf(reach * 0.75f, reach, d.dist);
        const vec3 toEye = normalize(vec3(eye_.x - I.x, 0.f, eye_.z - I.z));
        for (const isl::Island::Fall& f : I.falls) {
            const vec3 out(std::cos(f.a), 0.f, std::sin(f.a)), sd(-out.z, 0.f, out.x);
            const float open = f.always ? 1.f : smoothstepf(0.25f, 0.8f, d.up);
            if (open <= 0.f || dot(out, toEye) < -0.55f) continue;
            const float w = f.w * near * open * (1.f + 0.12f * swell_[(I.seed + (f.always ? 0u : 1u)) % 2] * std::min(d.up, 1.f));
            // from the brow over the edge, then down, leaning out a little
            const float top = f.y + 0.4f + d.off, r0 = f.r * (f.always ? 0.945f : 0.97f), r1 = f.r * 1.01f + 1.5f;
            const float lean = std::min(top * 0.10f, 9.f);
            const int N = 12;
            vec3 pl, pr;
            float pz = 0.f;
            for (int j = 0; j <= N; j++) {
                const float v = j == 0 ? 0.f : (float)(j - 1) / (N - 1);
                const float y = j == 0 ? top : (top - 0.8f) * (1.f - v);
                const float r = j == 0 ? r0 : r1 + lean * std::sqrt(v);
                const float ww = w * (1.f + 0.6f * v);
                const vec3 c = vec3(I.x, y, I.z) + out * r - eye_;
                const vec3 l = c - sd * ww, q = c + sd * ww;
                const float z = top - y;
                if (j) {
                    const float vv[6][6] = {{pl.x, pl.y, pl.z, -1.f, pz, f.seed}, {pr.x, pr.y, pr.z, 1.f, pz, f.seed}, {q.x, q.y, q.z, 1.f, z, f.seed},
                                            {pl.x, pl.y, pl.z, -1.f, pz, f.seed}, {q.x, q.y, q.z, 1.f, z, f.seed}, {l.x, l.y, l.z, -1.f, z, f.seed}};
                    falls_.insert(falls_.end(), &vv[0][0], &vv[0][0] + 36);
                }
                pl = l;
                pr = q;
                pz = z;
            }
            // the foam at its foot
            const vec3 foot = vec3(I.x, 0.f, I.z) + out * (r1 + lean);
            const int n = d.dist < 900.f ? 9 : 5;
            for (int k = 0; k < n; k++) {
                const float h = isl::hashf(I.seed * 7u + (uint32_t)k * 31u);
                const float ph = worldTime_ * (0.35f + 0.2f * h) + h * 9.f, u = ph - std::floor(ph);
                const float across = ((float)k + 0.5f) / (float)n * 2.f - 1.f;
                foamPuff(foot + sd * (across * w * 2.f) + out * (w * (0.3f + 0.9f * u) * (1.f - across * across)) + vec3(0.f, w * 0.7f * u, 0.f),
                         w * (0.65f + 0.45f * h) * std::sin(PI * std::min(1.f, 0.1f + 0.9f * u)));
            }
        }
    }
}

void IslandsUniverse::drawCascades() {
    using ugl::set1f;
    using ugl::set3f;
    using ugl::setMat;
    if (!falls_.empty()) {
        glUseProgram(progFall_);
        setCommon(progFall_);
        setMat(progFall_, "uVP", vp_);
        set1f(progFall_, "uRush", worldTime_ * 1.1f);
        glBindVertexArray(fallVao_);
        glBindBuffer(GL_ARRAY_BUFFER, fallVbo_);
        glBufferData(GL_ARRAY_BUFFER, falls_.size() * sizeof(float), falls_.data(), GL_STREAM_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(falls_.size() / 6));
    }
    if (foam_.empty()) return;
    std::sort(foam_.begin(), foam_.end(), [](const Foam& a, const Foam& b) { return dot(a.p, a.p) > dot(b.p, b.p); });
    std::vector<float> v;
    v.reserve(foam_.size() * 8);
    for (const Foam& p : foam_) {
        const float f[8] = {p.p.x, p.p.y, p.p.z, p.r, p.tone, 0.f, 0.f, 0.f};
        v.insert(v.end(), f, f + 8);
    }
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); // (the alpha marks the pieces only)
    glDepthMask(GL_FALSE);
    glUseProgram(progFoam_);
    setCommon(progFoam_);
    setMat(progFoam_, "uVP", vp_);
    set3f(progFoam_, "uRight", right_);
    set3f(progFoam_, "uUp", up_);
    glBindVertexArray(foamVao_);
    glBindBuffer(GL_ARRAY_BUFFER, foamVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLES, 0, 6, (GLsizei)foam_.size());
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}
