#include "shift.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace bm;

namespace {
constexpr Color black = rgb(0);
Color pixels[W * H];
Paint canvas;
ShiftLight lamp;

int red(Color c) {
    return c & 255;
}
int green(Color c) {
    return (c >> 8) & 255;
}
Color draw(uint32_t ms, float rpm, int mode = 2, bool fresh = true, int limit = 6500) {
    std::fill(pixels, pixels + W * H, black);
    lamp.draw(canvas, ms, rpm, fresh, limit, mode);
    return pixels[W / 2];
}
void dark() {
    assert(std::all_of(pixels, pixels + W * H, [](Color c) { return c == black; }));
}
} // namespace

int main() {
    canvas.pixels = pixels;
    draw(0, 5200);
    dark();
    draw(0, 8000, 0);
    dark();
    draw(0, 8000, 3);
    dark();
    draw(0, 8000, 2, true, 0);
    dark();
    draw(0, 8000, 2, true, -1);
    dark();
    draw(0, NAN);
    dark();
    draw(0, INFINITY);
    dark();
    draw(0, -1);
    dark();

    // The first quarter RPM above the start point must not cause a flash.
    assert(red(draw(0, 5200.25f)) < 3);
    const Color amber = draw(0, 5525);
    const Color orange = draw(0, 5850);
    const Color crest = draw(0, 6500);
    assert(red(amber) > 50 && red(amber) < red(orange) && red(orange) < red(crest));
    assert(green(amber) * red(orange) > green(orange) * red(amber));
    assert(red(crest) == 255 && green(crest) < 30);
    assert(pixels[W / 2] == pixels[(H - 1) * W + W / 2]);
    assert(pixels[W / 2] == pixels[H / 2 * W] && pixels[W / 2] == pixels[H / 2 * W + W - 1]);
    for (int i = 1; i <= 36; ++i)
        assert(red(pixels[i * W + W / 2]) <= red(pixels[(i - 1) * W + W / 2]));
    assert(red(pixels[8 * W + 8]) > red(pixels[8 * W + W / 2]));
    for (int y = 36; y < H - 36; ++y)
        for (int x = 36; x < W - 36; ++x)
            assert(pixels[y * W + x] == black);

    // Small RPM jitter must not repeatedly restart a bright pulse.
    const Color trough = draw(333, 6499.75f);
    assert(red(trough) > 70 && red(trough) < 120);
    assert(std::abs(red(draw(334, 6500)) - red(trough)) <= 2);
    assert(draw(667, 7000) == crest);
    assert(draw(2000, 6500) == crest);
    draw(2010, 6300);
    assert(draw(2333, 6500) == crest);

    // Stale readings reset immediately, as do mode and threshold changes.
    draw(2350, 7000, 2, false);
    dark();
    assert(draw(2666, 6500) == crest);
    assert(draw(2999, 7000, 2, true, 7000) == crest);
    assert(draw(3332, 7500, 1, true, 7000) == crest);
    assert(draw(3665, 7100, 1, true, 7000) == crest);
    assert(draw(3998, 7400, 2, true, 7000) == crest);
    draw(5000, 6500, 0);
    assert(draw(UINT32_MAX - 100, 6900) == crest);
    assert(std::abs(red(draw(232, 6750)) - red(trough)) <= 2);

    // A bright label stays bright. Preserve exact pixels beyond the band.
    std::fill(pixels, pixels + W * H, rgb(0x103060));
    pixels[4] = rgb(0xffffff);
    lamp.draw(canvas, 500, 6500, true, 6500, 1);
    assert(pixels[4] == rgb(0xffffff));
    assert(pixels[36 * W + 36] == rgb(0x103060));
    assert(red(pixels[5]) > 16 && green(pixels[5]) >= 48);
    puts("Shift light tests passed.");
}
