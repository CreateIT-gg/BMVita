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
    {"LONG TRIM", "Long-term fuel trim, bank 1", trim, trim},
    {"TACH", "Engine speed", {"rpm", 0, 8000, 8, 0, 0}, {"rpm", 0, 8000, 8, 0, 0}},
    {"SPEED", "Vehicle speed", {"mph", 0, 160, 8, 0, 0}, {"km/h", 0, 260, 10, 0, 0}},
    {"TIMING",
     "Ignition advance, cylinder 1",
     {"\177", -20, 60, 8, 1, 0},
     {"\177", -20, 60, 8, 1, 0}},
    {"THROTTLE", "Absolute throttle position", pct, pct},
    {"AIRFLOW", "Mass airflow", {"g/s", 0, 600, 6, 1, 0}, {"g/s", 0, 600, 6, 1, 0}},
    {"TARGET", "Commanded equivalence ratio", lambda, lambda},
    {"CAT TEMP",
     "Catalyst, bank 1 sensor 1",
     {"\177F", 0, 2200, 8, 0, 0},
     {"\177C", 0, 1200, 6, 0, 0}}};
Range scale(Gauge g, bool metric, int limit = 0) {
    if (g == RPM && limit > 0) {
        const int thousands = std::clamp((limit + 1999) / 1000, 5, 13);
        return {"rpm", 0, thousands * 1000.f, thousands, 0, 0};
    }
    return metric ? instruments[g].metric : instruments[g].us;
}
float units(Gauge g, bool metric, float x) {
    if (g == BOOST) return x * (metric ? 0.01f : 0.14503774f);
    if (!metric) {
        if (g == SPEED) return x * 0.621371192f;
        if (g == OIL || g == COOLANT || g == INTAKE || g == CATALYST) return x * 1.8f + 32.f;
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
        ease(shown, portion(scale(g, cfg.metric, redline()), units(g, cfg.metric, v.value)),
             m.smooth, 0.0004f);
    };
    for (int i = 0; i < COUNT; i++)
        follow(m.level[i], Gauge(i));
    follow(m.needle, cfg.slots[0]);
}

// Largest size at which every value on the gauge's scale fits. Choosing it from
// the scale keeps the readout from resizing as digits come and go.
int Dashboard::fit(Gauge g, int size, int tracking, int limit) {
    const auto r = scale(g, cfg.metric, redline());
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
    if (screen == EditCar || screen == List)
        carView();
    else if (screen == Shift)
        shiftView();
    else if (screen == Setup || screen == Address || screen == Exit || screen == Leave)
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
    // Preview the badge while browsing. Cancelling restores the saved model.
    const char* model = (screen == EditCar || screen == List ? pick.car() : car()).model;
    p.label(172, 35, 11, model, soft, LeftEdge, p.measure(11, model) > 132 ? Display : Sans, 0,
            132);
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
        p.label(cx, 34, 14,
                screen == Arrange                       ? "ARRANGE GAUGES"
                : screen == Shift                       ? "SHIFT LIGHT"
                : (screen == EditCar || screen == List) ? "SELECT VEHICLE"
                                                        : "GARAGE",
                white, Center, Sans, 3);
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
                                         {'s', "", "Car"},
                                         {'k', "R", "Shift light"},
                                         {'t', "", "Vita Settings"},
                                         {'o', "", "Dashboard"}};
        static constexpr Hint settings[] = {{'x', "", "Open Vita Settings"},
                                            {'o', "", "Cancel"}};
        static constexpr Hint carHints[] = {{'k', "D-PAD", "Edit"},
                                            {'x', "", "List / apply"},
                                            {'k', "L / R", "Chassis"},
                                            {'k', "START", "Save"},
                                            {'o', "", "Cancel"}};
        static constexpr Hint listHints[] = {{'k', "D-PAD", "Browse"},
                                             {'k', "L / R", "Jump"},
                                             {'x', "", "Select"},
                                             {'o', "", "Back"}};
        static constexpr Hint shiftHints[] = {{'k', "D-PAD", "Edit"},
                                              {'k', "L / R", "500 rpm"},
                                              {'x', "", "Select"},
                                              {'k', "START", "Save"},
                                              {'o', "", "Cancel"}};
        const Hint* row = screen == EditCar   ? carHints
                          : screen == List    ? listHints
                          : screen == Shift   ? shiftHints
                          : screen == Arrange ? arrange
                          : screen == Address ? address
                          : screen == Exit    ? leave
                          : screen == Leave   ? settings
                                              : setup;
        const int n = screen == Exit || screen == Leave     ? 2
                      : screen == List || screen == Arrange ? 4
                      : screen == Setup                     ? 6
                                                            : 5;
        const int gap = n >= 5 ? 29 : 38;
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
    case RPM:
    case SPEED:
        p.ring(x, y, 8.5f, 1.7f, c);
        l(-1, 2, g == RPM ? 5 : -4, -4);
        p.disc(x, y + 1, 1.8f, c);
        for (int i = -7; i <= 7; i += 7)
            l(i, 6, i, 8);
        break;
    case TIMING:
        l(2, -10, -6, 1);
        l(-6, 1, 2, 1);
        l(2, 1, -3, 10);
        l(-3, 10, 7, -2);
        l(7, -2, 0, -2);
        l(0, -2, 2, -10);
        break;
    case THROTTLE:
        p.ring(x, y, 8, 2, c);
        l(-7, 7, 7, -7);
        p.disc(x, y, 2, c);
        break;
    case MAF:
        for (int i = -1; i < 2; i++) {
            l(-10, i * 6, 5 - abs(i) * 5, i * 6);
            l(6 - abs(i) * 5, i * 6, 3 - abs(i) * 5, i * 6 - 2);
        }
        l(9, -8, 9, 8);
        break;
    case CATALYST:
        l(-11, 0, -7, 0);
        l(7, 0, 11, 0);
        l(-7, -5, 7, -5);
        l(7, 5, -7, 5);
        for (int i = -6; i <= 6; i += 4)
            l(i, -5, i, 5);
        break;
    case TARGET_LAMBDA:
        l(-10, 9, 8, 9);
        [[fallthrough]];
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
    const auto r = scale(g, cfg.metric, redline());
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
    auto r = scale(g, cfg.metric, redline());
    auto v = data.get(g);
    const int id = int(g) + (cfg.metric ? COUNT : 0);
    const int limit = g == RPM ? redline() : 0;
    if (cachedDial != id) {
        const float redAt = limit * 65535.f / r.to;
        for (int i = 0; i < arcSize; i++)
            if (arc[i].band) {
                const bool isRed = limit && arc[i].along >= redAt;
                p.pixels[arc[i].at] =
                    mix(p.pixels[arc[i].at], isRed ? rgb(0x971328) : track, arc[i].band);
            }
        for (int i = 0; i <= r.divisions * 5; i++) {
            float t = float(i) / (r.divisions * 5);
            bool major = i % 5 == 0;
            Ray ray(t);
            ray.mark(p, major ? 159 : 164, 169, major ? 2.4f : 1.2f, major ? soft : rgb(0x5a616d));
            if (major) {
                char number[16];
                snprintf(number, sizeof number, "%.*f", r.scaleDigits,
                         (double)(r.from + (r.to - r.from) * t));
                if (g == RPM) snprintf(number, sizeof number, "%d", i / 5);
                p.label(cx + int(139 * ray.x), cy + int(139 * ray.y), 13, number, muted, Center,
                        Display, 0, 49);
            }
        }
        p.label(cx, cy - 78, 13, g == RPM ? "TACH  x1000" : instruments[g].name, soft, Center, Sans,
                3, 176);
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
        if (limit) {
            for (int i = 0; i < 256; i++)
                if (i * r.to / 255.f >= limit) ramp[i] = rgb(0xff202d);
        }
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
    if (limit) {
        Ray boundary(portion(r, float(limit)));
        boundary.mark(p, 170, 195, 3, rgb(0xff2040));
    }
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
        auto r = scale(g, cfg.metric, redline());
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
    const int top = edit ? 123 : 83, step = (476 - top) / gridRows, h = step - 8, w = gridWidth - 8;
    ease(motion.x, gridLeft + 4.f + gridWidth * (cursor % gridColumns), motion.quick, 0.4f);
    ease(motion.y, top + float(step) * (cursor / gridColumns), motion.quick, 0.4f);
    panel(p, int(lroundf(motion.x)), int(lroundf(motion.y)), w, h, a.main, mix(black, a.main, 26));
    for (int i = 0; i < COUNT; i++) {
        Gauge g = Gauge(i);
        auto v = data.get(g);
        auto r = scale(g, cfg.metric, redline());
        int x = gridLeft + 4 + (i % gridColumns) * gridWidth + 10,
            y = top + (i / gridColumns) * step;
        Color color = i == cursor ? a.main : a.alt;
        icon(g, x + 11, y + 23, color);
        p.label(x + 28, y + 23, 10, instruments[g].name, soft, LeftEdge, Sans, 0, 98);
        auto val = Number(g, cfg.metric, v.value, v.valid);
        int mid = y + h / 2 + 3, room = 116 - p.measure(11, r.unit);
        int sz = fit(g, edit ? 31 : 35, -1, room);
        while (sz > 17 && p.measure(sz, val.str, Display, -1) > room)
            --sz;
        p.label(x, mid, sz, val.str, white, LeftEdge, Display, -1);
        p.label(x + 7 + p.measure(sz, val.str, Display, -1), mid + sz / 2 - 5, 11, r.unit, muted);
        if (!v.valid)
            p.label(x, y + h - 19, 9, data.supported(g) ? "NO DATA" : "UNAVAILABLE", muted,
                    LeftEdge, Sans, 1);
        else {
            p.box(x, y + h - 20, 122, 5, 2, track, track);
            p.box(x, y + h - 20, 5 + int(lroundf(117 * motion.level[g])), 5, 2, color, color);
        }
    }
    // The eighteenth position is dedicated to the active model's RPM cue.
    const int x = gridLeft + 4 + 5 * gridWidth, y = top + step * 2;
    panel(p, x, y, w, h, hairline);
    const int mid = x + w / 2;
    p.label(mid, y + 23, 10, "SHIFT LIGHT", soft, Center, Sans, 1);
    char text[20];
    if (cfg.shift && redline())
        snprintf(text, sizeof text, "%d", redline());
    else
        snprintf(text, sizeof text, "%s", cfg.shift ? "SET RPM" : "OFF");
    p.label(mid, y + h / 2 + 2, edit ? 26 : 29, text, a.main, Center, Display, 0, 124);
    p.label(mid, y + h - 18, 9, edit ? "RPM" : "TAP TO EDIT", muted, Center, Sans, 1);
}

void Dashboard::trace() {
    const auto& a = palettes[cfg.theme];
    Gauge g = cfg.slots[0];
    auto v = data.get(g);
    auto r = scale(g, cfg.metric, redline());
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
    if (screen == Leave) {
        panel(p, 190, 138, 580, 268, rgb(0x3a404b));
        p.label(cx, 182, 25, "Connect to your adapter", white, Center);
        p.label(cx, 228, 15, "In Vita Settings, open Network > Wi-Fi Settings", soft, Center);
        p.label(cx, 252, 15, "and select your adapter.", soft, Center);
        p.label(cx, 288, 13, "BMVita will close. Open it again once you are connected.", muted,
                Center);
        panel(p, leaveOpen, leaveTop, leaveWidth, leaveHeight, a.main, a.main);
        p.label(leaveOpen + leaveWidth / 2, leaveTop + leaveHeight / 2, 15, "Open Vita Settings",
                black, Center);
        panel(p, leaveCancel, leaveTop, leaveWidth, leaveHeight, hairline);
        p.label(leaveCancel + leaveWidth / 2, leaveTop + leaveHeight / 2, 15, "Cancel", white,
                Center);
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
    // Only the network name. The status in the header tells if ENET answers.
    const char* network = transport.network();
    p.label(553, 88, 12, network, transport.onNetwork() ? white : muted, RightEdge, Sans, 0, 262);
    p.label(543 - std::min(262, p.measure(12, network)), 88, 12, "Wi-Fi", muted, RightEdge);
    char ip[20];
    snprintf(ip, sizeof ip, "%d.%d.%d.%d", cfg.ip[0], cfg.ip[1], cfg.ip[2], cfg.ip[3]);
    const char* names[garageRows] = {"Data source", "Theme",          "Units",
                                     "Side gauges", "ENET discovery", "Gateway IP",
                                     "On launch",   "Reset peaks",    "Quit BMVita"};
    const char* choices[garageRows] = {demo ? "Simulator" : "ENET",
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
    carCard(car(), cfg.year);
    char value[40];
    const char* mode[] = {"Off", "Glow", "Pulse"};
    if (redline())
        snprintf(value, sizeof value, "%s  /  %d rpm", mode[cfg.shift], redline());
    else
        snprintf(value, sizeof value, "%s", cfg.shift ? "Set RPM" : "Off");
    panel(p, 612, 345, 320, 52, hairline);
    p.label(626, 371, 12, "Shift light", soft);
    p.label(912, 371, 13, value, a.main, RightEdge, Sans, 0, 190);
    const char* help[garageRows][2] = {
        {demo ? "Simulated readings, no car needed." : "Save ENET_WIFI in Vita Settings.",
         demo ? "Switch to ENET for the car." : "Park before connecting."},
        {"Press Triangle on the dashboard", "to cycle colors."},
        {"US uses psi, mph and Fahrenheit.", "Metric uses bar, km/h and Celsius."},
        {"Charts show the last 12 seconds.", "Segments follow the dial range."},
        {"Auto finds the adapter address.", "Startup checks for ENET_WIFI."},
        {"Set the adapter IP in simulator", "mode to use a manual gateway."},
        {"Auto waits for ENET_WIFI.", "Simulator stays offline."},
        {"Restart the peak readings.", "Trace history stays intact."},
        {"Save settings and disconnect", "from the ENET adapter."}};
    for (int i = 0; i < 2; i++)
        p.label(614, 426 + 26 * i, 12, help[row][i], muted, LeftEdge, Sans, 0, 316);
}

void Dashboard::carArt() {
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
}

void Dashboard::carCard(const Vehicle& v, int year) {
    const auto& a = palettes[cfg.theme];
    carArt();
    char text[64];
    snprintf(text, sizeof text, "%s   /   %s   %s", v.make, v.chassis, v.bodyName());
    p.label(614, 286, 11, text, soft, LeftEdge, Sans, 1, 250);
    snprintf(text, sizeof text, "%d", year);
    p.label(930, 286, 13, text, a.main, RightEdge, Sans, 1);
    p.label(614, 318, 23, v.model, white, LeftEdge, Display, 0, screen == Setup ? 250 : 316);
    if (screen == Setup) p.label(930, 318, 12, "Edit", a.main, RightEdge);
}

namespace {
void arrows(Paint& p, int y, Color c) {
    for (int d : {-1, 1}) {
        const int x = 302 + 247 * d;
        for (int t : {-1, 1})
            p.line(x, y, x - d * 6, y + t * 6, 2.4f, c);
    }
}
void applyButton(Paint& p, int y, Color accent, bool selected, const char* label) {
    panel(p, 30, y, 544, 62, accent, selected ? accent : mix(black, accent, 29));
    p.label(302, y + 31, 15, label, selected ? black : accent, Center, Sans, 1);
}
void detail(Paint& p, int y, const char* label, const char* value, Color c) {
    p.label(614, y, 12, label, muted);
    p.label(930, y, 14, value, c, RightEdge, Sans, 0, 166);
}
} // namespace

void Dashboard::carView() {
    const auto& a = palettes[cfg.theme];
    const auto& v = pick.car();
    carCard(v, pick.year);
    char text[64];
    snprintf(text, sizeof text, "%d - %d", v.first, v.last);
    detail(p, 365, "Model years", text, white);
    const int factory = v.referenceRpm(pick.year);
    if (factory) snprintf(text, sizeof text, "%d rpm", factory);
    detail(p, 402, "Stock redline", factory ? text : "Unverified", factory ? a.alt : muted);
    p.label(614, 448, 12, "One dashboard per model and chassis.", muted, LeftEdge, Sans, 0, 316);
    constexpr const char* names[] = {"Manufacturer", "Chassis", "Model", "Model year"};
    if (screen == List) {
        const int n = pick.options(field);
        const int start = 3 - std::min(3, (n - 1) / 2);
        p.label(44, 90, 17, names[field], white);
        snprintf(text, sizeof text, "%d %s", n, n == 1 ? "choice" : "choices");
        p.label(556, 90, 12, text, muted, RightEdge);
        for (int i = start; i < 7 && i < start + n; i++) {
            Selection sample = pick;
            sample.step(field, i - 3);
            sample.format(field, text);
            const int y = 123 + 48 * i;
            if (i == 3) {
                panel(p, 30, y, 544, 46, a.main, mix(black, a.main, 32));
                arrows(p, y + 23, a.main);
            }
            p.label(302, y + 23, i == 3 ? 18 : 15, text, i == 3 ? white : soft, Center, Sans, 0,
                    440);
        }
        return;
    }

    p.label(44, 88, 10, "VEHICLE DETAILS", muted, LeftEdge, Sans, 2);
    for (int i = 0; i < 4; i++) {
        pick.format(i, text);
        const int y = fieldStart + fieldStep * i;
        const bool active = i == field;
        panel(p, 30, y, 544, 55, active ? a.main : hairline,
              active ? mix(black, a.main, 28) : black);
        arrows(p, y + 27, active ? a.main : muted);
        p.label(84, y + 27, 12, names[i], active ? a.main : muted);
        p.label(518, y + 27, 16, text, active ? white : soft, RightEdge, Sans, 0, 300);
    }
    applyButton(p, 385, a.main, field == 4, "Load dashboard");
}

void Dashboard::shiftView() {
    const auto& a = palettes[cfg.theme];
    const int factory = car().referenceRpm(cfg.year), limit = editLimit ? editLimit : factory;
    carCard(car(), cfg.year);
    char value[32];
    if (factory) snprintf(value, sizeof value, "%d rpm", factory);
    detail(p, 365, "Stock redline", factory ? value : "Unverified", factory ? white : muted);
    if (limit) snprintf(value, sizeof value, "%d rpm", int(limit * 0.8f));
    detail(p, 401, "Glow starts", !editMode ? "Off" : limit ? value : "Set RPM", a.alt);
    p.label(614, 448, 12,
            limit ? "Display only. No change to the ECU." : "No warning until you set a redline.",
            muted, LeftEdge, Sans, 0, 316);

    p.label(44, 106, 11, "REDLINE", soft, LeftEdge, Sans, 2);
    p.label(560, 106, 13,
            editLimit ? "Custom"
            : factory ? "Factory"
                      : "Manual only",
            a.main, RightEdge);
    panel(p, 30, 139, 544, 98, shiftRow == 0 ? a.main : hairline,
          shiftRow == 0 ? mix(black, a.main, 24) : black);
    arrows(p, 188, shiftRow == 0 ? a.main : muted);
    if (limit) snprintf(value, sizeof value, "%d", limit);
    p.label(302, 188, 48, limit ? value : "--", white, Center, Display);
    p.label(456, 204, 14, "rpm", soft, Center);

    const char* modes[] = {"Off", "Glow", "Pulse"};
    for (int i = 0; i < 3; i++) {
        const int x = 32 + i * 180;
        const bool active = i == editMode, focused = active && shiftRow == 1;
        panel(p, x, 255, 176, 58, active ? a.main : hairline,
              focused  ? a.main
              : active ? mix(black, a.main, 40)
                       : black);
        p.label(x + 88, 284, 15, modes[i], focused ? black : active ? a.main : muted, Center);
    }
    const bool restore = shiftRow == 2;
    panel(p, 30, 327, 544, 48, restore ? a.main : hairline,
          restore ? mix(black, a.main, 40) : black);
    p.label(48, 351, 14, factory ? "Restore factory redline" : "Clear custom redline",
            restore ? white : soft);
    if (factory) snprintf(value, sizeof value, "%d rpm", factory);
    p.label(556, 351, 13,
            !editLimit ? (factory ? "In use" : "None set")
            : factory  ? value
                       : "Clear",
            restore ? a.main : muted, RightEdge);
    applyButton(p, 392, a.main, shiftRow == 3, "Save for this model");
}
} // namespace bm
