#include "paint.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#define STB_TRUETYPE_IMPLEMENTATION
#include "../third_party/stb_truetype.h"

namespace bm {
namespace {
// Only the two bundled, trusted fonts are opened. Size and glyph count are
// bounded so custom gauge values and endless mode switching cannot grow memory.
struct Font {
    unsigned char* bytes = nullptr;
    stbtt_fontinfo info{};
    bool load(const char* name) {
        FILE* f = fopen(name, "rb");
        if (!f) return false;
        fseek(f, 0, SEEK_END);
        long n = ftell(f);
        rewind(f);
        if (n > 0 && n < 512 * 1024) bytes = (unsigned char*)malloc(n);
        bool ok = bytes && fread(bytes, 1, n, f) == (size_t)n;
        fclose(f);
        return ok && stbtt_InitFont(&info, bytes, 0);
    }
};
Font fonts[2];
struct Glyph {
    unsigned char* mask = nullptr;
    int x = 0, y = 0, w = 0, h = 0, advance = 0;
    bool ready = false;
};
// ASCII plus the degree symbol encoded as a single 0x7f internally.
Glyph glyphs[2][161][96];
Glyph& glyph(int height, Face face, unsigned char ch) {
    if (ch < 32 || ch > 127) ch = '?';
    Glyph& g = glyphs[face][height][ch - 32];
    if (g.ready) return g;
    const auto* f = &fonts[face].info;
    int capY = 1;
    stbtt_GetCodepointBox(f, 'H', nullptr, nullptr, nullptr, &capY);
    float scale = float(height) / capY;
    int cp = ch == 127 ? 176 : ch, adv = 0;
    stbtt_GetCodepointHMetrics(f, cp, &adv, nullptr);
    g.advance = int(adv * scale + 0.5f);
    g.mask = stbtt_GetCodepointBitmap(f, scale, scale, cp, &g.w, &g.h, &g.x, &g.y);
    // Give readout digits one shared width so changing values hold still.
    if (face == Display && ch >= '0' && ch <= '9') {
        int widest = 0;
        for (int digit = '0'; digit <= '9'; ++digit) {
            int width = 0;
            stbtt_GetCodepointHMetrics(f, digit, &width, nullptr);
            widest = std::max(widest, width);
        }
        const int cell = int(widest * scale + 0.5f);
        g.x += (cell - g.advance) / 2;
        g.advance = cell;
    }
    g.ready = true;
    return g;
}
} // namespace
bool Paint::init() {
#ifdef __vita__
    const char* regular = "app0:assets/Barlow-SemiBold.ttf";
    const char* bold = "app0:assets/BarlowCondensed-Bold.ttf";
#else
    const char* regular = "assets/Barlow-SemiBold.ttf";
    const char* bold = "assets/BarlowCondensed-Bold.ttf";
#endif
    if (fonts[0].load(regular) && fonts[1].load(bold)) return true;
    close();
    return false;
}
void Paint::close() {
    for (auto& font : fonts) {
        free(font.bytes);
        font = Font{};
    }
    for (auto& face : glyphs)
        for (auto& row : face)
            for (auto& g : row) {
                if (g.mask) stbtt_FreeBitmap(g.mask, nullptr);
                g = Glyph{};
            }
}
Color mix(Color a, Color b, int alpha) {
    if (alpha <= 0) return a;
    if (alpha >= 255) return b;
    unsigned t = alpha, u = 256 - t;
    return 0xff000000 | ((((a & 0xff00ff) * u + (b & 0xff00ff) * t) >> 8) & 0xff00ff) |
           ((((a & 0xff00) * u + (b & 0xff00) * t) >> 8) & 0xff00);
}
void Paint::pixel(int x, int y, Color c, int alpha) {
    if ((unsigned)x >= W || (unsigned)y >= H || alpha <= 0) return;
    auto& d = pixels[y * W + x];
    d = mix(d, c, alpha);
}
void Paint::rect(int x, int y, int w, int h, Color c) {
    int left = std::max(x, 0), right = std::min(x + w, W);
    if (right <= left) return;
    for (int i = std::max(0, y); i < std::min(y + h, H); ++i)
        std::fill(pixels + i * W + left, pixels + i * W + right, c);
}
void Paint::box(int x, int y, int w, int h, int r, Color top, Color bottom) {
    r = std::max(0, std::min(r, std::min(w, h) / 2));
    for (int i = 0; i < h; i++) {
        Color c = top == bottom ? top : mix(top, bottom, i * 255 / std::max(1, h - 1));
        const float dy = r - std::min(i, h - 1 - i) - 0.5f;
        if (dy <= 0) {
            rect(x, y + i, w, 1, c);
            continue;
        }
        rect(x + r, y + i, w - 2 * r, 1, c);
        for (int j = 0; j < r; j++) {
            const float dx = r - j - 0.5f;
            const int a = int(255 * std::clamp(r + 0.5f - sqrtf(dx * dx + dy * dy), 0.f, 1.f));
            pixel(x + j, y + i, c, a);
            pixel(x + w - 1 - j, y + i, c, a);
        }
    }
}
// Walk the major axis, limiting work to the narrow strip around a stroke.
void Paint::line(float x, float y, float x2, float y2, float width, Color c, int alpha) {
    bool flip = fabsf(y2 - y) > fabsf(x2 - x);
    if (flip) {
        std::swap(x, y);
        std::swap(x2, y2);
    }
    if (x > x2) {
        std::swap(x, x2);
        std::swap(y, y2);
    }
    float dx = x2 - x, dy = y2 - y, inv = 1.f / std::max(0.0001f, dx * dx + dy * dy);
    float slope = dx < 0.001f ? 0 : dy / dx, rad = width * 0.5f + 0.5f;
    for (int i = int(x - rad) - 1; i <= int(x2 + rad); ++i) {
        float mid = y + slope * std::clamp(i - x, 0.f, dx);
        int half = int(rad * 1.42f) + 1;
        for (int j = int(mid) - half; j <= int(mid) + half; ++j) {
            float t = std::clamp(((i - x) * dx + (j - y) * dy) * inv, 0.f, 1.f);
            float u = i - x - t * dx, v = j - y - t * dy, d = u * u + v * v;
            if (d < rad * rad)
                pixel(flip ? j : i, flip ? i : j, c, int(alpha * std::min(1.f, rad - sqrtf(d))));
        }
    }
}
void Paint::disc(float x, float y, float r, Color c) {
    for (int j = int(y - r) - 1; j <= int(y + r) + 1; j++)
        for (int i = int(x - r) - 1; i <= int(x + r) + 1; i++) {
            const float d = sqrtf((i - x) * (i - x) + (j - y) * (j - y));
            pixel(i, j, c, int(255 * std::clamp(r + 0.5f - d, 0.f, 1.f)));
        }
}
void Paint::glow(float x, float y, float r, Color c, int alpha) {
    const float inv = 1.f / (r * r);
    for (int j = int(y - r); j <= int(y + r) + 1; j++)
        for (int i = int(x - r); i <= int(x + r) + 1; i++) {
            const float q = 1.f - ((i - x) * (i - x) + (j - y) * (j - y)) * inv;
            if (q > 0) pixel(i, j, c, int(alpha * q * q));
        }
}
void Paint::dim(int top, int bottom, int level) {
    const unsigned k = std::clamp(level, 0, 256);
    for (auto *d = pixels + top * W, *end = pixels + bottom * W; d != end; ++d) {
        const Color c = *d;
        *d = 0xff000000 | ((((c & 0xff00ff) * k) >> 8) & 0xff00ff) |
             ((((c & 0xff00) * k) >> 8) & 0xff00);
    }
}
void Paint::ring(int cx, int cy, float r, float width, Color c, int alpha) {
    float inner = std::max(0.f, r - width / 2 - 0.5f), outer = r + width / 2 + 0.5f;
    for (int i = -int(outer); i <= int(outer); i++) {
        int left = int(sqrtf(std::max(0.f, inner * inner - i * i)));
        int right = int(sqrtf(outer * outer - i * i));
        for (int j = left; j <= right; j++) {
            float d = sqrtf(float(i * i + j * j));
            int a = int(alpha * std::min(1.f, std::min(d - inner, outer - d)));
            pixel(cx + j, cy + i, c, a);
            if (j) pixel(cx - j, cy + i, c, a);
        }
    }
}
int Paint::measure(int size, const char* str, Face face, int tracking) {
    int w = 0;
    for (; *str; str++)
        w += glyph(std::clamp(size, 1, 160), face, *str).advance + tracking;
    return w ? w - tracking : 0;
}
void Paint::label(int x, int cy, int size, const char* str, Color c, Align a, Face face,
                  int tracking, int limit) {
    size = std::clamp(size, 1, 160);
    int w = measure(size, str, face, tracking);
    while (limit && size > 6 && w > limit)
        w = measure(--size, str, face, tracking);
    if (a == Center) x -= w / 2;
    if (a == RightEdge) x -= w;
    for (; *str; str++) {
        auto& g = glyph(size, face, *str);
        int x0 = x + g.x, y0 = cy + size / 2 + g.y;
        if (g.mask)
            for (int j = 0; j < g.h; j++)
                for (int i = 0; i < g.w; i++)
                    pixel(x0 + i, y0 + j, c, g.mask[j * g.w + i]);
        x += g.advance + tracking;
    }
}
} // namespace bm
