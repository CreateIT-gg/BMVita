#include "dashboard.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace bm {
namespace {
// Unlit pixels are off on the OLED. Color belongs to data and selection only.
constexpr Color black = rgb(0x000000), white = rgb(0xf8f9fb), soft = rgb(0xc2c8d2),
                muted = rgb(0x858d9b), hairline = rgb(0x262a32), track = rgb(0x24282f);
struct Palette {
    const char* name;
    Color main, alt, hot;
};
constexpr Palette palettes[] = {{"Sunset", rgb(0xff6b1a), rgb(0x2ee9da), rgb(0xff2450)},
                                {"Glacier", rgb(0x22ccff), rgb(0xa08fff), rgb(0x7a6bff)},
                                {"Matcha", rgb(0x9dff3c), rgb(0x1fecab), rgb(0xffd02e)},
                                {"Arcade", rgb(0xff4fa8), rgb(0x4fd8ff), rgb(0xa560ff)},
                                {"Rally", rgb(0xffd02e), rgb(0xeef4ff), rgb(0xff4630)}};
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

// The lit arc is a table of its pixels, built once. Each entry holds a position
// along the sweep plus coverage for the solid band and the halo around it.
constexpr float arcRadius = 184, arcHalf = 6, arcHalo = 9;
struct ArcPixel {
    uint32_t at;
    uint16_t along;
    uint8_t band, halo;
};
ArcPixel arc[36000];
int arcSize = 0;
void buildArc() {
    const float sweep = 260 * 0.01745329252f, start = 140 * 0.01745329252f;
    const Ray first(0), last(1);
    const int reach = int(arcRadius + arcHalf + arcHalo) + 1;
    for (int y = -reach; y <= reach; ++y)
        for (int x = -reach; x <= reach; ++x) {
            const float r = sqrtf(float(x * x + y * y));
            if (fabsf(r - arcRadius) > arcHalf + arcHalo) continue;
            float angle = atan2f(float(y), float(x)) - start;
            while (angle < 0)
                angle += 6.283185307f;
            float t = angle / sweep, d = fabsf(r - arcRadius);
            if (t > 1) { // rounded ends
                const bool tail = angle - sweep > (6.283185307f - sweep) / 2;
                const Ray& end = tail ? first : last;
                const float u = x - end.x * arcRadius, v = y - end.y * arcRadius;
                d = sqrtf(u * u + v * v);
                t = tail ? 0 : 1;
            }
            const float q = 1 - (d - arcHalf) / arcHalo;
            if (q <= 0 || arcSize == int(sizeof arc / sizeof *arc)) continue;
            arc[arcSize++] = {uint32_t((cy + y) * W + cx + x), uint16_t(t * 65535),
                              uint8_t(255 * std::clamp(arcHalf + 0.5f - d, 0.f, 1.f)),
                              uint8_t(q >= 1 ? 0 : 92 * q * q)};
        }
}

// Button hints. Returns the width used so rows can be centered.
int hint(Paint& p, int x, char key, const char* name, const char* label, bool draw = true) {
    constexpr int y = 517;
    int w = 18;
    if (key == 'k') {
        w = p.measure(10, name, Sans, 1) + 16;
        if (draw) {
            p.box(x, y - 11, w, 22, 6, rgb(0x3a404b), rgb(0x3a404b));
            p.box(x + 1, y - 10, w - 2, 20, 5, black, black);
            p.label(x + w / 2, y, 10, name, soft, Center, Sans, 1);
        }
    } else if (draw) {
        const int c = x + 9;
        if (key == 'x') {
            p.line(c - 6, y - 6, c + 6, y + 6, 2.2f, rgb(0x6fb2ff));
            p.line(c - 6, y + 6, c + 6, y - 6, 2.2f, rgb(0x6fb2ff));
        } else if (key == 'o') {
            p.ring(c, y, 7, 2.2f, rgb(0xff6673));
        } else if (key == 's') {
            p.box(c - 7, y - 7, 15, 15, 3, rgb(0xff7cc4), rgb(0xff7cc4));
            p.box(c - 5, y - 5, 11, 11, 1, black, black);
        } else {
            p.line(c, y - 8, c - 8, y + 6, 2.2f, rgb(0x4be3b0));
            p.line(c, y - 8, c + 8, y + 6, 2.2f, rgb(0x4be3b0));
            p.line(c - 8, y + 6, c + 8, y + 6, 2.2f, rgb(0x4be3b0));
        }
    }
    if (draw) p.label(x + w + 9, y, 12, label, muted);
    return w + 9 + p.measure(12, label);
}
void stripe(Paint& p, int x, int y, Color c) {
    for (int i = 0; i < 20; i++)
        p.rect(x + 10 - i / 2, y - 10 + i, 8, 1, c);
}

void panel(Paint& p, int x, int y, int w, int h, Color edge, Color fill = black) {
    p.box(x, y, w, h, 14, edge, edge);
    p.box(x + 1, y + 1, w - 2, h - 2, 13, fill, fill);
}

void ease(float& value, float target, float factor, float settled) {
    if (!std::isfinite(value) || fabsf(target - value) <= settled)
        value = target;
    else
        value += (target - value) * factor;
}
} // namespace

// Advance every decorative transition by elapsed time, so the motion looks the
// same at any frame rate. Missing data clears at once and is never eased.
void Dashboard::animate() {
    auto& m = motion;
    const int view = screen * 3 + (screen == Run ? cfg.layout : 0);
    const float dt = m.view < 0 ? 1000.f : float(now - m.last);
    m.last = now;
    m.quick = 1 - expf(-dt / 55);
    m.smooth = 1 - expf(-dt / 85);
    if (view != m.view) {
        m.fading = m.view >= 0;
        m.viewAt = now;
        m.view = view;
        m.row = m.x = m.y = NAN;
    }
    if (m.metric != cfg.metric)
        for (int i = 0; i < COUNT; i++)
            m.low[i] = m.high[i] = NAN;
    m.metric = cfg.metric;
    auto follow = [&](float& shown, Gauge g) {
        const auto v = data.get(g);
        if (!v.valid) {
            shown = NAN;
            return;
        }
        if (!std::isfinite(shown)) shown = 0; // sweep up from rest
        ease(shown, portion(scale(g, cfg.metric), units(g, cfg.metric, v.value)), m.smooth,
             0.0004f);
    };
    for (int i = 0; i < COUNT; i++)
        follow(m.level[i], Gauge(i));
    follow(m.needle, cfg.slots[0]);
}

// Largest size at which every value on the gauge's scale fits. Choosing it from
// the scale keeps the readout from resizing as digits come and go.
int Dashboard::fit(Gauge g, int size, int tracking, int limit) {
    const auto r = scale(g, cfg.metric);
    char ends[2][16];
    snprintf(ends[0], sizeof ends[0], "%.*f", r.precision, double(r.from));
    snprintf(ends[1], sizeof ends[1], "%.*f", r.precision, double(r.to));
    while (size > 22 && std::max(p.measure(size, ends[0], Display, tracking),
                                 p.measure(size, ends[1], Display, tracking)) > limit)
        size--;
    return size;
}

void Dashboard::draw() {
    const auto& a = palettes[cfg.theme];
    if (!arcSize) buildArc();
    if (cachedTheme != cfg.theme) {
        cachedTheme = cfg.theme;
        cachedDial = -1;
    }
    animate();
    std::fill(p.pixels, p.pixels + W * H, black);
    if (screen == Setup || screen == Address || screen == Exit)
        garage();
    else if (screen == Arrange || cfg.layout == 1)
        grid();
    else if (cfg.layout == 2)
        trace();
    else
        drive();
    if (motion.fading) {
        const uint32_t age = now - motion.viewAt;
        if (age < 180) {
            const float left = 1 - age / 180.f;
            p.dim(68, 490, int(256 * (1 - 0.85f * left * left)));
        } else
            motion.fading = false;
    }
    header();
    footer();
    if (message && now - toastAt < 1500) {
        // Rise into place, then fade out within the same 1.5 seconds.
        const float age = float(now - toastAt);
        const float in = std::min(1.f, age / 140), out = std::min(1.f, (1500 - age) / 200);
        const int y = 438 + int(10 * (1 - in) * (1 - in));
        const int width = p.measure(13, message) + 48;
        const Color fill = mix(black, a.alt, int(255 * std::min(0.35f + 0.65f * in, out)));
        p.box(cx - width / 2, y, width, 38, 19, fill, fill);
        p.label(cx, y + 19, 13, message, black, Center);
    }
}

void Dashboard::header() {
    const auto& a = palettes[cfg.theme];
    stripe(p, 26, 34, a.alt);
    stripe(p, 37, 34, white);
    stripe(p, 48, 34, a.main);
    p.label(74, 34, 23, "BM", white, LeftEdge, Display);
    p.label(74 + p.measure(23, "BM", Display), 34, 23, "Vita", a.main, LeftEdge, Display);
    p.label(172, 35, 10, "COOPER S", muted, LeftEdge, Sans, 2);
    if (screen == Run) {
        const char* tabs[] = {"DRIVE", "GRID", "TRACE"};
        ease(motion.tab, 361 + 118.f * cfg.layout, motion.quick, 0.4f);
        for (int i = 0; i < 3; i++) {
            const int x = 361 + 118 * i;
            const float near = std::max(0.f, 1 - fabsf(motion.tab - x) / 118);
            p.label(x, 34, 13, tabs[i], mix(muted, white, int(255 * near)), Center, Sans, 2);
        }
        const int x = int(lroundf(motion.tab));
        for (int i = -34; i <= 34; i++) {
            const float q = 1 - fabsf(i / 35.f);
            for (int j = 1; j < 9; j++) {
                const int glow = int(70 * q * (1 - j / 9.f) * (1 - j / 9.f));
                p.pixel(x + i, 54 - j, a.main, glow);
                p.pixel(x + i, 56 + j, a.main, glow);
            }
        }
        p.box(x - 18, 54, 36, 3, 1, a.main, a.main);
    } else
        p.label(cx, 34, 14, screen == Arrange ? "ARRANGE GAUGES" : "GARAGE", white, Center, Sans,
                3);
    const char* status = demo ? "SIMULATOR" : transport.status();
    const Color c = demo ? a.main : transport.connected() ? a.alt : rgb(0xffb340);
    const int w = std::min(214, p.measure(11, status, Sans, 1));
    p.label(932 - w, 34, 11, status, soft, LeftEdge, Sans, 1, 214);
    p.glow(917 - w, 34, 11, c, 90);
    p.disc(917 - w, 34, 3.5f, c);
}

void Dashboard::footer() {
    if (screen != Run) {
        struct Hint {
            char key;
            const char *name, *label;
        };
        static constexpr Hint arrange[] = {{'k', "L / R", "Slot"},
                                           {'k', "D-PAD", "Gauge"},
                                           {'x', "", "Assign"},
                                           {'o', "", "Cancel"}};
        static constexpr Hint address[] = {{'k', "LEFT / RIGHT", "Field"},
                                           {'k', "UP / DOWN", "Value"},
                                           {'k', "L / R", "+/-10"},
                                           {'x', "", "Save"},
                                           {'o', "", "Cancel"}};
        static constexpr Hint leave[] = {{'x', "", "Close BMVita"}, {'o', "", "Return"}};
        static constexpr Hint setup[] = {{'k', "D-PAD", "Change"},
                                         {'x', "", "Choose"},
                                         {'t', "", "Vita Settings"},
                                         {'o', "", "Back"}};
        const Hint* row = screen == Arrange   ? arrange
                          : screen == Address ? address
                          : screen == Exit    ? leave
                                              : setup;
        const int n = screen == Address ? 5 : screen == Exit ? 2 : 4;
        constexpr int gap = 38;
        int width = -gap;
        for (int i = 0; i < n; i++)
            width += gap + hint(p, 0, row[i].key, row[i].name, row[i].label, false);
        int x = cx - width / 2;
        for (int i = 0; i < n; i++)
            x += gap + hint(p, x, row[i].key, row[i].name, row[i].label);
        return;
    }
    // Each hint stays inside its existing touch zone.
    hint(p, 28, 'k', "L / R", "Gauge");
    hint(p, 206, 'x', "", cfg.layout == 0 ? "Arrange" : cfg.layout == 1 ? "Focus" : "Drive");
    hint(p, 350, 's', "", "Layout");
    hint(p, 500, 't', "", "Theme");
    hint(p, 648, 'k', "SELECT", "Reset");
    const int w = hint(p, 0, 'k', "START", "Garage", false);
    hint(p, 932 - w, 'k', "START", "Garage");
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
    const auto live = data.get(g);
    float lo = r.from, hi = r.to;
    if (!large) {
        lo = 1e9f;
        hi = -1e9f;
        for (int i = Series::N - n; i <= Series::N; i++) {
            if (i == Series::N && !live.valid) break;
            float v = units(g, cfg.metric, i == Series::N ? live.value : s.at(i));
            if (!std::isfinite(v)) continue;
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        if (hi < lo) return;
        float pad = std::max(0.14f * (hi - lo), 0.013f * (r.to - r.from));
        const float settled = 0.0005f * (r.to - r.from);
        ease(motion.low[g], lo - pad, motion.smooth, settled);
        ease(motion.high[g], hi + pad, motion.smooth, settled);
        lo = motion.low[g];
        hi = motion.high[g];
    }
    // Samples sit at their true age and the current reading closes the line at
    // the right edge, so the chart glides between the 5 Hz samples.
    const float step = float(w) / (n - 1), half = large ? 1.5f : 1.1f, halo = large ? 9.f : 6.f;
    const float shift = std::min(1.f, (now - lastSample) / 200.f) * step;
    const float right = x + w, bottom = y + h;
    uint8_t shade[256]; // area fill, fading out toward the baseline
    for (int k = 0; k < h; k++)
        shade[k] = uint8_t(74 * (h - k) * (h - k) / (h * h));
    float px = 0, py = 0;
    bool prev = false;
    for (int j = 0; j <= n; j++) {
        const bool end = j == n;
        const float v = units(g, cfg.metric,
                              !end         ? s.at(j + Series::N - n)
                              : live.valid ? live.value
                                           : NAN);
        if (!std::isfinite(v)) {
            prev = false;
            continue;
        }
        const float tx = end ? right : x + step * j - shift;
        const float ty = bottom - std::clamp((v - lo) / (hi - lo), 0.f, 1.f) * h;
        if (prev && tx - px > 0.001f) {
            const float slope = (ty - py) / (tx - px);
            const float grow = sqrtf(1 + slope * slope), inv = 1 / grow;
            // One antialiased span per column leaves no beads at the joints.
            const int first = std::max(x, int(ceilf(px - 0.5f)));
            for (int i = first; i + 0.5f < tx; i++) {
                const float mid = py + slope * (i + 0.5f - px);
                const float reach = (half + halo) * grow;
                const int from = std::max(int(mid - reach), y - int(halo));
                const int to = int(mid + reach) + 1;
                for (int k = from; k < to; k++) {
                    const float d = fabsf(k + 0.5f - mid) * inv - half;
                    if (d > -0.5f) {
                        const float q = std::clamp(1 - d / halo, 0.f, 1.f);
                        int tint = int(54 * q * q);
                        if (k > mid && k < y + h) tint = std::max(tint, int(shade[k - y]));
                        p.pixel(i, k, c, tint);
                    }
                    if (d < 0.5f) p.pixel(i, k, c, int(255 * std::min(1.f, 0.5f - d)));
                }
                for (int k = std::max(to, y); k < y + h && shade[k - y]; k++)
                    p.pixel(i, k, c, shade[k - y]);
            }
        }
        px = tx;
        py = ty;
        prev = true;
    }
    if (live.valid) {
        p.glow(right, py, large ? 18 : 11, c, 150);
        p.disc(right, py, large ? 4.5f : 3.f, white);
    }
}

void Dashboard::face(Gauge g) {
    const auto& a = palettes[cfg.theme];
    auto r = scale(g, cfg.metric);
    auto v = data.get(g);
    const int id = int(g) + (cfg.metric ? COUNT : 0);
    if (cachedDial != id) {
        for (int i = 0; i < arcSize; i++)
            if (arc[i].band) p.pixels[arc[i].at] = mix(p.pixels[arc[i].at], track, arc[i].band);
        for (int i = 0; i <= r.divisions * 5; i++) {
            float t = float(i) / (r.divisions * 5);
            bool major = i % 5 == 0;
            Ray ray(t);
            ray.mark(p, major ? 159 : 164, 169, major ? 2.4f : 1.2f, major ? soft : rgb(0x5a616d));
            if (major) {
                char number[16];
                snprintf(number, sizeof number, "%.*f", r.scaleDigits,
                         (double)(r.from + (r.to - r.from) * t));
                p.label(cx + int(139 * ray.x), cy + int(139 * ray.y), 13, number, muted, Center,
                        Display, 0, 49);
            }
        }
        p.label(cx, cy - 78, 13, instruments[g].name, soft, Center, Sans, 3, 176);
        p.label(cx, cy + 76, 17, r.unit, a.main, Center, Sans, 1);
        for (int j = 0; j < 400; j++)
            memcpy(dial + 400 * j, p.pixels + (cy - 200 + j) * W + cx - 200, 400 * sizeof(Color));
        cachedDial = id;
    } else {
        for (int j = 0; j < 400; j++)
            memcpy(p.pixels + (cy - 200 + j) * W + cx - 200, dial + 400 * j, 400 * sizeof(Color));
    }
    if (v.valid) {
        const float t = motion.needle;
        Color ramp[256];
        for (int i = 0; i < 256; i++)
            ramp[i] = i < 140 ? mix(mix(black, a.main, 120), a.main, i * 255 / 140)
                              : mix(a.main, a.hot, (i - 140) * 255 / 115);
        // Light the band up to the needle. Its halo builds toward the tip.
        const int tip = int(t * 65535), edge = 79; // table units per pixel of arc
        const int build = 65536 / std::max(tip, 1);
        for (int i = 0; i < arcSize; i++) {
            const auto& q = arc[i];
            const int cover = std::min(256, (tip - q.along) * 256 / edge + 128);
            if (cover <= 0) continue;
            const Color c = ramp[q.along >> 8];
            auto& d = p.pixels[q.at];
            if (q.halo)
                d = mix(d, c,
                        (q.halo * cover >> 8) * std::min(256, 70 + (q.along * build >> 8)) >> 8);
            if (q.band) d = mix(d, c, q.band * cover >> 8);
        }
        Ray peak(portion(r, units(g, cfg.metric, v.high)));
        peak.mark(p, 179, 189, 2.4f, white, 210);
        Ray pointer(t);
        const Color lit = ramp[std::min(255, int(t * 255))];
        p.glow(cx + 182 * pointer.x, cy + 182 * pointer.y, 25, lit, 150);
        pointer.mark(p, 171, 194, 9, black);
        pointer.mark(p, 172, 193, 4.4f, white);
    }
    p.label(cx, cy, fit(g, 96, -2, 206), Number(g, cfg.metric, v.value, v.valid).str, white, Center,
            Display, -2, 206);
    if (v.valid) {
        p.label(cx, cy + 132, 10, "PEAK", muted, Center, Sans, 2);
        p.label(cx, cy + 159, 24, Number(g, cfg.metric, v.high).str, white, Center, Display);
    } else {
        p.label(cx, cy + 145, 12, data.supported(g) ? "NO DATA" : "UNAVAILABLE", muted, Center,
                Sans, 1, 132);
    }
}

void Dashboard::drive() {
    const auto& a = palettes[cfg.theme];
    face(cfg.slots[0]);
    p.rect(28, 276, 216, 1, hairline);
    p.rect(716, 276, 216, 1, hairline);
    for (int i = 0; i < 4; i++) {
        int x = i < 2 ? 28 : 716, y = 92 + 192 * (i % 2);
        Gauge g = cfg.slots[i + 1];
        auto v = data.get(g);
        auto r = scale(g, cfg.metric);
        icon(g, x + 12, y + 24, a.alt);
        p.label(x + 34, y + 24, 12, instruments[g].name, soft, LeftEdge, Sans, 2, 180);
        auto val = Number(g, cfg.metric, v.value, v.valid);
        const int lim = 204 - p.measure(16, r.unit);
        int sz = fit(g, 54, -1, lim);
        while (sz > 22 && p.measure(sz, val.str, Display, -1) > lim)
            sz--;
        p.label(x, y + 78, sz, val.str, white, LeftEdge, Display, -1);
        int u = x + 10 + p.measure(sz, val.str, Display, -1);
        p.label(u, y + 78 + sz / 2 - 8, 16, r.unit, muted);
        if (!v.valid)
            p.label(x, y + 143, 11, data.supported(g) ? "AWAITING DATA" : "UNAVAILABLE", muted,
                    LeftEdge, Sans, 1);
        else if (!cfg.bars)
            graph(g, x, y + 125, 208, 36, a.alt, false);
        else
            for (int j = 0; j < 24; j++) {
                const float lit = std::clamp(motion.level[g] * 24 - j, 0.f, 1.f);
                const Color c = mix(track, a.alt, int(255 * lit));
                p.box(x + j * 9, y + 134, 6, 18, 2, c, c);
            }
    }
}

void Dashboard::grid() {
    const auto& a = palettes[cfg.theme];
    bool edit = screen == Arrange;
    if (edit) {
        const char* slots[] = {"Center", "Top left", "Bottom left", "Top right", "Bottom right"};
        ease(motion.row, 80 + 160.f * slot, motion.quick, 0.4f);
        p.box(int(lroundf(motion.row)) + 8, 78, 144, 32, 16, a.main, a.main);
        for (int i = 0; i < 5; i++) {
            const float near = std::max(0.f, 1 - fabsf(motion.row - 80 - 160 * i) / 80);
            p.label(160 + 160 * i, 94, 13, slots[i], mix(muted, black, int(255 * near)), Center);
        }
    }
    int top = edit ? 123 : 85, step = (474 - top + 1) / 2, h = step - 10;
    // The highlight glides between cells. The selection itself is immediate.
    ease(motion.x, 26 + 184.f * (cursor % 5), motion.quick, 0.4f);
    ease(motion.y, top + float(step) * (cursor / 5), motion.quick, 0.4f);
    panel(p, int(lroundf(motion.x)), int(lroundf(motion.y)), 172, h, a.main,
          mix(black, a.main, 26));
    auto room = [&](Gauge g) { return 134 - p.measure(13, scale(g, cfg.metric).unit); };
    int size = 44; // shared, so every cell matches
    for (int i = 0; i < COUNT; i++)
        size = fit(Gauge(i), size, -1, room(Gauge(i)));
    for (int i = 0; i < COUNT; i++) {
        Gauge g = Gauge(i);
        auto v = data.get(g);
        auto r = scale(g, cfg.metric);
        int x = 26 + (i % 5) * 184 + 16, y = top + (i / 5) * step;
        Color c = i == cursor ? a.main : a.alt;
        icon(g, x + 11, y + 30, c);
        p.label(x + 30, y + 30, 11, instruments[g].name, soft, LeftEdge, Sans, 1, 116);
        auto val = Number(g, cfg.metric, v.value, v.valid);
        int sz = size;
        while (sz > 22 && p.measure(sz, val.str, Display, -1) > room(g))
            sz--;
        const int mid = y + h / 2 + 2;
        p.label(x, mid, sz, val.str, white, LeftEdge, Display, -1);
        p.label(x + 7 + p.measure(sz, val.str, Display, -1), mid + sz / 2 - 6, 13, r.unit, muted);
        if (!v.valid)
            p.label(x, y + h - 30, 10, data.supported(g) ? "NO DATA" : "UNAVAILABLE", muted,
                    LeftEdge, Sans, 1);
        else {
            p.box(x, y + h - 33, 140, 6, 3, track, track);
            p.box(x, y + h - 33, 6 + int(lroundf(134 * motion.level[g])), 6, 3, c, c);
        }
    }
}

void Dashboard::trace() {
    const auto& a = palettes[cfg.theme];
    Gauge g = cfg.slots[0];
    auto v = data.get(g);
    auto r = scale(g, cfg.metric);
    icon(g, 40, 106, a.main);
    p.label(64, 106, 20, instruments[g].name, white, LeftEdge, Sans, 2);
    p.label(28, 146, 13, instruments[g].caption, muted, LeftEdge, Sans, 0, 340);
    p.label(500, 101, 10, "LOW", muted, Center, Sans, 2);
    p.label(500, 139, 29, Number(g, cfg.metric, v.low, v.valid).str, soft, Center, Display, 0, 130);
    p.label(630, 101, 10, "PEAK", muted, Center, Sans, 2);
    p.label(630, 139, 29, Number(g, cfg.metric, v.high, v.valid).str, soft, Center, Display, 0,
            130);
    const int unit = p.measure(16, r.unit);
    p.label(932, 141, 16, r.unit, muted, RightEdge);
    p.label(922 - unit, 122, fit(g, 54, -1, 200), Number(g, cfg.metric, v.value, v.valid).str,
            white, RightEdge, Display, -1, 200);
    for (int i = 0; i <= r.divisions; i++) {
        int y = 190 + 244 * i / r.divisions;
        p.rect(84, y, 838, 1, i == r.divisions ? rgb(0x3a404b) : rgb(0x1d2026));
        char label[20];
        snprintf(label, sizeof label, "%.*f", r.scaleDigits,
                 double(r.to - (r.to - r.from) * i / r.divisions));
        p.label(70, y, 11, label, muted, RightEdge, Sans, 0, 56);
    }
    for (int i = 0; i < 7; i++) {
        int x = 84 + 838 * i / 6;
        char label[10];
        snprintf(label, sizeof label, "-%ds", 30 - i * 5);
        p.label(i == 6 ? 932 : x, 460, 11, i == 6 ? "Now" : label, muted,
                i == 6 ? RightEdge : Center);
    }
    graph(g, 84, 190, 838, 244, a.main, true);
    if (!v.valid) {
        p.box(371, 289, 218, 46, 23, track, track);
        p.label(cx, 312, 13, data.supported(g) ? "NO FRESH DATA" : "UNAVAILABLE", soft, Center,
                Sans, 2);
    }
}

void Dashboard::garage() {
    const auto& a = palettes[cfg.theme];
    if (screen == Exit) {
        panel(p, 208, 185, 544, 165, rgb(0x3a404b));
        p.label(cx, 242, 25, "Close BMVita?", white, Center);
        p.label(cx, 294, 14, "Your layout and theme will be saved.", muted, Center);
        return;
    }
    if (screen == Address) {
        p.label(cx, 185, 20, "ENET gateway address", white, Center);
        for (int i = 0; i < 4; i++) {
            char value[5];
            snprintf(value, sizeof value, "%d", draft[i]);
            int x = 246 + i * 156;
            panel(p, x - 66, 230, 132, 82, i == octet ? a.main : hairline,
                  i == octet ? mix(black, a.main, 40) : black);
            p.label(x, 271, 41, value, i == octet ? white : soft, Center, Display);
            if (i < 3) p.disc(x + 78, 297, 3, muted);
        }
        p.label(cx, 358, 14, "Use the local IP supplied by your ENET adapter.", soft, Center);
        p.label(cx, 388, 12, "Saving this address selects manual discovery.", muted, Center);
        return;
    }

    p.label(44, 88, 10, "DASHBOARD SETTINGS", muted, LeftEdge, Sans, 2);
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
    ease(motion.row, garageTop + float(garageStep) * row, motion.quick, 0.4f);
    const int marker = int(lroundf(motion.row));
    const Color fill = mix(black, a.main, 48);
    p.box(28, marker, 557, garageStep - 2, 10, fill, fill);
    p.box(28, marker + 10, 4, garageStep - 22, 2, a.main, a.main);
    for (int i = 0; i < garageRows; i++) {
        int y = garageTop + garageStep * i;
        p.label(44, y + 20, 15, names[i], i == row ? white : soft);
        p.label(553, y + 20, 14, choices[i], i == row ? a.main : muted, RightEdge);
        if (i == row) {
            p.line(564, y + 16, 568, y + 20, 2, a.main);
            p.line(564, y + 24, 568, y + 20, 2, a.main);
        }
    }
    if (artLoaded) {
        for (int j = 0; j < 172; j++)
            memcpy(p.pixels + (92 + j) * W + 612, art + 320 * j, 320 * 4);
        // Round the artwork's corners against the black background.
        constexpr int radius = 14;
        for (int j = 0; j < radius; j++)
            for (int i = 0; i < radius; i++) {
                const float dx = radius - i - 0.5f, dy = radius - j - 0.5f;
                const int off =
                    int(255 * std::clamp(sqrtf(dx * dx + dy * dy) - radius + 0.5f, 0.f, 1.f));
                for (int px : {612 + i, 931 - i})
                    for (int py : {92 + j, 263 - j})
                        p.pixel(px, py, black, off);
            }
    }
    p.label(614, 297, 18, "MINI COOPER S", white, LeftEdge, Display, 2);
    p.label(930, 297, 12, "2019", a.main, RightEdge, Sans, 1);
    p.rect(614, 322, 316, 1, hairline);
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
        p.label(614, 348 + 29 * i, 13, help[row][i], i == 0 ? white : muted, LeftEdge, Sans, 0,
                316);
}
} // namespace bm
