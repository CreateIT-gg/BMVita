#include "shift.h"
#include <algorithm>
#include <cmath>

namespace bm {
namespace {

constexpr int depth = 36;
static_assert(2 * depth < W && 2 * depth < H);

// Screen blending combines the two edges at a corner without clipping the
// gradient. On the OLED dashboard most pixels in the band are pure black.
inline void illuminate(Color& dst, Color light) {
    if (dst == rgb(0)) {
        dst = light;
        return;
    }
    auto channel = [](unsigned a, unsigned b) {
        a &= 255;
        b &= 255;
        return a + b - (a * b + 127) / 255;
    };
    dst = rgb(0) | channel(dst, light) | (channel(dst >> 8, light >> 8) << 8) |
          (channel(dst >> 16, light >> 16) << 16);
}

} // namespace

void ShiftLight::draw(Paint& p, uint32_t now, float rpm, bool fresh, int limit, int mode) {
    if (!p.pixels || !fresh || !std::isfinite(rpm) || limit <= 0 || (mode != 1 && mode != 2) ||
        rpm <= limit * 0.8f) {
        pulsing = atLimit = 0;
        return;
    }

    const float fraction = rpm / limit;
    const float t = std::clamp((fraction - 0.8f) * 5.f, 0.f, 1.f);
    float strength = 1.f - (1.f - t) * (1.f - t) * (1.f - t); // yellow already shows clearly
    if (mode == 2) {
        // Breathe slowly at first and quicken toward the limit, then jump to
        // the fast pulse. That stays below three flashes a second, the usual
        // safety guideline for flashing red.
        const bool restart = pulsing != limit;
        if (restart) phase = 0;
        if (restart || fraction <= 0.98f) atLimit = 0;
        const float rate = atLimit ? 2.8f : 0.6f + 1.f * t;
        if (!restart) phase = std::fmod(phase + float(now - last) * 0.001f * rate, 1.f);
        if (rpm >= limit && !atLimit) {
            // Start the fast pulse at its crest. Jitter around the limit does
            // not restart it until the reading drops 2%.
            atLimit = limit;
            phase = 0;
        }
        pulsing = limit;
        last = now;
        strength *= 1.f - 0.32f * (1.f - std::cos(phase * 6.2831853f)); // never fully dark
    } else {
        pulsing = atLimit = 0;
    }

    // Hold yellow long enough to notice, then pass through orange to red.
    constexpr Color yellow = rgb(0xffd21a), orange = rgb(0xff7408), red = rgb(0xff101b);
    const auto blend = [t](Color a, Color b, float from, float to) {
        return mix(a, b, int(std::clamp((t - from) / (to - from), 0.f, 1.f) * 255.f + 0.5f));
    };
    const Color hue = t <= 0.6f ? blend(yellow, orange, 0.2f, 0.6f) : blend(orange, red, 0.6f, 1.f);

    // Compute only one profile per frame. A tight rim sits on a wide,
    // soft falloff. Skip the fully transparent rows at low brightness.
    Color band[depth];
    int n = 0;
    for (; n < depth; ++n) {
        const float broad = 1.f - float(n) / depth;
        const float tight = std::max(0.f, 1.f - float(n) / 11.f);
        const float rim = n < 2 ? 1.f : (n == 2 ? 0.25f : 0.f);
        const float energy = 0.5f * broad * broad * broad + 0.22f * tight * tight + 0.28f * rim;
        const int alpha = int(255.f * strength * energy + 0.5f);
        if (alpha < 2) break;
        band[n] = mix(rgb(0), hue, alpha);
    }
    if (!n) return;
    for (int i = 0; i < n; ++i) {
        Color* top = p.pixels + i * W;
        Color* bottom = p.pixels + (H - 1 - i) * W;
        for (int x = 0; x < W; ++x) {
            illuminate(top[x], band[i]);
            illuminate(bottom[x], band[i]);
        }
    }
    for (int y = 0; y < H; ++y) {
        Color* row = p.pixels + y * W;
        for (int i = 0; i < n; ++i) {
            illuminate(row[i], band[i]);
            illuminate(row[W - 1 - i], band[i]);
        }
    }
}

} // namespace bm
