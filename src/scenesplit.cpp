#define SCENESPLIT_REAL_GL
#include "scenesplit.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include "ugl.hpp"

namespace scenesplit {
namespace {

// ---- A recorded stream: each command a small copyable call in an arena, its data (uniform arrays, buffers) in another.
enum Kind : uint8_t {
    K_STATE,   // a state's change: run again where a share resumes
    K_UNIFORM, // the same (only its last value before that point)
    K_UPLOAD,  // a buffer's data: run once (again if something else uploaded to that buffer since)
    K_DRAW     // run once: a draw, a clear, a blit
};
enum DrawType : uint8_t { D_OTHER, D_ARRAYS, D_ELEMENTS, D_ARRAYS_INST, D_ELEMENTS_INST, D_BLIT, D_CLEAR };

struct Attrib { GLuint index; GLint n; GLenum type; GLboolean norm; GLsizei stride; size_t off; GLuint vbo; GLuint divisor; bool on; };
struct Draw {
    DrawType type = D_OTHER;
    GLenum mode = 0, itype = 0;
    GLint first = 0;
    GLsizei count = 0, inst = 0;
    size_t off = 0;
    GLuint program = 0, fbo = 0, vao = 0, arrayBuf = 0;
    GLint vp[4] = {0, 0, 0, 0};
    GLint sc[4] = {0, 0, 0, 0};
    bool scissor = false;
    int attrib0 = 0, attribN = 0; // the instanced attributes as they stand (Stream::attribs)
    double cost = 0;
    int parts = 1;
    bool bands = false;
};
struct Cmd {
    Kind kind;
    uint32_t at;                    // in the arena
    void (*run)(const uint8_t* call, const uint8_t* data);
    uint32_t key0 = 0, key1 = 0;    // a uniform's program and location; an upload's buffer
    int draw = -1;
};
struct Group { uint64_t key; int first, last; }; // draws in a row of one program into one framebuffer

struct Stream {
    std::vector<uint8_t> calls, data;
    std::vector<Cmd> cmds;
    std::vector<Draw> draws;
    std::vector<Attrib> attribs;
    std::vector<Group> groups;
    void clear() { calls.clear(); data.clear(); cmds.clear(); draws.clear(); attribs.clear(); groups.clear(); }
};

enum Mode { M_OFF, M_RECORD, M_DISCARD };
thread_local Mode g_mode = M_OFF;
thread_local Stream* g_rec = nullptr;
thread_local Stream* g_late = nullptr; // in a dropped frame: the buffers' data and the vertex arrays' setup, for the next drawing

// What the stream's draws need to know of the state (followed at every call, recorded or not)
struct Track {
    GLuint program = 0, vao = 0, arrayBuf = 0, fbo = 0;
    GLint vp[4] = {0, 0, 1, 1}, sc[4] = {0, 0, 1, 1};
    bool scissor = false;
    std::unordered_map<GLuint, std::vector<Attrib>> vaos;
};
thread_local Track g_t;
int g_pending = 0;                                         // the scenes being drawn over several frames
std::unordered_map<GLuint, uint64_t> g_touched;            // the buffers uploaded outside, and when
uint64_t g_clock = 0;

bool g_timers = false;
void (*g_pause)() = nullptr;

template <class F> Cmd& push(Kind kind, F f) {
    static_assert(std::is_trivially_copyable<F>::value, "a plain call");
    Stream& s = *g_rec;
    Cmd c;
    c.kind = kind;
    const size_t a = (s.calls.size() + 7) & ~size_t(7);
    s.calls.resize(a + sizeof(F));
    std::memcpy(s.calls.data() + a, &f, sizeof(F));
    c.at = (uint32_t)a;
    c.run = [](const uint8_t* call, const uint8_t* data) {
        alignas(F) unsigned char b[sizeof(F)];
        std::memcpy(b, call, sizeof(F));
        (*reinterpret_cast<F*>(b))(data);
    };
    s.cmds.push_back(c);
    return s.cmds.back();
}
uint32_t keep(const void* d, size_t n) {
    Stream& s = *g_rec;
    const size_t a = (s.data.size() + 15) & ~size_t(15);
    s.data.resize(a + n);
    if (d && n) std::memcpy(s.data.data() + a, d, n);
    return (uint32_t)a;
}
// true: the call is dealt with (recorded by `f`, or dropped)
template <class F> bool routed(Kind kind, F f) {
    if (g_mode == M_OFF) return false;
    if (g_mode == M_RECORD) push(kind, f);
    return true;
}
template <class F> bool uniform(GLint loc, F f) {
    if (g_mode == M_OFF) return false;
    if (g_mode == M_RECORD && loc >= 0) {
        Cmd& c = push(K_UNIFORM, f);
        c.key0 = g_t.program;
        c.key1 = (uint32_t)loc;
    }
    return true;
}
std::vector<Attrib>& vaoNow() { return g_t.vaos[g_t.vao]; }
Attrib& attrib(GLuint i) {
    auto& v = vaoNow();
    for (Attrib& a : v)
        if (a.index == i) return a;
    v.push_back({i, 4, GL_FLOAT, GL_FALSE, 0, 0, 0, 0, false});
    return v.back();
}
// a vertex array's or a buffer's setup: in a dropped frame, kept for the next drawing (it may be done only once)
template <class F> bool setup(Kind kind, uint32_t key, F f) {
    if (g_mode == M_OFF) return false;
    Stream* const rec = g_rec;
    if (g_mode == M_DISCARD) g_rec = g_late;
    push(kind, f).key0 = key;
    g_rec = rec;
    return true;
}

bool routedDraw(Draw d) {
    if (g_mode == M_OFF) return false;
    if (g_mode == M_DISCARD) return true;
    Stream& s = *g_rec;
    d.program = g_t.program;
    d.fbo = g_t.fbo;
    d.vao = g_t.vao;
    d.arrayBuf = g_t.arrayBuf;
    std::memcpy(d.vp, g_t.vp, sizeof(d.vp));
    std::memcpy(d.sc, g_t.sc, sizeof(d.sc));
    d.scissor = g_t.scissor;
    if (d.type == D_ARRAYS_INST || d.type == D_ELEMENTS_INST) {
        d.attrib0 = (int)s.attribs.size();
        for (const Attrib& a : vaoNow())
            if (a.on && a.divisor) s.attribs.push_back(a);
        d.attribN = (int)s.attribs.size() - d.attrib0;
    }
    s.draws.push_back(d);
    Cmd c;
    c.kind = K_DRAW;
    c.at = 0;
    c.run = nullptr;
    c.draw = (int)s.draws.size() - 1;
    s.cmds.push_back(c);
    return true;
}
size_t indexSize(GLenum t) { return t == GL_UNSIGNED_INT ? 4 : t == GL_UNSIGNED_SHORT ? 2 : 1; }

void drawRange(const Stream& s, const Draw& d, GLint first, GLsizei count, GLsizei inst0, GLsizei inst) {
    if (inst0 > 0)
        for (int i = 0; i < d.attribN; i++) {
            const Attrib& a = s.attribs[d.attrib0 + i];
            const size_t step = a.stride ? (size_t)a.stride : (size_t)a.n * 4;
            glBindBuffer(GL_ARRAY_BUFFER, a.vbo);
            glVertexAttribPointer(a.index, a.n, a.type, a.norm, a.stride, (const void*)(a.off + step * (size_t)(inst0 / (GLsizei)a.divisor)));
        }
    const void* idx = (const void*)(d.off + (size_t)first * indexSize(d.itype));
    switch (d.type) {
    case D_ARRAYS: glDrawArrays(d.mode, d.first + first, count); break;
    case D_ARRAYS_INST: glDrawArraysInstanced(d.mode, d.first + first, count, inst); break;
    case D_ELEMENTS: glDrawElements(d.mode, count, d.itype, idx); break;
    case D_ELEMENTS_INST: glDrawElementsInstanced(d.mode, count, d.itype, idx, inst); break;
    default: break;
    }
    if (inst0 > 0) {
        for (int i = 0; i < d.attribN; i++) {
            const Attrib& a = s.attribs[d.attrib0 + i];
            glBindBuffer(GL_ARRAY_BUFFER, a.vbo);
            glVertexAttribPointer(a.index, a.n, a.type, a.norm, a.stride, (const void*)a.off);
        }
        glBindBuffer(GL_ARRAY_BUFFER, d.arrayBuf);
    }
}

bool sliceable(const Draw& d) {
    return d.type == D_ARRAYS || d.type == D_ELEMENTS || d.type == D_ARRAYS_INST || d.type == D_ELEMENTS_INST;
}
bool instancesSplit(const Draw& d, int parts) {
    if (d.type != D_ARRAYS_INST && d.type != D_ELEMENTS_INST) return false;
    return d.attribN > 0 && d.inst >= parts * 2;
}
bool rangeSplit(const Draw& d, int parts) {
    return (d.type == D_ARRAYS || d.type == D_ELEMENTS) && d.mode == GL_TRIANGLES && d.count >= 300 * parts;
}

// part `k` of a draw's d.parts
void drawPart(const Stream& s, const Draw& d, int k) {
    if (d.parts <= 1) {
        drawRange(s, d, 0, d.count, 0, d.inst);
    } else if (d.bands) {
        const GLint* r = d.scissor ? d.sc : d.vp;
        const GLint y0 = r[1] + (GLint)((int64_t)r[3] * k / d.parts), y1 = r[1] + (GLint)((int64_t)r[3] * (k + 1) / d.parts);
        if (y1 <= y0) return;
        if (!d.scissor) glEnable(GL_SCISSOR_TEST);
        glScissor(r[0], y0, r[2], y1 - y0);
        drawRange(s, d, 0, d.count, 0, d.inst);
        if (!d.scissor) glDisable(GL_SCISSOR_TEST);
        else glScissor(r[0], r[1], r[2], r[3]);
    } else if (instancesSplit(d, d.parts)) {
        const GLsizei a = (GLsizei)((int64_t)d.inst * k / d.parts), b = (GLsizei)((int64_t)d.inst * (k + 1) / d.parts);
        // (whole steps of every divisor)
        drawRange(s, d, 0, d.count, a, b - a);
    } else {
        const GLsizei tri = d.count / 3, a = (GLsizei)((int64_t)tri * k / d.parts), b = (GLsizei)((int64_t)tri * (k + 1) / d.parts);
        drawRange(s, d, a * 3, (k + 1 == d.parts ? d.count - a * 3 : (b - a) * 3), 0, 0);
    }
}

// ---- What each group of draws costs (ms), learned from the GPU's timers
struct Timing { double ms = -1; };
std::unordered_map<uint64_t, Timing> g_ms;
struct Query { GLuint q; uint64_t key; double part; }; // part: the share of the group it timed
std::vector<Query> g_queries;
std::vector<GLuint> g_freeQ;
constexpr GLenum Q_TIME = 0x88BF, Q_RESULT = 0x8866, Q_AVAILABLE = 0x8867;

void readQueries() {
    size_t n = 0;
    for (; n < g_queries.size(); n++) {
        GLuint ready = 0;
        glGetQueryObjectuiv(g_queries[n].q, Q_AVAILABLE, &ready);
        if (!ready) break;
        GLuint ns = 0;
        glGetQueryObjectuiv(g_queries[n].q, Q_RESULT, &ns);
        Timing& t = g_ms[g_queries[n].key];
        const double ms = ns * 1e-6 / g_queries[n].part;
        t.ms = t.ms < 0 ? ms : t.ms * 0.4 + ms * 0.6;
        g_freeQ.push_back(g_queries[n].q);
    }
    g_queries.erase(g_queries.begin(), g_queries.begin() + (std::ptrdiff_t)n);
}

double guess(const Draw& d) {
    const double area = std::max(1, d.vp[2]) * (double)std::max(1, d.vp[3]);
    if (d.type == D_BLIT) return 0.4 * area / 2.07e6 + 0.02;
    if (d.type == D_CLEAR) return 0.03;
    if (d.count <= 6 && d.inst <= 1) return 1.0 * area / 2.07e6 + 0.02;
    return 0.02 + 5e-7 * d.count * (double)std::max<GLsizei>(1, d.inst);
}

GLuint g_warpProg = 0;
const char* WARP_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex, uDepth;
uniform mat4 uM;       // from the copy's clip space to this frame's
uniform float uHasDepth, uZ;
void main() {
    // where this pixel was in the copy: found by its depth there, in two steps
    vec2 q = vUv;
    for (int i = 0; i < 2; i++) {
        float z = uHasDepth > 0.5 ? texture(uDepth, clamp(q, 0.0, 1.0)).r : uZ;
        vec4 p = uM * vec4(vec3(q, z) * 2.0 - 1.0, 1.0);
        vec2 at = p.xy / max(p.w, 1e-9) * 0.5 + 0.5;
        q += vUv - at;
    }
    // (beyond what was drawn, as it stood: a border stretched out would streak)
    if (any(lessThan(q, vec2(0.0))) || any(greaterThan(q, vec2(1.0)))) q = vUv;
    frag = texture(uTex, q);
}
)";

bool invert(const mat4& m, double out[16]) {
    double a[4][8];
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 8; c++) a[r][c] = c < 4 ? (double)m.at(r, c) : (c - 4 == r ? 1.0 : 0.0);
    for (int i = 0; i < 4; i++) {
        int p = i;
        for (int r = i + 1; r < 4; r++)
            if (std::fabs(a[r][i]) > std::fabs(a[p][i])) p = r;
        if (std::fabs(a[p][i]) < 1e-300) return false;
        std::swap(a[i], a[p]);
        const double k = 1.0 / a[i][i];
        for (int c = 0; c < 8; c++) a[i][c] *= k;
        for (int r = 0; r < 4; r++) {
            if (r == i) continue;
            const double f = a[r][i];
            for (int c = 0; c < 8; c++) a[r][c] -= f * a[i][c];
        }
    }
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++) out[c * 4 + r] = a[r][4 + c];
    return true;
}

} // namespace

void setTimers(bool on, void (*pause)()) {
    g_timers = on;
    g_pause = pause;
}

// =====================================================================================================
// A scene
// =====================================================================================================

struct Scene::Impl {
    Stream s, late;
    int n = 1;
    bool pending = false;  // a drawing begun, not whole
    bool ready = false;    // something whole to show
    bool skip = false;     // this frame's second drawing of the scene
    bool used = false;     // between begin and end, recording or not
    double time = -1e300;
    size_t cmd = 0;
    int part = 0;          // the next one, in the command's draw
    double total = 0, done = 0;
    int left = 0;          // the frames left
    uint64_t began = 0;
    int cycles = 0;
    struct Out { ugl::Target copy; GLuint tex = 0; bool depth = false; };
    std::vector<Out> outs;
    std::vector<ugl::Target> warped; // the targets seen from this frame's camera
    bool warpOn = false;
    mat4 vpDrawn, vpShown;
    double eyeDrawn[3] = {0, 0, 0}, eyeShown[3] = {0, 0, 0};
    bool hasVp = false;
    GLuint program = 0, vao = 0, arrayBuf = 0, fbo = 0; // the state where the drawing ends
    GLint vp[4] = {0, 0, 1, 1}, sc[4] = {0, 0, 1, 1};
    bool scissor = false;

    void setPending(bool v) {
        if (v != pending) g_pending += v ? 1 : -1;
        pending = v;
        if (g_pending == 0) g_touched.clear();
    }
    void plan();
    void runLate();
    void replay(bool whole);
    void copyOut(const std::vector<const ugl::Target*>& made);
};

void Scene::Impl::plan() {
    // the draws in a row of one program into one framebuffer, the key its program and how many such came before
    s.groups.clear();
    std::unordered_map<uint64_t, int> seen;
    for (int i = 0; i < (int)s.draws.size(); i++) {
        const Draw& d = s.draws[i];
        const uint64_t k = (uint64_t)d.program << 40 | (uint64_t)d.type << 20;
        const bool same = !s.groups.empty() && (s.groups.back().key >> 20) == (k >> 20) && s.draws[i - 1].fbo == d.fbo;
        if (same) s.groups.back().last = i;
        else s.groups.push_back({k, i, i});
    }
    for (Group& g : s.groups) g.key += (uint64_t)std::min(seen[g.key]++, 0xfffff);
    total = done = 0;
    for (const Group& g : s.groups) {
        double w = 0;
        for (int i = g.first; i <= g.last; i++) w += (s.draws[i].cost = guess(s.draws[i]));
        const auto it = g_ms.find(g.key);
        if (it != g_ms.end() && it->second.ms >= 0 && w > 0) {
            // (what the group took, shared among its draws as guessed)
            for (int i = g.first; i <= g.last; i++) s.draws[i].cost *= it->second.ms / w;
        }
        for (int i = g.first; i <= g.last; i++) total += s.draws[i].cost;
    }
    for (Draw& d : s.draws) {
        d.parts = 1;
        d.bands = false;
        if (n <= 1 || !sliceable(d) || d.cost < total / n * 0.12) continue;
        const int want = std::clamp((int)std::ceil(d.cost / (total / n * 0.08)), 2, 12 * n);
        if (instancesSplit(d, want) || rangeSplit(d, want)) d.parts = want;
        else if (d.type == D_ARRAYS && d.count <= 6) { d.parts = want; d.bands = true; } // a fullscreen pass
        else {
            d.parts = std::min(want, 3 * n); // (its vertices again for each band)
            d.bands = true;
        }
    }
}

// What the dropped frames set up, before a new drawing (a buffer filled again since: only its last data).
void Scene::Impl::runLate() {
    if (late.cmds.empty()) return;
    std::unordered_map<uint32_t, size_t> last;
    for (size_t i = 0; i < late.cmds.size(); i++)
        if (late.cmds[i].kind == K_UPLOAD && late.cmds[i].key1 == 1) last[late.cmds[i].key0] = i;
    for (const Cmd& c : s.cmds)
        if (c.kind == K_UPLOAD && c.key1 == 1) last[c.key0] = late.cmds.size(); // (filled whole in this drawing)
    glBindVertexArray(0);
    for (size_t i = 0; i < late.cmds.size(); i++) {
        const Cmd& c = late.cmds[i];
        if (c.kind == K_UPLOAD) {
            const auto it = last.find(c.key0);
            if (c.key0 && it != last.end() && it->second > i) continue;
        }
        c.run(late.calls.data() + c.at, late.data.data());
    }
    late.clear();
    // (the vertex arrays and buffers bound as the stream expects them: it binds its own)
    glBindVertexArray(0);
}

void Scene::Impl::replay(bool whole) {
    const uint8_t* calls = s.calls.data();
    const uint8_t* data = s.data.data();
    auto run = [&](const Cmd& c) { c.run(calls + c.at, data); };
    // ---- where it resumes: the state as it stood there
    if (cmd > 0 || part > 0) {
        std::unordered_map<uint64_t, size_t> last;
        for (size_t i = 0; i < cmd; i++)
            if (s.cmds[i].kind == K_UNIFORM) last[(uint64_t)s.cmds[i].key0 << 32 | s.cmds[i].key1] = i;
        for (size_t i = 0; i < cmd; i++) {
            const Cmd& c = s.cmds[i];
            if (c.kind == K_STATE) run(c);
            else if (c.kind == K_UNIFORM && last[(uint64_t)c.key0 << 32 | c.key1] == i) run(c);
            else if (c.kind == K_UPLOAD) {
                const auto it = g_touched.find(c.key0);
                if (it != g_touched.end() && it->second > began) run(c); // (something else's data in it since)
            }
        }
    }
    // ---- this frame's share
    const double to = whole || left <= 1 ? 1e300 : done + (total - done) / left;
    // (what each group costs, measured now and then: the frame's own timer stopped)
    const bool measure = g_timers && g_queries.empty() && (whole || cycles % 60 == 0);
    if (measure && g_pause) g_pause();
    size_t gi = 0;
    bool open = false;
    double openAt = 0, openCost = 0;
    auto close = [&] {
        if (!open) return;
        glEndQuery(Q_TIME);
        open = false;
        const double part = openCost > 0 ? (done - openAt) / openCost : 1.0;
        g_queries.back().part = std::min(part, 1.0);
        if (part < 0.2) { // (cut by the share's end: too little of it to tell)
            g_freeQ.push_back(g_queries.back().q);
            g_queries.pop_back();
        }
    };
    while (cmd < s.cmds.size()) {
        const Cmd& c = s.cmds[cmd];
        if (c.kind != K_DRAW) { run(c); cmd++; continue; }
        const Draw& d = s.draws[c.draw];
        if (done >= to) break;
        if (measure) {
            while (gi < s.groups.size() && c.draw > s.groups[gi].last) gi++;
            const Group& g = s.groups[gi];
            // (a group drawn in one go in this frame)
            if (c.draw == g.first && part == 0 && g_queries.size() < 96) {
                close();
                GLuint q = 0;
                if (g_freeQ.empty()) glGenQueries(1, &q);
                else { q = g_freeQ.back(); g_freeQ.pop_back(); }
                openCost = 0;
                for (int i = g.first; i <= g.last; i++) openCost += s.draws[i].cost;
                openAt = done;
                glBeginQuery(Q_TIME, q);
                open = true;
                g_queries.push_back({q, g.key, 1.0});
            } else if (c.draw == g.first && part == 0) close();
        }
        if (d.type == D_OTHER || d.type == D_BLIT || d.type == D_CLEAR) {
            run(c);
            done += d.cost;
            cmd++;
        } else {
            for (; part < d.parts && done < to; part++) {
                drawPart(s, d, part);
                done += d.cost / d.parts;
            }
            if (part < d.parts) break;
            part = 0;
            cmd++;
        }
    }
    close();
    left--;
    // ---- the state as the scene's drawing leaves it
    if (cmd < s.cmds.size()) {
        std::unordered_map<uint64_t, size_t> last;
        for (size_t i = cmd; i < s.cmds.size(); i++)
            if (s.cmds[i].kind == K_UNIFORM) last[(uint64_t)s.cmds[i].key0 << 32 | s.cmds[i].key1] = i;
        for (size_t i = cmd; i < s.cmds.size(); i++) {
            const Cmd& c = s.cmds[i];
            if (c.kind == K_STATE) run(c);
            else if (c.kind == K_UNIFORM && last[(uint64_t)c.key0 << 32 | c.key1] == i) run(c);
        }
    }
}

void Scene::Impl::copyOut(const std::vector<const ugl::Target*>& made) {
    GLint rd = 0, dr = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &rd);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &dr);
    const bool sc = glIsEnabled(GL_SCISSOR_TEST);
    if (sc) glDisable(GL_SCISSOR_TEST);
    if (outs.size() != made.size()) {
        for (Out& o : outs) o.copy.destroy();
        outs.assign(made.size(), Out());
    }
    for (size_t i = 0; i < made.size(); i++) {
        const ugl::Target& t = *made[i];
        Out& o = outs[i];
        const bool depth = i == 0 && t.depthFormat;
        if (o.copy.w != t.w || o.copy.h != t.h || !o.copy.fbo || o.depth != depth || o.tex != t.tex) {
            GLint tex0 = 0;
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
            o.copy.create(t.w, t.h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
            if (depth) o.copy.attachDepthTexture(t.depthFormat);
            glBindTexture(GL_TEXTURE_2D, (GLuint)tex0);
            o.depth = depth;
            o.tex = t.tex;
        }
        glBindFramebuffer(GL_READ_FRAMEBUFFER, t.fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, o.copy.fbo);
        glBlitFramebuffer(0, 0, t.w, t.h, 0, 0, t.w, t.h, depth ? GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT : GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)rd);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)dr);
    if (sc) glEnable(GL_SCISSOR_TEST);
}

Direct::Direct() : mode_((int)g_mode) { g_mode = M_OFF; }
Direct::~Direct() { g_mode = (Mode)mode_; }

Scene::Scene() : p_(new Impl) {}
Scene::~Scene() {
    reset();
    for (auto& o : p_->outs) o.copy.destroy();
    for (ugl::Target& t : p_->warped) t.destroy();
}

void Scene::reset() {
    p_->setPending(false);
    p_->ready = false;
}

void Scene::begin(int n, double time) {
    Impl& w = *p_;
    if (n < 1) n = 1;
    if (n == 1 || g_mode != M_OFF) { // (whole, straight)
        w.setPending(false);
        w.ready = false;
        w.n = 1;
        w.used = false;
        return;
    }
    w.used = true;
    w.n = n;
    w.skip = w.ready && time == w.time;
    w.time = time;
    if (w.skip || w.pending) {
        g_mode = M_DISCARD;
        g_late = &w.late;
        return;
    }
    w.s.clear();
    g_rec = &w.s;
    g_mode = M_RECORD;
}

void Scene::end(std::initializer_list<const ugl::Target*> made, const mat4* vp, const vec3* eye, float zFar) {
    Impl& w = *p_;
    if (!w.used) return;
    w.used = false;
    const bool fresh = g_mode == M_RECORD;
    g_mode = M_OFF;
    g_rec = g_late = nullptr;
    const std::vector<const ugl::Target*> list(made);
    if (fresh) {
        w.program = g_t.program; w.vao = g_t.vao; w.arrayBuf = g_t.arrayBuf; w.fbo = g_t.fbo;
        std::memcpy(w.vp, g_t.vp, sizeof(w.vp));
        std::memcpy(w.sc, g_t.sc, sizeof(w.sc));
        w.scissor = g_t.scissor;
        w.runLate();
        readQueries();
        w.plan();
        w.cmd = 0;
        w.part = 0;
        w.left = w.n;
        w.began = ++g_clock;
        w.cycles++;
        w.setPending(true);
        w.hasVp = vp != nullptr;
        if (vp) w.vpDrawn = *vp;
        w.eyeDrawn[0] = eye ? eye->x : 0.0;
        w.eyeDrawn[1] = eye ? eye->y : 0.0;
        w.eyeDrawn[2] = eye ? eye->z : 0.0;
    }
    if (!w.skip) {
        w.replay(!w.ready);
        if (w.cmd >= w.s.cmds.size()) {
            w.setPending(false);
            w.copyOut(list);
            w.vpShown = w.vpDrawn;
            std::memcpy(w.eyeShown, w.eyeDrawn, sizeof(w.eyeShown));
            w.ready = true;
        }
    } else {
        // (only the state as the scene's drawing leaves it)
        const size_t c0 = w.cmd;
        w.cmd = 0;
        const int p0 = w.part;
        w.part = 0;
        for (const Cmd& c : w.s.cmds)
            if (c.kind == K_STATE || c.kind == K_UNIFORM) c.run(w.s.calls.data() + c.at, w.s.data.data());
        w.cmd = c0;
        w.part = p0;
    }
    g_t.program = w.program; g_t.vao = w.vao; g_t.arrayBuf = w.arrayBuf; g_t.fbo = w.fbo;
    std::memcpy(g_t.vp, w.vp, sizeof(w.vp));
    std::memcpy(g_t.sc, w.sc, sizeof(w.sc));
    g_t.scissor = w.scissor;

    // ---- seen from where the camera is now
    w.warpOn = false;
    if (!vp || !w.hasVp || w.outs.empty()) return;
    double inv[16];
    if (!invert(w.vpShown, inv)) return;
    // this frame's view-projection, moved by how far the eye went since (vp * translate(eye then - eye now))
    double A[4][4];
    const double d[3] = {w.eyeShown[0] - (eye ? eye->x : 0.0), w.eyeShown[1] - (eye ? eye->y : 0.0), w.eyeShown[2] - (eye ? eye->z : 0.0)};
    for (int r = 0; r < 4; r++) {
        for (int k = 0; k < 4; k++) A[r][k] = vp->at(r, k);
        A[r][3] += A[r][0] * d[0] + A[r][1] * d[1] + A[r][2] * d[2];
    }
    float M[16];
    double far = 0;
    for (int c = 0; c < 4; c++)
        for (int r = 0; r < 4; r++) {
            double v = 0;
            for (int k = 0; k < 4; k++) v += A[r][k] * inv[c * 4 + k];
            M[c * 4 + r] = (float)v;
        }
    // (how far the copy's corners move: nothing to do where the camera stands still)
    for (int i = 0; i < 8; i++) {
        const double x = i & 1 ? 0.9 : -0.9, y = i & 2 ? 0.9 : -0.9, z = i & 4 ? 1.0 : 0.9;
        double p[4];
        for (int r = 0; r < 4; r++) p[r] = M[r] * x + M[4 + r] * y + M[8 + r] * z + M[12 + r];
        if (p[3] <= 1e-9) return;
        far = std::max(far, std::max(std::fabs(p[0] / p[3] - x) * w.outs[0].copy.w, std::fabs(p[1] / p[3] - y) * w.outs[0].copy.h));
    }
    if (far < 0.05 || !(far < 1e4)) return;
    const ugl::Target& src = w.outs[0].copy;
    GLint act = 0, tex0 = 0, tex1 = 0, prog = 0, vao = 0, fb = 0;
    glGetIntegerv(GL_ACTIVE_TEXTURE, &act);
    glActiveTexture(GL_TEXTURE1);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex1);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fb);
    GLint vpOld[4];
    glGetIntegerv(GL_VIEWPORT, vpOld);
    const bool blend = glIsEnabled(GL_BLEND), dep = glIsEnabled(GL_DEPTH_TEST), cull = glIsEnabled(GL_CULL_FACE), sc = glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    if (!g_warpProg) g_warpProg = ugl::program(ugl::FULLSCREEN_VS, WARP_FS, "world split warp");
    glUseProgram(g_warpProg);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, w.outs[0].depth ? src.depthTex : src.tex);
    glActiveTexture(GL_TEXTURE0);
    glUniform1i(glGetUniformLocation(g_warpProg, "uTex"), 0);
    glUniform1i(glGetUniformLocation(g_warpProg, "uDepth"), 1);
    glUniform1f(glGetUniformLocation(g_warpProg, "uHasDepth"), w.outs[0].depth ? 1.f : 0.f);
    glUniform1f(glGetUniformLocation(g_warpProg, "uZ"), zFar);
    glUniformMatrix4fv(glGetUniformLocation(g_warpProg, "uM"), 1, GL_FALSE, M);
    static GLuint empty = 0;
    if (!empty) glGenVertexArrays(1, &empty);
    glBindVertexArray(empty);
    // (all of them moved alike: their bloom with the scene, by the first one's depth)
    w.warped.resize(w.outs.size());
    for (size_t i = 0; i < w.outs.size(); i++) {
        const ugl::Target& from = w.outs[i].copy;
        ugl::Target& to = w.warped[i];
        if (to.w != from.w || to.h != from.h || !to.fbo) to.create(from.w, from.h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
        glBindFramebuffer(GL_FRAMEBUFFER, to.fbo);
        glViewport(0, 0, to.w, to.h);
        glBindTexture(GL_TEXTURE_2D, from.tex);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, (GLuint)tex1);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, (GLuint)tex0);
    glActiveTexture((GLenum)act);
    glUseProgram((GLuint)prog);
    glBindVertexArray((GLuint)vao);
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)fb);
    glViewport(vpOld[0], vpOld[1], vpOld[2], vpOld[3]);
    if (blend) glEnable(GL_BLEND);
    if (dep) glEnable(GL_DEPTH_TEST);
    if (cull) glEnable(GL_CULL_FACE);
    if (sc) glEnable(GL_SCISSOR_TEST);
    w.warpOn = true;
}

const ugl::Target& Scene::target(const ugl::Target& made) const {
    const Impl& w = *p_;
    if (w.n <= 1 || !w.ready) return made;
    for (size_t i = 0; i < w.outs.size(); i++)
        if (w.outs[i].tex == made.tex) return w.warpOn && i < w.warped.size() ? w.warped[i] : w.outs[i].copy;
    return made;
}
// The warp's program built and drawn once at the start (not at a split scene's first frame, in play).
void prebuild() {
    if (!g_warpProg) g_warpProg = ugl::program(ugl::FULLSCREEN_VS, WARP_FS, "world split warp");
    ugl::Target t;
    t.create(4, 4, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    ugl::Target o; // (made before the textures are bound: a target's making leaves its own bound)
    o.create(4, 4, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    glUseProgram(g_warpProg);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, t.tex);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, t.tex);
    glUniform1i(glGetUniformLocation(g_warpProg, "uTex"), 0);
    glUniform1i(glGetUniformLocation(g_warpProg, "uDepth"), 1);
    const float I[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    glUniformMatrix4fv(glGetUniformLocation(g_warpProg, "uM"), 1, GL_FALSE, I);
    glBindFramebuffer(GL_FRAMEBUFFER, o.fbo);
    glViewport(0, 0, 4, 4);
    static GLuint empty = 0;
    if (!empty) glGenVertexArrays(1, &empty);
    glBindVertexArray(empty);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    t.destroy();
    o.destroy();
}

GLuint Scene::tex(const ugl::Target& made) const { return target(made).tex; }
GLuint Scene::depth(const ugl::Target& made) const {
    const Impl& w = *p_;
    if (w.n <= 1 || !w.ready) return made.depthTex;
    for (const auto& o : w.outs)
        if (o.tex == made.tex && o.depth) return o.copy.depthTex;
    return made.depthTex;
}

// =====================================================================================================
// The routed calls
// =====================================================================================================

void UseProgram(GLuint p) {
#ifdef REFALL_WEB
    if (ugl::g_building && p) ugl::beforeUse(p);
#endif
    g_t.program = p;
    if (!routed(K_STATE, [=](const uint8_t*) { glUseProgram(p); })) glUseProgram(p);
}
void BindVertexArray(GLuint v) {
    g_t.vao = v;
    if (!setup(K_STATE, 0, [=](const uint8_t*) { glBindVertexArray(v); })) glBindVertexArray(v);
}
void DeleteVertexArrays(GLsizei n, const GLuint* v) {
    for (GLsizei i = 0; i < n; i++) g_t.vaos.erase(v[i]);
    glDeleteVertexArrays(n, v);
}
void BindBuffer(GLenum t, GLuint b) {
    if (t == GL_ARRAY_BUFFER) g_t.arrayBuf = b;
    if (!setup(K_STATE, 0, [=](const uint8_t*) { glBindBuffer(t, b); })) glBindBuffer(t, b);
}
namespace {
// a buffer's data, kept in the stream (in a dropped frame: in the next drawing's)
template <class F> void upload(GLuint b, bool whole, const void* d, size_t n, F make) {
    Stream* const rec = g_rec;
    if (g_mode == M_DISCARD) g_rec = g_late;
    const uint32_t at = keep(d, d ? n : 0);
    make(at, b, whole);
    g_rec = rec;
}
} // namespace
void BufferData(GLenum t, GLsizeiptr n, const void* d, GLenum u) {
    if (g_mode == M_OFF) {
        glBufferData(t, n, d, u);
        if (g_pending > 0 && t == GL_ARRAY_BUFFER) g_touched[g_t.arrayBuf] = ++g_clock;
        return;
    }
    const bool has = d != nullptr;
    // (bound again: it may be run again later)
    upload(t == GL_ARRAY_BUFFER ? g_t.arrayBuf : 0, true, d, (size_t)n, [=](uint32_t at, GLuint b, bool whole) {
        Cmd& c = push(K_UPLOAD, [=](const uint8_t* data) {
            if (b) glBindBuffer(t, b);
            glBufferData(t, n, has ? data + at : nullptr, u);
        });
        c.key0 = b;
        c.key1 = whole ? 1 : 0;
    });
}
void BufferSubData(GLenum t, GLintptr o, GLsizeiptr n, const void* d) {
    if (g_mode == M_OFF) {
        glBufferSubData(t, o, n, d);
        if (g_pending > 0 && t == GL_ARRAY_BUFFER) g_touched[g_t.arrayBuf] = ++g_clock;
        return;
    }
    upload(t == GL_ARRAY_BUFFER ? g_t.arrayBuf : 0, false, d, (size_t)n, [=](uint32_t at, GLuint b, bool) {
        Cmd& c = push(K_UPLOAD, [=](const uint8_t* data) {
            if (b) glBindBuffer(t, b);
            glBufferSubData(t, o, n, data + at);
        });
        c.key0 = b;
    });
}
void VertexAttribPointer(GLuint i, GLint n, GLenum t, GLboolean norm, GLsizei stride, const void* off) {
    {
        Attrib& a = attrib(i);
        a.n = n; a.type = t; a.norm = norm; a.stride = stride; a.off = (size_t)off; a.vbo = g_t.arrayBuf;
    }
    if (!setup(K_STATE, 0, [=](const uint8_t*) { glVertexAttribPointer(i, n, t, norm, stride, off); })) glVertexAttribPointer(i, n, t, norm, stride, off);
}
void EnableVertexAttribArray(GLuint i) {
    attrib(i).on = true;
    if (!setup(K_STATE, 0, [=](const uint8_t*) { glEnableVertexAttribArray(i); })) glEnableVertexAttribArray(i);
}
void DisableVertexAttribArray(GLuint i) {
    attrib(i).on = false;
    if (!setup(K_STATE, 0, [=](const uint8_t*) { glDisableVertexAttribArray(i); })) glDisableVertexAttribArray(i);
}
void VertexAttribDivisor(GLuint i, GLuint d) {
    attrib(i).divisor = d;
    if (!setup(K_STATE, 0, [=](const uint8_t*) { glVertexAttribDivisor(i, d); })) glVertexAttribDivisor(i, d);
}
#define STATE(name, params, args) \
    void name params { if (!routed(K_STATE, [=](const uint8_t*) { gl##name args; })) gl##name args; }
STATE(ActiveTexture, (GLenum t), (t))
STATE(BindTexture, (GLenum t, GLuint x), (t, x))
STATE(BindSampler, (GLuint u, GLuint s), (u, s))
STATE(FramebufferTexture2D, (GLenum t, GLenum a, GLenum tt, GLuint x, GLint l), (t, a, tt, x, l))
STATE(FramebufferTextureLayer, (GLenum t, GLenum a, GLuint x, GLint l, GLint layer), (t, a, x, l, layer))
STATE(ReadBuffer, (GLenum b), (b))
STATE(DepthMask, (GLboolean m), (m))
STATE(DepthFunc, (GLenum f), (f))
STATE(DepthRange, (GLdouble n, GLdouble f), (n, f))
STATE(ColorMask, (GLboolean r, GLboolean g, GLboolean b, GLboolean a), (r, g, b, a))
STATE(BlendFunc, (GLenum s, GLenum d), (s, d))
STATE(BlendFuncSeparate, (GLenum s, GLenum d, GLenum sa, GLenum da), (s, d, sa, da))
STATE(BlendEquation, (GLenum e), (e))
STATE(BlendColor, (GLfloat r, GLfloat g, GLfloat b, GLfloat a), (r, g, b, a))
STATE(CullFace, (GLenum f), (f))
STATE(FrontFace, (GLenum f), (f))
STATE(PolygonOffset, (GLfloat f, GLfloat u), (f, u))
STATE(StencilFunc, (GLenum f, GLint r, GLuint m), (f, r, m))
STATE(StencilOp, (GLenum a, GLenum b, GLenum c), (a, b, c))
STATE(ClearColor, (GLfloat r, GLfloat g, GLfloat b, GLfloat a), (r, g, b, a))
STATE(ClearDepth, (GLdouble d), (d))
#undef STATE
void TexParameteri(GLenum t, GLenum p, GLint v) {
    if (!routed(K_STATE, [=](const uint8_t*) { glTexParameteri(t, p, v); })) glTexParameteri(t, p, v);
}
void DrawBuffer(GLenum b) {
    if (!routed(K_STATE, [=](const uint8_t*) { glDrawBuffer(b); })) glDrawBuffer(b);
}
void DrawBuffers(GLsizei n, const GLenum* b) {
    if (g_mode == M_OFF) { glDrawBuffers(n, b); return; }
    if (g_mode == M_DISCARD) return;
    const uint32_t at = keep(b, sizeof(GLenum) * (size_t)n);
    push(K_STATE, [=](const uint8_t* data) { glDrawBuffers(n, (const GLenum*)(data + at)); });
}
void BindFramebuffer(GLenum t, GLuint f) {
    if (t != GL_READ_FRAMEBUFFER) g_t.fbo = f;
    if (!routed(K_STATE, [=](const uint8_t*) { glBindFramebuffer(t, f); })) glBindFramebuffer(t, f);
}
void Enable(GLenum c) {
    if (c == GL_SCISSOR_TEST) g_t.scissor = true;
    if (!routed(K_STATE, [=](const uint8_t*) { glEnable(c); })) glEnable(c);
}
void Disable(GLenum c) {
    if (c == GL_SCISSOR_TEST) g_t.scissor = false;
    if (!routed(K_STATE, [=](const uint8_t*) { glDisable(c); })) glDisable(c);
}
void Viewport(GLint x, GLint y, GLsizei w, GLsizei h) {
    { g_t.vp[0] = x; g_t.vp[1] = y; g_t.vp[2] = w; g_t.vp[3] = h; }
    if (!routed(K_STATE, [=](const uint8_t*) { glViewport(x, y, w, h); })) glViewport(x, y, w, h);
}
void Scissor(GLint x, GLint y, GLsizei w, GLsizei h) {
    { g_t.sc[0] = x; g_t.sc[1] = y; g_t.sc[2] = w; g_t.sc[3] = h; }
    if (!routed(K_STATE, [=](const uint8_t*) { glScissor(x, y, w, h); })) glScissor(x, y, w, h);
}

namespace {
template <class F> bool once(DrawType type, F f) { // a clear, a blit...: in one piece
    if (g_mode == M_OFF) return false;
    if (g_mode == M_DISCARD) return true;
    Draw d;
    d.type = type;
    routedDraw(d);
    Cmd held = g_rec->cmds.back();
    g_rec->cmds.pop_back();
    push(K_DRAW, f);
    g_rec->cmds.back().draw = held.draw;
    return true;
}
} // namespace
void Clear(GLbitfield m) {
    if (!once(D_CLEAR, [=](const uint8_t*) { glClear(m); })) glClear(m);
}
void BlitFramebuffer(GLint a, GLint b, GLint c, GLint d, GLint e, GLint f, GLint g, GLint h, GLbitfield m, GLenum fl) {
    if (!once(D_BLIT, [=](const uint8_t*) { glBlitFramebuffer(a, b, c, d, e, f, g, h, m, fl); })) glBlitFramebuffer(a, b, c, d, e, f, g, h, m, fl);
}
void GenerateMipmap(GLenum t) {
    if (!once(D_OTHER, [=](const uint8_t*) { glGenerateMipmap(t); })) glGenerateMipmap(t);
}
void CopyTexSubImage2D(GLenum t, GLint l, GLint xo, GLint yo, GLint x, GLint y, GLsizei w, GLsizei h) {
    if (!once(D_OTHER, [=](const uint8_t*) { glCopyTexSubImage2D(t, l, xo, yo, x, y, w, h); })) glCopyTexSubImage2D(t, l, xo, yo, x, y, w, h);
}
void DrawArrays(GLenum m, GLint f, GLsizei c) {
    Draw d;
    d.type = D_ARRAYS; d.mode = m; d.first = f; d.count = c;
    if (!routedDraw(d)) glDrawArrays(m, f, c);
}
void DrawArraysInstanced(GLenum m, GLint f, GLsizei c, GLsizei n) {
    Draw d;
    d.type = D_ARRAYS_INST; d.mode = m; d.first = f; d.count = c; d.inst = n;
    if (!routedDraw(d)) glDrawArraysInstanced(m, f, c, n);
}
void DrawElements(GLenum m, GLsizei c, GLenum t, const void* o) {
    Draw d;
    d.type = D_ELEMENTS; d.mode = m; d.count = c; d.itype = t; d.off = (size_t)o;
    if (!routedDraw(d)) glDrawElements(m, c, t, o);
}
void DrawElementsInstanced(GLenum m, GLsizei c, GLenum t, const void* o, GLsizei n) {
    Draw d;
    d.type = D_ELEMENTS_INST; d.mode = m; d.count = c; d.itype = t; d.off = (size_t)o; d.inst = n;
    if (!routedDraw(d)) glDrawElementsInstanced(m, c, t, o, n);
}

void Uniform1f(GLint l, GLfloat a) { if (!uniform(l, [=](const uint8_t*) { glUniform1f(l, a); })) glUniform1f(l, a); }
void Uniform2f(GLint l, GLfloat a, GLfloat b) { if (!uniform(l, [=](const uint8_t*) { glUniform2f(l, a, b); })) glUniform2f(l, a, b); }
void Uniform3f(GLint l, GLfloat a, GLfloat b, GLfloat c) { if (!uniform(l, [=](const uint8_t*) { glUniform3f(l, a, b, c); })) glUniform3f(l, a, b, c); }
void Uniform4f(GLint l, GLfloat a, GLfloat b, GLfloat c, GLfloat d) { if (!uniform(l, [=](const uint8_t*) { glUniform4f(l, a, b, c, d); })) glUniform4f(l, a, b, c, d); }
void Uniform1i(GLint l, GLint a) { if (!uniform(l, [=](const uint8_t*) { glUniform1i(l, a); })) glUniform1i(l, a); }
void Uniform2i(GLint l, GLint a, GLint b) { if (!uniform(l, [=](const uint8_t*) { glUniform2i(l, a, b); })) glUniform2i(l, a, b); }
#define ARRAY(name, T, size) \
    void name(GLint l, GLsizei n, const T* v) { \
        if (g_mode == M_OFF) { gl##name(l, n, v); return; } \
        if (g_mode == M_DISCARD || l < 0) return; \
        const uint32_t at = keep(v, sizeof(T) * (size) * (size_t)n); \
        uniform(l, [=](const uint8_t* data) { gl##name(l, n, (const T*)(data + at)); }); \
    }
ARRAY(Uniform1fv, GLfloat, 1)
ARRAY(Uniform2fv, GLfloat, 2)
ARRAY(Uniform3fv, GLfloat, 3)
ARRAY(Uniform4fv, GLfloat, 4)
ARRAY(Uniform1iv, GLint, 1)
#undef ARRAY
#define MATRIX(name, size) \
    void name(GLint l, GLsizei n, GLboolean t, const GLfloat* v) { \
        if (g_mode == M_OFF) { gl##name(l, n, t, v); return; } \
        if (g_mode == M_DISCARD || l < 0) return; \
        const uint32_t at = keep(v, sizeof(GLfloat) * (size) * (size_t)n); \
        uniform(l, [=](const uint8_t* data) { gl##name(l, n, t, (const GLfloat*)(data + at)); }); \
    }
MATRIX(UniformMatrix3fv, 9)
MATRIX(UniformMatrix4fv, 16)
#undef MATRIX

} // namespace scenesplit
