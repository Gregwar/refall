#pragma once
// PIXEL's drop, SUN RINGS: the sun (the city's moon) rings like a bell. On each beat a circle of its light leaves it and widens
// through the sky, a broader one on the bar, two tones of the place laid on its dithered bands; the ranges stand before them,
// the water mirrors them. They thin out under the HUD's letters. At the drop's end no new one leaves and those on their way fade in a second.
#include <vector>

#include "universes/pixel/canvas.hpp"
#include "universes/pixel/variants.hpp"

namespace pixu {

struct Box { int x0, y0, x1, y1; }; // canvas pixels, x1 and y1 excluded

class Rings {
public:
    void start(double beat); // the drop's first beat
    void stop() { on_ = false; }
    void step(double beat, float dt);
    bool any() const { return on_ || !rings_.empty(); }
    // On the sky of a place already on the canvas (rows above `bottom`), round its sun; thinner over `letters`.
    void draw(Canvas& cv, Theme place, int sunX, int sunY, int bottom, const std::vector<Box>& letters) const;

private:
    struct Ring { double born; bool broad, first; float out; }; // out: seconds since the drop's end, for those it left behind
    bool on_ = false;
    double beat_ = 0, first_ = 0, next_ = 0;
    std::vector<Ring> rings_;
};

} // namespace pixu
