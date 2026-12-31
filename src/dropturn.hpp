#pragma once
// A piece turning to the drop's color, or back (World::DropBlocks), in a world's own block shader: not a fade, a front that goes
// through its matter (poured, brushed, lit from its heart: the shader tells how far each point lies on its way). The block is given
// the color it goes to, and in a slot it does not use, `turn`: its type and how far it is, 0 while nothing changes. The seven colors
// it leaves are a uniform, set each frame. (docs/drop-colors.md, POLAR NIGHT does the same by itself.)
#include "ugl.hpp"
#include "world.hpp"

namespace dropturn {

// The slot's value for a block of this type, changed as far as `k`; k becomes the share of the color it goes to (0 or 1).
inline float of(const World::DropBlocks* d, int type, float& k) {
    if (!d || k <= 0.f || k >= 1.f) return 0.f;
    const float turn = -(1.f + (float)type + 0.98f * (d->back ? 1.f - k : k));
    k = d->back ? 0.f : 1.f;
    return turn;
}

// The colors left (`color(type, k)`, as the shader has them), for the program in use.
template <class Color> void from(GLuint program, const World::DropBlocks* d, const Color& color) {
    vec3 c[7];
    for (int i = 0; i < 7; i++) c[i] = color(i, d && d->back ? 1.f : 0.f);
    glUniform3fv(ugl::U(program, "uFrom"), 7, &c[0].x);
}

} // namespace dropturn

// (to: its color; reach: 0 where the change begins .. 1 where it ends; light: how bright the front's edge)
#define DROP_TURN_GLSL \
    "uniform vec3 uFrom[7];\n" \
    "vec3 turned(vec3 to, float turn, float reach, float light) {\n" \
    "    if (turn > -0.5) return to;\n" \
    "    float t = -turn - 1.0, front = 1.2 * fract(t) / 0.98 - 0.1, d = (reach - front) / 0.05;\n" \
    "    vec3 c = mix(to, uFrom[int(t)], smoothstep(-1.0, 0.0, d));\n" \
    "    return c + (vec3(0.3) + 0.7 * to) * light * exp(-d * d * 0.4);\n" \
    "}\n"
