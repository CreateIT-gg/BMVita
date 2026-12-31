#pragma once

#include "paint.h"

namespace bm {

struct ShiftLight {
    // Overlay a freshly rendered frame. RPM is the current unsmoothed reading.
    // Modes: 0 off, 1 steady glow, 2 glow that pulses, slow in yellow and
    // fast in red at the limit.
    void draw(Paint& p, uint32_t now, float rpm, bool fresh, int limit, int mode);

  private:
    uint32_t last = 0;
    float phase = 0;              // cycles, 0 is the crest
    int pulsing = 0, atLimit = 0; // the limit each state began with
};

} // namespace bm
