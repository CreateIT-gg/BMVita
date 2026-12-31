// Optional host-side vector artwork generator. From the repository root:
// See the README for the host compiler command. The generated files ship in assets/.
#include <cairo-ft.h>
#include <png.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "../src/vehicle.h"

using Color = uint32_t;
constexpr double PI = 3.141592653589793;
constexpr Color amber = 0xff7336, ice = 0xeff7ff, aqua = 0x50e3d4, dark = 0x080e18;
static cairo_t* cr;
static FT_Library library;
static FT_Face face;

static double channel(Color c, int shift) {
    return ((c >> shift) & 255) / 255.;
}
static void color(Color c, double alpha = 1) {
    cairo_set_source_rgba(cr, channel(c, 16), channel(c, 8), channel(c, 0), alpha);
}
static void stop(cairo_pattern_t* p, double pos, Color c, double a = 1) {
    cairo_pattern_add_color_stop_rgba(p, pos, channel(c, 16), channel(c, 8), channel(c, 0), a);
}
static void fill(Color c, double a = 1) {
    color(c, a);
    cairo_fill(cr);
}
static void stroke(double w, Color c, double a = 1) {
    color(c, a);
    cairo_set_line_width(cr, w);
    cairo_stroke(cr);
}
static void rect(double x, double y, double w, double h, Color c, double a = 1) {
    cairo_rectangle(cr, x, y, w, h);
    fill(c, a);
}
static void circle(double x, double y, double r, Color c, double a = 1) {
    cairo_arc(cr, x, y, r, 0, 2 * PI);
    fill(c, a);
}
static void path(std::initializer_list<double> xy) {
    auto it = xy.begin();
    cairo_move_to(cr, it[0], it[1]);
    for (it += 2; it != xy.end(); it += 2)
        cairo_line_to(cr, it[0], it[1]);
}
static void glow(double x, double y, double w, double h, Color c, double alpha) {
    cairo_save(cr);
    cairo_translate(cr, x, y);
    cairo_scale(cr, w, h);
    auto p = cairo_pattern_create_radial(0, 0, 0, 0, 0, 1);
    stop(p, 0, c, alpha);
    stop(p, .45, c, alpha * .32);
    stop(p, 1, c, 0);
    cairo_set_source(cr, p);
    cairo_paint(cr);
    cairo_pattern_destroy(p);
    cairo_restore(cr);
}
static void stripes(double x, double y, double s) {
    for (auto c : {aqua, ice, amber}) {
        path({x, y, x + 7 * s, y, x + 15 * s, y - 16 * s, x + 8 * s, y - 16 * s});
        fill(c);
        x += 10 * s;
    }
}
static void bubble() {
    rect(0, 0, 128, 128, dark);
    glow(58, 22, 92, 84, 0x335780, .8);
    glow(97, 56, 40, 53, amber, .55);
    cairo_translate(cr, 64, 66);
    auto arc = [](double r, double from, double to, double w, Color col) {
        cairo_arc(cr, 0, 0, r, from * PI / 180, to * PI / 180);
        stroke(w, col);
    };
    arc(54, 135, 405, 3, 0x354964);
    arc(54, 135, 208, 3, aqua);
    arc(54, 317, 405, 3, amber);
    for (int i = 0; i <= 30; ++i) {
        bool major = i % 3 == 0;
        cairo_save(cr);
        cairo_rotate(cr, (135 + i * 9) * PI / 180);
        path({major ? 34. : 41., 0, 49, 0});
        stroke(major ? 5 : 2.5, i < 6 ? aqua : i >= 21 ? amber : ice);
        cairo_restore(cr);
    }
    cairo_save(cr);
    cairo_rotate(cr, -.62);
    path({-20, 3, -20, -3, 0, -6, 48, -1, 48, 1, 0, 6});
    fill(0xfd481d);
    path({-20, -1, -20, -3, 0, -6, 48, -1, 48, 0, 0, 0});
    fill(0xffaa59);
    cairo_restore(cr);
    circle(0, 0, 12, dark);
    circle(0, 0, 10, ice);
    circle(0, 0, 6, 0x324966);
    stripes(-18, 43, 1.03);
}
static void startup() {
    rect(0, 0, 280, 158, dark);
    glow(80, 14, 225, 135, 0x1d3a5b, .92);
    for (int i = 248; i < 334; i += 29) {
        double x = i;
        path({x, 0, x + 22, 0, x - 79, 158, x - 101, 158});
        fill(ice, .045);
    }
    if (FT_Init_FreeType(&library) ||
        FT_New_Face(library, "assets/BarlowCondensed-Bold.ttf", 0, &face)) {
        std::fprintf(stderr, "Run from repository root with Barlow fonts available.\n");
        std::exit(1);
    }
    auto font = cairo_ft_font_face_create_for_ft_face(face, 0);
    cairo_save(cr);
    cairo_set_font_face(cr, font);
    cairo_set_font_size(cr, 74);
    cairo_text_extents_t ext{};
    cairo_text_extents(cr, "BMVita", &ext);
    cairo_translate(cr, (280 - 50 - ext.width) * .5, 82);
    stripes(0, -5, 1.25);
    cairo_translate(cr, 46, 0);
    cairo_matrix_t skew{1, 0, -.14, 1, 0, 0};
    cairo_transform(cr, &skew);
    cairo_move_to(cr, 0, 0);
    color(ice);
    cairo_show_text(cr, "BM");
    color(amber);
    cairo_show_text(cr, "Vita");
    cairo_restore(cr);
    cairo_font_face_destroy(font);
    rect(0, 104, 280, 54, 0x080e18, .92);
    rect(0, 103, 280, 2, amber);
}
// Render twice with black and white paint to isolate the contribution of the
// body colour, including antialiased edges. Scene light and trim stay fixed.
static bool whitePaint;
static Color enamel(int brightness, Color reflected = 0) {
    // Red is always the strongest reflection, so clamp there to stop channels carrying over.
    brightness = std::min(brightness, 255 - static_cast<int>(reflected >> 16));
    return reflected + (whitePaint ? 0x010101u * brightness : 0);
}
static void curve(double x1, double y1, double x2, double y2, double x3, double y3) {
    cairo_curve_to(cr, x1, y1, x2, y2, x3, y3);
}

#include "car_art.h"

static void scenery() {
    auto p = cairo_pattern_create_linear(0, 0, 0, 370);
    stop(p, 0, dark);
    stop(p, .26, 0x193754);
    stop(p, .5, 0x65516e);
    stop(p, .69, 0xff8056);
    stop(p, 1, 0xffca77);
    cairo_set_source(cr, p);
    cairo_paint(cr);
    cairo_pattern_destroy(p);
    glow(220, 220, 250, 210, 0xff6641, .7);
    uint32_t seed = 721;
    auto rnd = [&](int n) {
        seed = seed * 1664525 + 1013904223;
        return int((seed >> 8) % n);
    };
    for (int i = 0; i < 132; ++i) {
        int x = rnd(840), y = rnd(162);
        circle(x, y, .5 + rnd(9) / 10., ice, .42);
    }
    for (int i = 0; i < 23; ++i) {
        int x = rnd(840), y = 120 + rnd(160), w = 30 + rnd(150);
        rect(x, y, w, 1 + rnd(3), 0xffb083, .32);
    }
    glow(221, 198, 168, 168, 0xffad6d, .9);
    cairo_save(cr);
    cairo_arc(cr, 221, 198, 89, 0, 2 * PI);
    cairo_clip(cr);
    rect(131, 108, 180, 72, 0xffedb2);
    for (int i = 0; i < 8; ++i)
        rect(131, 181 + i * 13, 180, 12 - i, 0xffe293);
    cairo_restore(cr);
    path({0,   198, 38,  208, 91,  174, 159, 238, 224, 252, 308, 209, 329, 217,
          409, 145, 462, 181, 535, 178, 670, 270, 840, 160, 840, 350, 0,   350});
    fill(0x825163);
    path({281, 252, 409, 145, 386, 188, 394, 187, 369, 201, 354, 227});
    fill(0xef8466);
    path({0,   174, 55,  206, 70,  204, 151, 242, 168, 263, 249, 278, 339, 231, 354, 233,
          394, 205, 410, 212, 476, 162, 533, 171, 700, 240, 840, 135, 840, 359, 0,   359});
    fill(0x38364e);
    path({0,   214, 120, 250, 215, 299, 333, 270, 395, 237, 454, 207, 485,
          217, 535, 199, 675, 252, 786, 157, 840, 116, 840, 365, 0,   365});
    fill(0x19283b);
    for (int x = 0; x < 840;) {
        int y = 249 + rnd(66), w = 12 + rnd(32);
        rect(x, y, w, 354 - y, 0x0c1829);
        if (rnd(3) == 0) rect(x + 5, y - 12, 2, 12, 0x0c1829);
        for (int i = x + 3; i < x + w - 6; i += 6)
            for (int j = y + 4; j < 334; j += 7)
                if (rnd(4) == 0) rect(i, j, 3, 2, rnd(3) ? amber : aqua, .67);
        x += w;
    }
    rect(0, 328, 840, 172, dark);
    rect(0, 334, 840, 2, aqua, .6);
    rect(0, 342, 840, 3, 0x3d5266);
    for (int x = 0; x < 840; x += 89)
        rect(x, 346, 5, 13, 0x344356);
    rect(0, 359, 840, 3, 0x667799);
    rect(0, 362, 840, 138, 0x172031);
    for (int i = 0; i < 135; i++) {
        int x = rnd(840), y = 365 + rnd(135), w = 20 + rnd(135);
        rect(x, y, w, 1 + rnd(3), dark, .48);
    }
    rect(0, 380, 840, 2, 0x4f5865);
    rect(0, 477, 840, 23, dark);
    for (int x = -130; x < 840; x += 310) {
        double a = x;
        path({a, 432, a + 185, 432, a + 162, 444, a - 25, 444});
        fill(0xb8a9a1);
    }
    glow(684, 298, 327, 219, 0x030918, .95);
    for (int i = 0; i < 8; ++i) {
        int x = 410 + rnd(99), y = 306 + rnd(26), w = 150 + rnd(280);
        rect(x, y, w, 1 + rnd(3), 0xff4937, .73);
    }
}

// LiveArea remains model-independent. Long light trails lead out of the city.
static void background() {
    scenery();
    for (int i = 0; i < 3; ++i) {
        double dy = i * 8;
        Color tint = i == 0 ? aqua : (i == 1 ? ice : amber);
        for (double w : {19., 10., 3.}) {
            cairo_move_to(cr, -15, 293 + dy);
            curve(160, 295 + dy, 275, 320 + dy, 450, 360 + dy);
            curve(540, 381 + dy, 710, 386 + dy, 855, 380 + dy);
            stroke(w, tint, w == 3 ? .96 : .13);
        }
    }
    glow(172, 310, 166, 33, 0xffd4bd, .47);
    glow(172, 310, 68, 10, ice, .84);
    for (int i = 0; i < 4; ++i) {
        double dy = i * 7;
        path({0, 362 + dy, 328 - dy * 5, 374 + dy, 0, 366 + dy});
        fill(i < 2 ? aqua : amber, .26);
    }
}

// Draw in scene units, antialias fine trim at 3x resolution, then reduce to
// the actual 320 x 172 Garage slot. No image library is needed at runtime.
constexpr int width = 320, height = 172, sample = 3;
using Buffer = std::vector<uint8_t>;
static Buffer render(int index, bool white) {
    whitePaint = white;
    auto s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, width * sample, height * sample);
    cr = cairo_create(s);
    cairo_scale(cr, .54 * sample, .54 * sample);
    cairo_translate(cr, 0, -94);
    scenery();
    if (index >= 0) {
        const auto& car = designs[index];
        // Longer cars fill more of the frame. Each keeps its true proportions.
        const double scale = (250 + (car.length - 3821) * .028) / .54 / car.length;
        const double span = car.length * scale;
        cairo_translate(cr, (width / .54 - span) / 2 + 3, 393);
        glow(span * .5, 0, span * .60, 17, 0x010510, 1);
        glow(span * .5, -4, span * .52, 11, 0x030712, 1);
        cairo_scale(cr, scale, -scale);
        drawCar(car);
        drawBeams(car);
    }
    cairo_destroy(cr);
    cairo_surface_flush(s);
    Buffer data;
    data.reserve(width * height * 3);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            int sums[3]{};
            for (int i = 0; i < sample; ++i) {
                auto row = reinterpret_cast<const uint32_t*>(cairo_image_surface_get_data(s) +
                                                             (y * sample + i) *
                                                                 cairo_image_surface_get_stride(s));
                for (int j = 0; j < sample; ++j) {
                    uint32_t pixel = row[x * sample + j];
                    sums[0] += (pixel >> 16) & 255;
                    sums[1] += (pixel >> 8) & 255;
                    sums[2] += pixel & 255;
                }
            }
            for (int sum : sums)
                data.push_back((sum + sample * sample / 2) / (sample * sample));
        }
    }
    cairo_surface_destroy(s);
    return data;
}

// The pack starts with the sky rows that every picture shares, followed by one
// fixed-size record per drawing with the rows below. Each texel is R,G,B,weight.
// Add round(weight * paint / 255) to each base channel, clamp to 255, and make
// opaque. Scenery and non-paint surfaces have zero weight.
static void write_garage() {
    constexpr char file[] = "assets/cars.bin";
    FILE* out = std::fopen(file, "wb");
    if (!out) {
        std::perror(file);
        std::exit(1);
    }
    for (int index = -1; index < bm::artworkCount(); ++index) {
        if (index >= 0 && (std::strcmp(designs[index].chassis, bm::artwork(index).chassis) ||
                           std::strcmp(designs[index].trim, bm::artwork(index).trim))) {
            std::fprintf(stderr, "Drawing %d is out of step with src/car_art.inc\n", index);
            std::exit(1);
        }
        const auto darkPass = render(index, false), lightPass = render(index, true);
        const size_t split = width * bm::sharedRows * 3;
        Buffer data;
        for (size_t i = index < 0 ? 0 : split; i < (index < 0 ? split : darkPass.size()); i += 3) {
            int weight = 0;
            for (int channel = 0; channel < 3; ++channel) {
                data.push_back(darkPass[i + channel]);
                weight += int(lightPass[i + channel]) - darkPass[i + channel];
            }
            data.push_back(std::clamp((weight + 1) / 3, 0, 255));
        }
        if (std::fwrite(data.data(), 1, data.size(), out) != data.size()) {
            std::perror(file);
            std::exit(1);
        }
    }
    if (std::fclose(out)) {
        std::perror(file);
        std::exit(1);
    }
}

// Produce opaque indexed PNGs. Repeatedly split the highest-variance
// color cluster, keeping both fine gradient steps and tiny bright details.
struct Pixel {
    unsigned char rgb[3];
};
struct Box {
    size_t first, end;
    double score = 0;
    int axis = 0;
    double avg[3]{};
    Box(std::vector<Pixel>& data, size_t a, size_t b) : first(a), end(b) {
        for (int k = 0; k < 3; ++k) {
            double sum = 0, squares = 0;
            for (size_t i = a; i < b; ++i) {
                int v = data[i].rgb[k];
                sum += v;
                squares += v * v;
            }
            avg[k] = sum / (b - a);
            double variance = squares - sum * avg[k];
            if (variance > score) {
                score = variance;
                axis = k;
            }
        }
    }
};
static void write_asset(const char* name, int width, int height, void (*paint)()) {
    auto s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, width, height);
    cr = cairo_create(s);
    paint();
    cairo_destroy(cr);
    cairo_surface_flush(s);
    std::vector<Pixel> data;
    for (int y = 0; y < height; ++y) {
        auto row = reinterpret_cast<const uint32_t*>(cairo_image_surface_get_data(s) +
                                                     y * cairo_image_surface_get_stride(s));
        for (int x = 0; x < width; ++x)
            data.push_back(Pixel{{uint8_t(row[x] >> 16), uint8_t(row[x] >> 8), uint8_t(row[x])}});
    }
    cairo_surface_destroy(s);
    auto pixels = data;
    std::vector<Box> boxes{Box(data, 0, data.size())};
    while (boxes.size() < 256) {
        auto max = std::max_element(boxes.begin(), boxes.end(),
                                    [](auto& a, auto& b) { return a.score < b.score; });
        if (max->score < .1) break;
        size_t a = max->first, b = max->end;
        auto split = std::partition(data.begin() + a, data.begin() + b, [&](const Pixel& p) {
            return p.rgb[max->axis] <= max->avg[max->axis];
        });
        size_t mid = split - data.begin();
        *max = Box(data, a, mid);
        boxes.emplace_back(data, mid, b);
    }
    unsigned char palette[256][3]{};
    for (size_t i = 0; i < boxes.size(); ++i)
        for (int k = 0; k < 3; ++k)
            palette[i][k] = uint8_t(std::round(boxes[i].avg[k]));
    std::vector<unsigned char> out;
    for (auto pixel : pixels) {
        int best = 999999, match = 0;
        for (size_t i = 0; i < boxes.size(); ++i) {
            int dist = 0;
            for (int k = 0; k < 3; ++k) {
                int d = pixel.rgb[k] - palette[i][k];
                dist += d * d;
            }
            if (dist < best) {
                best = dist;
                match = int(i);
            }
        }
        out.push_back(match);
    }
    png_image img{};
    img.version = PNG_IMAGE_VERSION;
    img.width = width;
    img.height = height;
    img.format = PNG_FORMAT_RGB_COLORMAP;
    img.colormap_entries = unsigned(boxes.size());
    if (!png_image_write_to_file(&img, name, 0, out.data(), 0, palette)) {
        std::fprintf(stderr, "%s: %s\n", name, img.message);
        std::exit(1);
    }
}
// Pass "cars" to redraw only the Garage pictures.
int main(int argc, char** argv) {
    write_garage();
    if (argc > 1 && !std::strcmp(argv[1], "cars")) return 0;
    write_asset("assets/icon0.png", 128, 128, bubble);
    write_asset("assets/bg.png", 840, 500, background);
    write_asset("assets/startup.png", 280, 158, startup);
    // Drop Cairo's scaled font cache before freeing the FreeType face.
    cairo_debug_reset_static_data();
    FT_Done_Face(face);
    FT_Done_FreeType(library);
}
