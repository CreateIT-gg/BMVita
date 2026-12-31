#pragma once

#include "paint.h"

namespace bm {

struct ShiftLight {
    // Overlay a freshly rendered frame. RPM is the current unsmoothed reading.
    // Modes: 0 off, 1 steady glow, 2 glow with a red pulse at the limit.
    void draw(Paint& p, uint32_t now, float rpm, bool fresh, int limit, int mode);

  private:
    uint32_t pulseAt = 0;
    int pulsingAtLimit = 0;
};

} // namespace bm
