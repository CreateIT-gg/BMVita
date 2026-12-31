#include "dashboard.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace bm {
namespace {
constexpr Color white = rgb(0xf4f8ff), muted = rgb(0x9dadc4), soft = rgb(0xc4d3e8),
                border = rgb(0x2a3b52), night = rgb(0x080e18);
struct Palette {
    const char* name;
    Color main, alt, hot;
};
constexpr Palette palettes[] = {{"Sunset", rgb(0xff793e), rgb(0x55e4dd), rgb(0xff405c)},
                                {"Glacier", rgb(0x47d8ff), rgb(0x9896ff), rgb(0x347ffc)},
                                {"Matcha", rgb(0xacf95c), rgb(0x35e3ae), rgb(0xffcb49)},
                                {"Arcade", rgb(0xff6ab3), rgb(0x68ddff), rgb(0xb181ff)},
                                {"Rally", rgb(0xffd651), rgb(0xeef6ff), rgb(0xff6349)}};
struct Range {
    const char* unit;
    float from, to;
    int divisions, precision, scaleDigits;
};
struct Instrument {
    const char *name, *caption;
    Range us, metric;
};
constexpr Range degF = {"\177F", 50, 300, 5, 0, 0}, degC = {"\177C", 0, 150, 6, 0, 0};
constexpr Range v = {"V", 8, 18, 5, 1, 0}, pct = {"%", 0, 100, 5, 0, 0},
                trim = {"%", -20, 20, 8, 1, 0};
constexpr Range lambda = {"ratio", 0.6f, 1.4f, 8, 2, 1};
constexpr Instrument instruments[COUNT] = {
    {"BOOST",
     "Intake manifold pressure minus ambient",
     {"psi", -10, 25, 7, 1, 0},
     {"bar", -1, 2, 6, 2, 1}},
    {"OIL TEMP", "Engine oil temperature", degF, degC},
    {"COOLANT", "Engine coolant temperature", degF, degC},
    {"INTAKE", "Intake air temperature", {"\177F", 0, 200, 5, 0, 0}, {"\177C", -20, 100, 6, 0, 0}},
    {"VOLTAGE", "Control module supply voltage", v, v},
    {"LOAD", "Calculated engine load", pct, pct},
    {"FUEL RAIL", "Fuel rail gauge pressure", {"psi", 0, 4000, 8, 0, 0}, {"bar", 0, 250, 5, 0, 0}},
    {"LAMBDA", "Wideband equivalence ratio, sensor 1", lambda, lambda},
    {"SHORT TRIM", "Short-term fuel trim, bank 1", trim, trim},
    {"LONG TRIM", "Long-term fuel trim, bank 1", trim, trim}};
Range scale(Gauge g, bool metric) {
    return metric ? instruments[g].metric : instruments[g].us;
}
float units(Gauge g, bool metric, float x) {
    if (g == BOOST) return x * (metric ? 0.01f : 0.14503774f);
    if (!metric) {
        if (g == OIL || g == COOLANT || g == INTAKE) return x * 1.8f + 32.f;
        if (g == RAIL) return x * 14.503774f;
    }
    return x;
}
float portion(Range r, float x) {
    return std::clamp((x - r.from) / (r.to - r.from), 0.f, 1.f);
}
struct Number {
    char str[24];
    Number(Gauge g, bool metric, float value, bool valid = true) {
        if (!valid) {
            strcpy(str, "--");
            return;
        }
        auto r = scale(g, metric);
        float x = units(g, metric, value);
        if (fabsf(x) < (r.precision == 0 ? 0.5f : r.precision == 1 ? 0.05f : 0.005f)) x = 0;
        snprintf(str, sizeof str, "%.*f", r.precision, (double)x);
    }
};

constexpr int cx = 480, cy = 277;
struct Ray {
    float x, y;
    explicit Ray(float t) {
        const float angle = (140 + 260 * t) * 0.01745329252f;
        x = cosf(angle);
        y = sinf(angle);
    }
    void mark(Paint& p, float from, float to, float width, Color c, int a = 255) const {
        p.line(cx + x * from, cy + y * from, cx + x * to, cy + y * to, width, c, a);
    }
};

void badge(Paint& p, int x, int y, int w, const char* title, Color c) {
    p.box(x, y - 16, w, 32, 16, mix(night, c, 59), mix(night, c, 50));
    p.box(x + 1, y - 15, w - 2, 30, 15, mix(night, c, 22), mix(night, c, 17));
    p.disc(x + 17, y, 4, c);
    p.label(x + 28, y, 11, title, c, LeftEdge, Sans, 1, w - 40);
}
void stripe(Paint& p, int x, int y, Color c) {
    for (int i = 0; i < 20; i++)
        p.rect(x + 10 - i / 2, y - 10 + i, 8, 1, c);
}

void panel(Paint& p, int x, int y, int w, int h, Color edge) {
    p.box(x, y + 3, w, h, 16, rgb(0x040812), rgb(0x040812));
    p.box(x, y, w, h, 16, edge, mix(edge, night, 105));
    p.box(x + 1, y + 1, w - 2, h - 2, 15, rgb(0x172436), rgb(0x0d1726));
}
} // namespace

void Dashboard::draw() {
    const auto& a = palettes[cfg.theme];
    if (cachedTheme != cfg.theme) {
        auto dest = p.pixels;
        p.pixels = backdrop;
        for (int y = 0; y < H; y++) {
            auto base = mix(rgb(0x101b2c), rgb(0x050a13), std::min(y, 440) * 255 / 440);
            p.rect(0, y, W, 1, base);
            // Subtle machined texture confined to the negative space.
            if (y > 68 && y < 490)
                for (int x = (y % 2) * 3; x < W; x += 6)
                    if (y % 4 == 0) p.pixel(x, y, soft, 14);
        }
        p.rect(0, 66, W, 1, border);
        p.rect(0, 490, W, 1, border);
        p.rect(0, 491, W, 53, night);
        cachedTheme = cfg.theme;
        cachedDial = -1;
        p.pixels = dest;
    }
    memcpy(p.pixels, backdrop, sizeof backdrop);
    header();
    if (screen == Setup || screen == Address || screen == Exit)
        garage();
    else if (screen == Arrange || cfg.layout == 1)
        grid();
    else if (cfg.layout == 2)
        trace();
    else
        drive();
    footer();
    if (message && now - toastAt < 1500) {
        int width = p.measure(13, message) + 48;
        p.box(cx - width / 2, 438, width, 39, 18, a.alt, a.alt);
        p.label(cx, 458, 13, message, night, Center);
    }
}

void Dashboard::header() {
    const auto& a = palettes[cfg.theme];
    stripe(p, 24, 33, a.alt);
    stripe(p, 35, 33, white);
    stripe(p, 46, 33, a.main);
    p.label(72, 32, 25, "BM", white, LeftEdge, Display);
    p.label(72 + p.measure(25, "BM", Display), 32, 25, "Vita", a.main, LeftEdge, Display);
    p.rect(171, 20, 1, 26, border);
    p.label(187, 33, 11, "COOPER S", soft, LeftEdge, Sans, 2);
    if (screen == Run) {
        const char* tabs[] = {"DRIVE", "GRID", "TRACE"};
        for (int i = 0; i < 3; i++) {
            int x = 361 + 118 * i;
            p.label(x, 34, 13, tabs[i], i == cfg.layout ? white : muted, Center, Sans, 2);
            if (i == cfg.layout) {
                p.box(x - 39, 63, 78, 4, 2, a.main, a.main);
                for (int j = 0; j < 14; j++)
                    p.rect(x - 38, 62 - j, 76, 1, mix(backdrop[(62 - j) * W], a.main, 28 - 2 * j));
            }
        }
    } else
        p.label(cx, 33, 15, screen == Arrange ? "ARRANGE GAUGES" : "GARAGE", white, Center, Sans,
                3);
    if (demo)
        badge(p, 797, 33, 139, "SIMULATOR", a.main);
    else {
        int w = std::min(252, p.measure(11, transport.status(), Sans, 1) + 50);
        badge(p, 936 - w, 33, w, transport.status(), transport.connected() ? a.alt : rgb(0xffbd5e));
    }
}

void Dashboard::footer() {
    const auto& a = palettes[cfg.theme];
    if (screen != Run) {
        const char* s =
            screen == Arrange
                ? "L / R    Slot         D-PAD    Gauge         X    Assign         O    Cancel"
            : screen == Address ? "LEFT / RIGHT    Field       UP / DOWN    Value       L / R    "
                                  "+/-10       X    Save       O    Cancel"
            : screen == Exit    ? "X    Close BMVita                 O    Return"
                                : "D-PAD    Change        X    Choose        TRIANGLE    Vita "
                               "Settings        O    Back";
        p.label(cx, 517, 13, s, soft, Center, Sans, 0, 910);
        return;
    }
    auto key = [&](int x, int w, const char* name, const char* label) {
        p.box(x, 506, w, 22, 6, rgb(0x33465e), rgb(0x233248));
        p.label(x + w / 2, 517, 10, name, white, Center, Sans, 1);
        p.label(x + w + 10, 517, 12, label, soft);
    };
    key(26, 53, "L / R", "Gauge");
    p.line(203, 511, 215, 523, 2.5f, rgb(0x79baff));
    p.line(203, 523, 215, 511, 2.5f, rgb(0x79baff));
    p.label(229, 517, 12, cfg.layout == 0 ? "Arrange" : cfg.layout == 1 ? "Focus" : "Drive", soft);
    p.box(353, 509, 16, 16, 3, rgb(0xff87cb), rgb(0xff87cb));
    p.rect(355, 511, 12, 12, night);
    p.label(382, 517, 12, "Layout", soft);
    p.line(504, 509, 495, 524, 2, rgb(0x5ae9b9));
    p.line(504, 509, 513, 524, 2, rgb(0x5ae9b9));
    p.line(495, 524, 513, 524, 2, rgb(0x5ae9b9));
    p.label(526, 517, 12, "Theme", soft);
    key(634, 62, "SELECT", "Reset");
    key(809, 56, "START", "Garage");
    p.disc(944, 517, 3, a.main);
}

void Dashboard::icon(Gauge g, int x, int y, Color c) {
    auto l = [&](int i, int j, int k, int m) { p.line(x + i, y + j, x + k, y + m, 2, c); };
    switch (g) {
    case OIL:
        l(-11, -3, -6, 4);
        l(-6, 4, 3, 4);
        l(3, 4, 10, -4);
        l(10, -4, 3, -1);
        l(3, -1, -1, -4);
        l(-1, -4, -11, -4);
        l(-4, -4, -4, -8);
        l(-8, -8, 0, -8);
        p.disc(x + 10, y + 4, 2, c);
        break;
    case INTAKE:
        for (int i = -1; i < 2; i++) {
            int d = i * 6;
            l(-9, d, 6 - abs(i) * 3, d);
            l(6 - abs(i) * 3, d, 9 - abs(i) * 3, d - 3);
        }
        break;
    case COOLANT:
        l(-3, -9, -3, 1);
        p.ring(x - 3, y + 2, 3, 2, c);
        l(1, -7, 5, -7);
        l(1, -3, 4, -3);
        for (int j = -10; j < 10; j += 5)
            l(j, 8 - ((j + 10) / 5 % 2) * 2, j + 5, 6 + ((j + 10) / 5 % 2) * 2);
        break;
    case VOLTAGE:
        l(-10, -5, 10, -5);
        l(10, -5, 10, 7);
        l(10, 7, -10, 7);
        l(-10, -5, -10, 7);
        l(-7, -8, -4, -8);
        l(4, -8, 7, -8);
        l(-7, 1, -3, 1);
        l(3, 1, 7, 1);
        l(5, -1, 5, 3);
        break;
    case RAIL:
        l(-9, -8, 5, -8);
        l(-8, -7, -8, 8);
        l(3, -7, 3, 8);
        l(-10, 8, 5, 8);
        l(-8, -1, 3, -1);
        l(3, 3, 9, 3);
        l(9, 3, 9, -4);
        l(9, -4, 6, -6);
        break;
    case LAMBDA:
        l(-6, -9, -3, -9);
        l(-3, -9, 6, 8);
        l(-1, -5, -8, 8);
        l(6, 8, 8, 8);
        break;
    case LOAD:
        for (int i = 0; i < 4; i++)
            p.rect(x - 10 + i * 6, y + 2 - i * 4, 3, 6 + i * 4, c);
        break;
    case BOOST:
        p.ring(x, y, 8, 2, c);
        l(-2, 2, 5, -5);
        p.disc(x, y, 2, c);
        break;
    default:
        l(-10, 0, -5, 0);
        l(-5, 0, -1, -8);
        l(-1, -8, 3, 8);
        l(3, 8, 6, 0);
        l(6, 0, 10, 0);
        break;
    }
}

void Dashboard::graph(Gauge g, int x, int y, int w, int h, Color c, bool large) {
    const auto& s = series[g];
    const int n = large ? Series::N : 60;
    const auto r = scale(g, cfg.metric);
    float lo = r.from, hi = r.to;
    if (!large) {
        lo = 1e9f;
        hi = -1e9f;
        for (int i = Series::N - n; i < Series::N; i++) {
            float v = units(g, cfg.metric, s.at(i));
            if (!std::isfinite(v)) continue;
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        if (hi < lo) return;
        float pad = std::max(0.14f * (hi - lo), 0.013f * (r.to - r.from));
        lo -= pad;
        hi += pad;
    }
    float px = 0, py = 0;
    bool prev = false;
    for (int j = 0; j < n; j++) {
        float v = units(g, cfg.metric, s.at(j + Series::N - n));
        if (!std::isfinite(v)) {
            prev = false;
            continue;
        }
        float tx = x + float(w * j) / (n - 1),
              ty = y + h - std::clamp((v - lo) / (hi - lo), 0.f, 1.f) * h;
        if (prev) {
            for (int i = int(px); i < int(tx); i++) {
                float y0 = py + (ty - py) * std::clamp((i + 0.5f - px) / (tx - px), 0.f, 1.f);
                for (int k = int(y0) + 1; k < y + h; k++)
                    p.pixel(i, k, c, 60 * (y + h - k) / h);
            }
            p.line(px, py, tx, ty, large ? 3.f : 2.f, c);
        }
        if (j == n - 1) {
            p.disc(int(tx), int(ty), large ? 5 : 3, c);
            p.disc(int(tx), int(ty), large ? 2 : 1, white);
        }
        px = tx;
        py = ty;
        prev = true;
    }
}

void Dashboard::face(Gauge g) {
    const auto& a = palettes[cfg.theme];
    auto r = scale(g, cfg.metric);
    auto v = data.get(g);
    const int id = int(g) + (cfg.metric ? COUNT : 0);
    if (cachedDial != id) {
        // Base dial with a beveled bezel and a fine tick at every division.
        p.disc(cx, cy, 198, rgb(0x060c14));
        for (int j = -192; j <= 192; j++) {
            int k = int(sqrtf(float(192 * 192 - j * j)));
            Color tint = mix(rgb(0x18283d), rgb(0x080e19), (j + 192) * 255 / 384);
            p.rect(cx - k, cy + j, 2 * k + 1, 1, tint);
        }
        p.ring(cx, cy, 196, 2, rgb(0x34465e));
        p.ring(cx, cy, 191, 2, rgb(0x23344d));
        p.ring(cx, cy, 155, 1, rgb(0x3c506b));
        for (int j = 123; j <= 175; j++) {
            Color tone = mix(rgb(0x18283d), rgb(0x080e19), (j + 192) * 255 / 384);
            p.rect(cx - 63, cy + j, 126, 1, tone);
        }
        p.ring(cx, cy, 113, 1, rgb(0x27394d));
        p.ring(cx, cy, 109, 1, rgb(0x07111b));
        for (int i = 0; i <= r.divisions * 5; i++) {
            float t = float(i) / (r.divisions * 5);
            bool major = i % 5 == 0;
            Ray ray(t);
            ray.mark(p, major ? 157 : 163, 171, major ? 3.f : 1.5f, major ? white : muted);
            if (major) {
                char number[16];
                snprintf(number, sizeof number, "%.*f", r.scaleDigits,
                         (double)(r.from + (r.to - r.from) * t));
                p.label(cx + int(135 * ray.x), cy + int(135 * ray.y), 14, number, soft, Center,
                        Display, 0, 49);
            }
        }
        for (int i = 0; i < 96; i++)
            Ray(float(i) / 95).mark(p, 178, 185, 5.2f, rgb(0x35465b));
        p.label(cx, cy - 64, 14, instruments[g].name, soft, Center, Sans, 2, 162);
        p.label(cx, cy + 67, 19, r.unit, a.main, Center, Sans, 1);
        for (int j = 0; j < 400; j++)
            memcpy(dial + 400 * j, p.pixels + (cy - 200 + j) * W + cx - 200, 400 * sizeof(Color));
        cachedDial = id;
    } else {
        for (int j = 0; j < 400; j++)
            memcpy(p.pixels + (cy - 200 + j) * W + cx - 200, dial + 400 * j, 400 * sizeof(Color));
    }
    if (v.valid) {
        float t = portion(r, units(g, cfg.metric, v.value));
        for (int i = 0; i <= int(t * 95); i++) {
            float q = float(i) / 95;
            auto col = mix(a.alt, a.main, int(q * 420));
            if (q > 0.61f) col = mix(a.main, a.hot, int((q - 0.61f) * 650));
            Ray ray(q);
            ray.mark(p, 176, 187, 7, col, 40);
            ray.mark(p, 178, 185, 5.2f, col);
        }
        Ray peak(portion(r, units(g, cfg.metric, v.high)));
        peak.mark(p, 176, 190, 2.6f, white);
        Ray pointer(t);
        pointer.mark(p, 146, 187, 14, a.main, 42);
        pointer.mark(p, 149, 186, 8, a.main, 85);
        for (int k = -5; k <= 5; k++) {
            p.line(cx + 148 * pointer.x - pointer.y * k, cy + 148 * pointer.y + pointer.x * k,
                   cx + 188 * pointer.x, cy + 188 * pointer.y, 1.8f, a.main);
        }
        pointer.mark(p, 151, 186, 2, white);
    }
    p.label(cx, cy, 82, Number(g, cfg.metric, v.value, v.valid).str, white, Center, Display, -2,
            200);
    if (v.valid) {
        p.label(cx, cy + 132, 10, "PEAK", muted, Center, Sans, 2);
        p.label(cx, cy + 159, 23, Number(g, cfg.metric, v.high).str, a.main, Center, Display);
    } else {
        p.label(cx, cy + 145, 12, data.supported(g) ? "NO DATA" : "UNAVAILABLE", muted, Center,
                Sans, 1, 132);
    }
}

void Dashboard::drive() {
    const auto& a = palettes[cfg.theme];
    face(cfg.slots[0]);
    for (int i = 0; i < 4; i++) {
        int x = i < 2 ? 24 : 704, y = 92 + 192 * (i % 2);
        Gauge g = cfg.slots[i + 1];
        auto v = data.get(g);
        auto r = scale(g, cfg.metric);
        Color c = i == 0 || i == 3 ? a.main : a.alt;
        panel(p, x, y, 232, 177, border);
        icon(g, x + 30, y + 30, c);
        p.label(x + 52, y + 30, 13, instruments[g].name, soft, LeftEdge, Sans, 1, 164);
        auto val = Number(g, cfg.metric, v.value, v.valid);
        int sz = 49;
        int lim = 181 - p.measure(17, r.unit);
        while (sz > 22 && p.measure(sz, val.str, Display, -1) > lim)
            sz--;
        p.label(x + 19, y + 84, sz, val.str, white, LeftEdge, Display, -1);
        int u = x + 30 + p.measure(sz, val.str, Display, -1);
        p.label(u, y + 84 + sz / 2 - 9, 17, r.unit, muted);
        if (!v.valid)
            p.label(x + 20, y + 143, 11, data.supported(g) ? "AWAITING DATA" : "UNAVAILABLE", muted,
                    LeftEdge, Sans, 1);
        else if (!cfg.bars)
            graph(g, x + 20, y + 125, 191, 35, c, false);
        else {
            float t = portion(r, units(g, cfg.metric, v.value));
            for (int j = 0; j < 24; j++)
                p.rect(x + 20 + j * 8, y + 134, 6, 17, j + 0.5f < t * 24 ? c : border);
        }
    }
}

void Dashboard::grid() {
    const auto& a = palettes[cfg.theme];
    bool edit = screen == Arrange;
    if (edit) {
        const char* slots[] = {"Center", "Top left", "Bottom left", "Top right", "Bottom right"};
        for (int i = 0; i < 5; i++) {
            int x = 80 + 160 * i;
            if (i == slot) p.box(x + 3, 77, 154, 34, 10, a.main, a.main);
            p.label(x + 80, 94, 13, slots[i], i == slot ? night : soft, Center);
        }
    }
    int top = edit ? 123 : 85, step = (474 - top + 1) / 2;
    for (int i = 0; i < COUNT; i++) {
        Gauge g = Gauge(i);
        auto v = data.get(g);
        auto r = scale(g, cfg.metric);
        int x = 26 + (i % 5) * 184, y = top + (i / 5) * step, h = step - 10;
        Color c = i == cursor ? a.main : a.alt;
        panel(p, x, y, 172, h, i == cursor ? a.main : border);
        if (i == cursor) p.box(x + 48, y, 76, 4, 2, a.main, a.main);
        icon(g, x + 86, y + 25, c);
        p.label(x + 86, y + 53, 12, instruments[g].name, soft, Center, Sans, 1, 154);
        p.label(x + 86, y + 91, 39, Number(g, cfg.metric, v.value, v.valid).str, white, Center,
                Display, -1, 145);
        p.label(x + 86, y + 132, 13, r.unit, muted, Center);
        if (!v.valid)
            p.label(x + 86, y + h - 15, 10, data.supported(g) ? "NO DATA" : "UNAVAILABLE", muted,
                    Center);
        else {
            float t = portion(r, units(g, cfg.metric, v.value));
            for (int j = 0; j < 22; j++)
                p.rect(x + 20 + j * 6, y + h - 20, 4, 6, j + 0.5f < t * 22 ? c : border);
        }
    }
}

void Dashboard::trace() {
    const auto& a = palettes[cfg.theme];
    Gauge g = cfg.slots[0];
    auto v = data.get(g);
    auto r = scale(g, cfg.metric);
    panel(p, 24, 84, 912, 388, border);
    icon(g, 61, 121, a.main);
    p.label(90, 121, 21, instruments[g].name, white, LeftEdge, Sans, 1);
    p.label(50, 161, 13, instruments[g].caption, muted, LeftEdge, Sans, 0, 340);
    p.label(474, 113, 11, "LOW", muted, Center, Sans, 2);
    p.label(474, 152, 31, Number(g, cfg.metric, v.low, v.valid).str, a.alt, Center, Display, 0,
            130);
    p.label(618, 113, 11, "PEAK", muted, Center, Sans, 2);
    p.label(618, 152, 31, Number(g, cfg.metric, v.high, v.valid).str, a.main, Center, Display, 0,
            130);
    p.label(818, 113, 11, r.unit, muted, Center, Sans, 1);
    p.label(818, 151, 40, Number(g, cfg.metric, v.value, v.valid).str, white, Center, Display, 0,
            165);
    for (int i = 0; i <= r.divisions; i++) {
        int y = 206 + 208 * i / r.divisions;
        p.rect(105, y, 794, 1, border);
        char label[20];
        snprintf(label, sizeof label, "%.*f", r.scaleDigits,
                 double(r.to - (r.to - r.from) * i / r.divisions));
        p.label(89, y, 12, label, muted, RightEdge, Sans, 0, 56);
    }
    for (int i = 0; i < 7; i++) {
        int x = 105 + 794 * i / 6;
        for (int y = 206; y < 414; y += 6)
            p.rect(x, y, 1, 3, border);
        char label[10];
        snprintf(label, sizeof label, "-%ds", 30 - i * 5);
        p.label(x, 442, 12, i == 6 ? "Now" : label, muted, Center);
    }
    graph(g, 105, 206, 794, 208, a.main, true);
    if (!v.valid) {
        p.box(371, 284, 218, 46, 13, night, night);
        p.label(cx, 307, 13, data.supported(g) ? "NO FRESH DATA" : "UNAVAILABLE", soft, Center,
                Sans, 2);
    }
}

void Dashboard::garage() {
    const auto& a = palettes[cfg.theme];
    if (screen == Exit) {
        panel(p, 208, 185, 544, 165, border);
        p.label(cx, 242, 25, "Close BMVita?", white, Center);
        p.label(cx, 294, 14, "Your layout and theme will be saved.", muted, Center);
        return;
    }
    if (screen == Address) {
        panel(p, 100, 134, 760, 285, border);
        p.label(cx, 185, 20, "ENET gateway address", white, Center);
        for (int i = 0; i < 4; i++) {
            char value[5];
            snprintf(value, sizeof value, "%d", draft[i]);
            int x = 246 + i * 156;
            p.box(x - 66, 230, 132, 82, 12, i == octet ? a.main : night,
                  i == octet ? a.main : night);
            p.label(x, 271, 41, value, i == octet ? night : white, Center, Display);
            if (i < 3) p.disc(x + 78, 297, 3, muted);
        }
        p.label(cx, 358, 14, "Use the local IP supplied by your ENET adapter.", soft, Center);
        p.label(cx, 388, 12, "Saving this address selects manual discovery.", muted, Center);
        return;
    }

    p.label(52, 88, 12, "DASHBOARD SETTINGS", muted, LeftEdge, Sans, 2);
    char ip[20];
    snprintf(ip, sizeof ip, "%d.%d.%d.%d", cfg.ip[0], cfg.ip[1], cfg.ip[2], cfg.ip[3]);
    const char* names[garageRows] = {"Data source", "Theme",          "Units",
                                     "Side gauges", "ENET discovery", "Gateway IP",
                                     "On launch",   "Reset peaks",    "Quit BMVita"};
    const char* choices[garageRows] = {demo ? "Connect to ENET" : "Use simulator",
                                       a.name,
                                       cfg.metric ? "Metric" : "US",
                                       cfg.bars ? "Segments" : "Mini charts",
                                       cfg.manual ? "Manual" : "Automatic",
                                       cfg.manual ? ip : "Set address",
                                       cfg.autoStart ? "Auto ENET_WIFI" : "Simulator",
                                       "All gauges",
                                       "Save & exit"};
    for (int i = 0; i < garageRows; i++) {
        int y = garageTop + garageStep * i;
        if (row == i)
            p.box(40, y, 545, garageStep - 2, 10, a.main, a.main);
        else
            p.rect(53, y + garageStep - 2, 518, 1, border);
        p.label(57, y + 21, 15, names[i], i == row ? night : white);
        p.label(553, y + 21, 14, choices[i], i == row ? night : soft, RightEdge);
        if (i == row) {
            p.line(564, y + 17, 568, y + 21, 2, night);
            p.line(564, y + 25, 568, y + 21, 2, night);
        }
    }
    panel(p, 604, 87, 336, 379, border);
    if (artLoaded)
        for (int j = 0; j < 172; j++)
            memcpy(p.pixels + (98 + j) * W + 612, art + 320 * j, 320 * 4);
    p.label(627, 301, 18, "MINI COOPER S", white, LeftEdge, Display, 2);
    p.label(916, 301, 12, "2019", a.main, RightEdge, Sans, 1);
    p.rect(627, 324, 288, 1, border);
    const char* help[garageRows][4] = {
        {"Park before connecting.", "Save ENET_WIFI once in", "Vita Settings. Press Triangle",
         "to open Settings."},
        {"Choose a color palette.", "Press Triangle to cycle themes", "from any dashboard view.",
         ""},
        {"US uses psi and Fahrenheit.", "Metric uses bar and Celsius.",
         "Changes apply to all gauges.", ""},
        {"Mini charts show the last 12s", "with an adaptive vertical scale.",
         "Segments use the dial range.", ""},
        {"Auto finds the adapter IP.", "Manual uses a saved gateway.", "On launch both require",
         "the exact name ENET_WIFI."},
        {"Use a known gateway address.", "The initial IP is an example.",
         "Change it in simulator mode.", ""},
        {"Choose the next launch mode.", "Auto waits for ENET_WIFI", "and reads available gauges.",
         "Simulator stays offline."},
        {"Start tracking highs and lows", "from the current readings.",
         "The trace history stays intact.", ""},
        {"Save your dashboard settings", "and stop any ENET connection.",
         "The launch mode is saved.", ""}};
    for (int i = 0; i < 4; i++)
        p.label(627, 348 + 29 * i, 13, help[row][i], i == 0 ? white : soft, LeftEdge, Sans, 0, 289);
}
} // namespace bm
