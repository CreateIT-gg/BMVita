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
        pulsingAtLimit = 0;
        return;
    }

    // Keep phase through tiny fluctuations around the limit. A falling
    // reading gradually removes the pulse over the last 2% of the scale.
    const float fraction = rpm / limit;
    if (mode != 2 || fraction <= 0.98f || pulsingAtLimit != limit) pulsingAtLimit = 0;
    if (mode == 2 && rpm >= limit && !pulsingAtLimit) {
        pulseAt = now;
        pulsingAtLimit = limit;
    }
    const float t = std::clamp((fraction - 0.8f) * 5.f, 0.f, 1.f);
    float strength = t * (1.5f - 0.5f * t);
    if (pulsingAtLimit) {
        // Three cycles every two seconds. Start at the crest and never go dark.
        const float phase = float((now - pulseAt) % 2000) * (6.f * 3.14159265f / 2000.f);
        const float fade = std::clamp((fraction - 0.98f) * 50.f, 0.f, 1.f);
        strength *= 1.f - 0.32f * (1.f - std::cos(phase)) * fade * fade * (3.f - 2.f * fade);
    }

    constexpr Color amber = rgb(0xffb525), orange = rgb(0xff6908), red = rgb(0xff101b);
    const Color hue = t <= 0.5f ? mix(amber, orange, int(t * 510.f + 0.5f))
                                : mix(orange, red, int((t - 0.5f) * 510.f + 0.5f));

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
