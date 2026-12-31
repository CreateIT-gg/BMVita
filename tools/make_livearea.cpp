// Optional host-side vector artwork generator. From the repository root:
// See the README for the host compiler command. The generated files ship in assets/.
#include <cairo-ft.h>
#include <png.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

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
static void wheel(double x) {
    cairo_save(cr);
    cairo_translate(cr, x, 143);
    circle(0, 0, 37, 0x080d17);
    circle(0, 0, 30, 0x698198);
    circle(0, 0, 28, 0x111a29);
    circle(0, 0, 23, 0x313947);
    rect(-22, -10, 7, 20, 0xe64529);
    for (int i = 0; i < 8; ++i) {
        cairo_rotate(cr, PI / 4);
        path({-2, -3, -8, -19, -8, -27, -5, -27, 3, -6});
        fill(0x07101e);
        path({-3, -3, -8, -19, -8, -27, -6, -27, -5, -19, 1, -4});
        fill(0xacc3d1);
    }
    circle(0, 0, 8, 0x101929);
    circle(0, 0, 4, 0x63748a);
    cairo_restore(cr);
}

// A small original two-door hatch with alternating lit and shaded facets.
static void hatch() {
    cairo_save(cr);
    cairo_translate(cr, 55, 216);
    glow(204, 179, 255, 16, 0x03060f, 1);
    path({1,   149, 5,   128, 8,   96,  17,  84,  53,  71,  95,  66,  125, 14,
          136, 8,   155, 6,   336, 5,   373, 12,  369, 20,  357, 23,  372, 78,
          378, 87,  383, 124, 391, 140, 390, 157, 377, 162, 32,  164, 1,   157});
    fill(0x08101a);
    path({92, 70,  124, 11,  136, 7,   170, 4,   324, 3,   371,
          11, 369, 13,  342, 11,  147, 11,  131, 15,  103, 70});
    fill(0xbac8dc);
    path({132, 19, 210, 19, 210, 67, 105, 67});
    fill(0x2a405c);
    path({131, 20, 195, 20, 145, 66, 107, 66});
    fill(0x4d6077);
    path({131, 20, 143, 20, 113, 66, 107, 66});
    fill(0xffb686);
    cairo_arc(cr, 129, 63, 9, PI * 1.2, PI * 2);
    stroke(3, 0x101626);
    path({210, 42, 210, 67, 164, 67, 171, 53, 185, 49, 187, 38, 199, 38, 202, 45});
    fill(0x0e1a2b);
    path({227, 18, 339, 18, 347, 60, 340, 64, 227, 67});
    fill(0x233954);
    path({228, 18, 275, 18, 234, 65, 228, 65});
    fill(0x3b5469);
    path({227, 18, 245, 18, 227, 39});
    fill(0x93a2ad);
    path({331, 19, 339, 19, 349, 61, 343, 63});
    fill(0xee9777);
    path({96, 69, 371, 65, 373, 69, 93, 74});
    fill(ice);
    path({10, 96, 20, 85, 53, 75, 95, 72, 371, 69, 380, 121, 387, 137, 380, 148, 8, 151});
    fill(0xff7028);
    path({10, 96, 20, 85, 53, 75, 95, 72, 371, 69, 372, 77, 117, 84, 38, 101});
    fill(0xffaf50);
    path({11, 122, 71, 109, 376, 88, 381, 124, 388, 134, 382, 147, 8, 151});
    fill(0xd53a21);
    path({54, 125, 323, 113, 296, 130, 104, 142});
    fill(0xaa2817);
    path({56, 145, 283, 132, 278, 149, 90, 151});
    fill(amber);
    path({8, 127, 15, 126, 38, 95, 353, 76, 354, 79, 41, 100, 18, 132, 7, 133});
    fill(0xffdf88);
    path({19, 91, 34, 89, 25, 103, 10, 114});
    fill(0x151e2b);
    path({16, 93, 30, 91, 19, 104, 9, 110});
    fill(ice);
    path({373, 83, 359, 85, 356, 113, 378, 112});
    fill(0x631627);
    path({373, 86, 362, 88, 361, 107, 377, 107});
    stroke(3, 0xff633e);
    path({4, 135, 24, 135, 15, 146, 3, 146});
    fill(0x101626);
    path({6, 139, 17, 139});
    stroke(2, ice);
    path({99, 73, 104, 101, 117, 143, 221, 142, 222, 72});
    stroke(1.3, 0x732422, .83);
    path({80, 96, 97, 96, 100, 102, 85, 102});
    fill(dark);
    rect(85, 97, 11, 2, ice);
    rect(185, 81, 23, 5, 0x943721);
    rect(186, 81, 21, 2, ice);
    path({122, 73, 122, 60, 110, 56, 99, 57, 95, 64, 100, 69, 113, 69, 116, 74});
    fill(dark);
    path({96, 63, 99, 57, 110, 56, 118, 60});
    fill(amber);
    for (double x : {70., 316.}) {
        cairo_arc(cr, x, 143, 45, PI, 2 * PI);
        fill(0x111a28);
        cairo_arc(cr, x, 143, 45, PI * 1.1, PI * 1.82);
        stroke(2, 0xffb262);
        wheel(x);
    }
    rect(109, 152, 165, 2, 0x485d72);
    path({9, 100, -57, 97, -57, 121, 10, 105});
    fill(0xffe7b5, .36);
    glow(17, 100, 53, 22, 0xffd299, .84);
    glow(15, 99, 23, 5, ice, 1);
    glow(370, 98, 35, 24, 0xfd311d, 1);
    cairo_restore(cr);
}

static void background() {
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
    hatch();
}

// Draw the Garage panel directly from the scene. Store contiguous RGBA bytes
// for the Vita framebuffer, with no PNG decoder needed inside the app.
static void write_garage() {
    constexpr int width = 320, height = 172;
    auto s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, width, height);
    cr = cairo_create(s);
    cairo_scale(cr, .54, .54);
    cairo_translate(cr, 0, -94);
    background();
    cairo_destroy(cr);
    cairo_surface_flush(s);
    std::vector<uint8_t> data;
    data.reserve(width * height * 4);
    for (int y = 0; y < height; ++y) {
        auto row = reinterpret_cast<const uint32_t*>(cairo_image_surface_get_data(s) +
                                                     y * cairo_image_surface_get_stride(s));
        for (int x = 0; x < width; ++x)
            data.insert(data.end(),
                        {uint8_t(row[x] >> 16), uint8_t(row[x] >> 8), uint8_t(row[x]), 255});
    }
    cairo_surface_destroy(s);
    FILE* out = std::fopen("assets/garage.rgba", "wb");
    if (!out || std::fwrite(data.data(), 1, data.size(), out) != data.size() || std::fclose(out)) {
        std::perror("assets/garage.rgba");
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
int main() {
    write_garage();
    write_asset("assets/icon0.png", 128, 128, bubble);
    write_asset("assets/bg.png", 840, 500, background);
    write_asset("assets/startup.png", 280, 158, startup);
    // Drop Cairo's scaled font cache before freeing the FreeType face.
    cairo_debug_reset_static_data();
    FT_Done_Face(face);
    FT_Done_FreeType(library);
}
