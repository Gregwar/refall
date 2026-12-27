// VECTOR's lettering: a stroke font, each letter a few strokes of a beam, given to the host's text engine (text.hpp).
#include "library.hpp"
#include "universes/vector/vector.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <vector>

namespace {
// ---- Stroke font: polylines on a 4 x 6 grid (y up), in the spirit of the 1979 arcade vector fonts.
// Points are 2 digits (x, y); spaces separate points; '|' starts a new stroke.
const char* glyphStrokes(char ch) {
    switch (ch) {
    case 'A': return "00 04 26 44 40|02 42";
    case 'B': return "00 06 36 45 44 33 03|33 42 41 30 00";
    case 'C': return "46 06 00 40";
    case 'D': return "00 06 26 44 42 20 00";
    case 'E': return "46 06 00 40|03 33";
    case 'F': return "46 06 00|03 33";
    case 'G': return "46 06 00 40 42 22";
    case 'H': return "00 06|40 46|03 43";
    case 'I': return "06 46|26 20|00 40";
    case 'J': return "46 41 30 10 01 02";
    case 'K': return "00 06|46 03 40";
    case 'L': return "06 00 40";
    case 'M': return "00 06 24 46 40";
    case 'N': return "00 06 40 46";
    case 'O': return "00 06 46 40 00";
    case 'P': return "00 06 46 43 03";
    case 'Q': return "00 06 46 42 20 00|22 40";
    case 'R': return "00 06 46 43 03|13 40";
    case 'S': return "46 06 03 43 40 00";
    case 'T': return "06 46|26 20";
    case 'U': return "06 00 40 46";
    case 'V': return "06 20 46";
    case 'W': return "06 00 22 40 46";
    case 'X': return "00 46|06 40";
    case 'Y': return "06 23 46|23 20";
    case 'Z': return "06 46 00 40";
    case '0': return "00 06 46 40 00|04 42";
    case '1': return "15 26 20|10 30";
    case '2': return "06 46 43 03 00 40";
    case '3': return "06 46 40 00|13 43";
    case '4': return "06 03 43|46 40";
    case '5': return "46 06 03 43 40 00";
    case '6': return "06 00 40 43 03";
    case '7': return "06 46 41 20";
    case '8': return "00 06 46 40 00|03 43";
    case '9': return "43 03 06 46 40";
    case '-': return "13 33";
    case '+': return "13 33|22 24";
    case '=': return "12 32|14 34";
    case ':': return "22 22|24 24";
    case '.': return "20 20";
    case ',': return "21 10";
    case '\'': return "26 24";
    case '"': return "16 14|36 34";
    case '!': return "26 22|20 20";
    case '?': return "05 16 36 45 44 23 22|20 20";
    case '/': return "00 46";
    case '\\': return "06 40";
    case '(': return "36 24 22 30";
    case ')': return "16 24 22 10";
    case '[': return "36 16 10 30";
    case ']': return "16 36 30 10";
    case '<': return "35 13 31";
    case '>': return "15 33 11";
    case '#': return "16 10|36 30|04 44|02 42";
    case '%': return "00 46|05 15|31 41";
    case '&': return "40 05 16 25 03 00 20 42";
    case '*': return "13 33|22 24|12 34|14 32";
    case '_': return "00 40";
    case '@': return "42 22 24 44 40 00 06 46";
    default: return nullptr;
    }
}

// The stroke font as a font of the host's text engine: each letter's polylines stroked with a round pen, about as
// thick as a beam's core. A capital is 6 grid units tall (the em), 4 wide, 2 of spacing (the track); the middle
// dot is a dot, accented letters lose their accents.
constexpr float PEN = 0.45f; // the pen's half width, grid units

bool strokeGlyph(uint32_t cp, float px, text::Bitmap& out) {
    const float k = px / 6.f; // pixels per grid unit
    out.adv = 4.f * k;
    if (cp == ' ') return true;
    const char* st = nullptr;
    if (cp == 0xB7) st = "23 23";
    else {
        if (cp >= 128) {
            std::string u;
            if (cp < 0x800) { u += (char)(0xC0 | (cp >> 6)); u += (char)(0x80 | (cp & 0x3F)); }
            else { u += (char)(0xE0 | (cp >> 12)); u += (char)(0x80 | ((cp >> 6) & 0x3F)); u += (char)(0x80 | (cp & 0x3F)); }
            const std::string f = asciiFold(u);
            if (f.size() != 1) return false;
            cp = (unsigned char)f[0];
        }
        if (cp >= 128) return false;
        st = glyphStrokes((char)std::toupper((int)cp));
    }
    if (!st) return false;
    std::vector<vec4> segs; // grid units, y up from the baseline
    bool have = false;
    float px0 = 0, py0 = 0;
    for (const char* q = st; *q;) {
        if (*q == '|') { have = false; q++; continue; }
        if (*q == ' ') { q++; continue; }
        const float gx = (float)(q[0] - '0'), gy = (float)(q[1] - '0');
        q += 2;
        if (have) segs.push_back(vec4(px0, py0, gx, gy)); // a repeated point: a dot
        px0 = gx; py0 = gy;
        have = true;
    }
    out.ox = -PEN * k;
    out.oy = -(6.f + PEN) * k;
    out.w = (int)std::ceil((4.f + 2.f * PEN) * k);
    out.h = (int)std::ceil((6.f + 2.f * PEN) * k);
    out.cov.assign((size_t)out.w * out.h, 0);
    for (int y = 0; y < out.h; y++)
        for (int x = 0; x < out.w; x++) {
            const float gx = -PEN + (x + 0.5f) / k, gy = 6.f + PEN - (y + 0.5f) / k;
            float d = 1e9f;
            for (const vec4& s : segs) {
                const float ax = gx - s.x, ay = gy - s.y, bx = s.z - s.x, by = s.w - s.y;
                const float l2 = bx * bx + by * by;
                const float t = l2 > 1e-6f ? std::clamp((ax * bx + ay * by) / l2, 0.f, 1.f) : 0.f;
                const float dx = ax - bx * t, dy = ay - by * t;
                d = std::min(d, std::sqrt(dx * dx + dy * dy));
            }
            out.cov[(size_t)y * out.w + x] = (unsigned char)std::lround(std::clamp((PEN - d) * k + 0.5f, 0.f, 1.f) * 255.f);
        }
    return true;
}
} // namespace

text::Font* vectorFont() { return text::customFont("vector:strokes", 1.f, 0.f, strokeGlyph); }
