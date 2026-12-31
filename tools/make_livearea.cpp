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
// Profiles share a road plane. Coordinates are in illustration units with the
// origin at the top-left of each silhouette. Keep this order in sync with the
// body identifiers used by the Garage.
using Body = bm::Body;

struct Profile {
    double length, height, radius, front, rear; // Wheel centres and outside radius
    double glass, pillar, roof, end, tail;      // X along the glasshouse
    double belt, gap;                           // Y of shoulder, ground clearance
};
constexpr Profile designs[] = {
    // L    H  wheel F    R     A    B   roof  end tail  belt gap
    {412, 154, 36, 82, 350, 111, 238, 152, 350, 390, 63, 17}, // 3-door
    {437, 157, 36, 82, 363, 112, 218, 153, 369, 413, 64, 17}, // 5-door
    {477, 162, 37, 87, 386, 121, 236, 168, 414, 456, 65, 18}, // Clubman
    {474, 182, 40, 86, 379, 112, 228, 160, 395, 447, 70, 24}, // Countryman
    {412, 154, 36, 82, 350, 111, 238, 152, 350, 390, 63, 17}, // open MINI
    {489, 149, 35, 85, 383, 144, 252, 230, 308, 414, 61, 15}, // saloon
    {535, 153, 36, 94, 416, 155, 263, 241, 338, 450, 61, 15}, // long wheelbase
    {498, 156, 36, 87, 388, 142, 252, 223, 407, 468, 64, 16}, // estate
    {505, 161, 37, 89, 399, 145, 253, 233, 322, 473, 65, 19}, // tall fastback
    {476, 137, 35, 84, 372, 151, 294, 239, 293, 407, 54, 14}, // two-door
    {500, 141, 36, 88, 394, 149, 260, 243, 308, 450, 56, 14}, // four-door coupe
    {473, 140, 36, 85, 370, 148, 290, 230, 312, 405, 55, 14}, // open BMW
    {434, 147, 35, 80, 353, 139, 273, 213, 354, 410, 61, 15}, // compact 3
    {444, 152, 35, 83, 355, 132, 228, 211, 356, 421, 62, 16}, // compact 5
    {450, 169, 36, 88, 360, 96, 216, 190, 360, 428, 74, 18},  // people carrier
    {514, 181, 41, 93, 406, 133, 257, 213, 399, 475, 71, 26}, // SUV
    {508, 169, 41, 94, 402, 147, 263, 228, 309, 465, 61, 23}, // SUV coupe
    {481, 136, 37, 85, 378, 157, 295, 241, 292, 408, 53, 12}, // performance
};
static_assert(sizeof designs / sizeof designs[0] == int(Body::Count));

// Render twice with black and white paint to isolate the contribution of the
// body colour, including antialiased edges. Scene light and trim stay fixed.
static bool whitePaint;
static Color enamel(int brightness, Color reflected = 0) {
    return reflected + (whitePaint ? 0x010101u * brightness : 0);
}
static void curve(double x1, double y1, double x2, double y2, double x3, double y3) {
    cairo_curve_to(cr, x1, y1, x2, y2, x3, y3);
}

static void wheel(double x, const Profile& p, Body body) {
    bool sport = body == Body::MPerformance || body == Body::SportSUV;
    bool mini = body <= Body::MiniCabrio;
    int spokes = sport ? 5 : (mini ? 8 : (body == Body::LongSedan ? 14 : 10));
    Color metal = sport ? 0xffce8a : 0xb6c8d9;
    cairo_save(cr);
    cairo_translate(cr, x, p.height - p.radius);
    cairo_scale(cr, p.radius / 37, p.radius / 37);
    circle(0, 0, 37, 0x080c15);
    cairo_arc(cr, 0, 0, 35, .24, PI * .95);
    stroke(1.5, 0x263245);
    double rim = sport ? 31.5 : 29;
    circle(0, 0, rim, 0x748394);
    circle(0, 0, rim - 1.6, 0x0a121c);
    circle(0, 0, 22, 0x344052);
    circle(0, 0, 18, 0x272f3e);
    rect(-23, -11, 8, 22, sport ? 0xff8030 : 0xd63023);
    for (int i = 0; i < spokes; ++i) {
        cairo_rotate(cr, PI * 2 / spokes);
        path({-2, -3, -8, -19, -8, -rim + 2, -4, -rim + 1, 4, -6});
        fill(0x07101e);
        path({-3, -3, -8, -19, -8, -rim + 2, -5, -rim + 1, -4, -19, 1, -4});
        fill(metal);
        if (sport) {
            path({-3, -5, -2, -17, 10, -rim + 3, 13, -rim + 4, 2, -16, 2, -4});
            fill(metal);
        }
    }
    circle(0, 0, 7, 0x101929);
    circle(0, 0, 3.6, 0x889db1);
    cairo_restore(cr);
}

static void seat(double x, double belt) {
    path({x - 38, belt, x - 31, belt - 14, x - 18, belt - 17, x - 15, belt - 31, x, belt - 31,
          x - 2, belt - 18, x + 1, belt - 15, x + 1, belt});
    fill(0x101a29);
}

static void glazing(Body body, const Profile& p) {
    auto [l, h, r, f, b, a, k, c, d, e, y, g] = p;
    bool mini = body <= Body::MiniCabrio;
    bool open = body == Body::MiniCabrio || body == Body::Convertible;
    bool rails =
        body == Body::Touring || body == Body::SUV || body == Body::MPV || body == Body::Countryman;
    bool utility = rails || body == Body::Hatch3 || body == Body::Hatch5;
    double rake = mini ? 4 : 10;
    if (open) {
        seat(k - 2, y);
        seat(b - 22, y - 3);
        path({a, y, c - 10, 7, c + 6, 8, a + 20, y});
        fill(0x223650);
        path({a, y, c - 10, 7, c + 6, 8});
        stroke(4, ice);
        path({c + 6, 8, a + 20, y});
        stroke(4, dark);
        path({b - 13, y - 2, b - 7, y - 18, e - 11, y - 17, e + 4, y - 5});
        fill(0x141c2b);
        path({b - 62, y, b - 49, y - 14, e, y - 12, e + 6, y});
        fill(0x0c121d);
        path({a, y, k - 8, y - 2, b - 62, y - 6, b - 49, y - 14, e, y - 12});
        stroke(2, 0xa7c1d9);
        return;
    }
    if (rails) {
        path({c + 8, 6, c + 30, -3, d - 13, -3, d + 4, 4});
        stroke(4, 0x111827);
        path({c + 24, -4, d - 12, -4});
        stroke(1.5, 0xa8bcd3);
    } else if (!mini) {
        path({d - 27, 3, d - 19, -5, d - 15, 3});
        fill(dark);
    }
    cairo_move_to(cr, a - 3, y + 1);
    curve(a + (c - a) * .41, y * .50, c - 25, 4, c + 5, 3);
    curve(c + 28, .5, d - 30, 0, d, 3);
    curve(d + (e - d) * .34, 6, e - (e - d) * .40, y * .52, e + 6, y - rake);
    cairo_line_to(cr, e + 6, y + 4);
    fill(mini ? 0x080f1a : enamel(209, 0x271c14));
    if (mini) {
        // A contrasting floating roof with the rear lip slightly proud of the glass.
        cairo_move_to(cr, c - 14, 8);
        curve(c + 24, -2, d - 15, -1, d + 22, 3);
        cairo_line_to(cr, d + 42, 7);
        cairo_line_to(cr, d + 33, 13);
        cairo_line_to(cr, d + 9, 11);
        cairo_line_to(cr, c - 15, 12);
        fill(body == Body::Clubman || body == Body::Mini5 ? 0xf6ecd6 : dark);
        path({c - 9, 6, c + 25, 2, d + 13, 2, d + 38, 6});
        stroke(2.5, 0xbfc8d3);
        path({d + 14, 12, d + 23, 12, e + 3, y - 5, e - 6, y - 5});
        fill(0x304158);
    } else {
        cairo_move_to(cr, d + 6, 4);
        curve(d + (e - d) * .46, 10, e - 31, y - 30, e + 3, y - 11);
        cairo_line_to(cr, e - 14, y - 10);
        cairo_close_path(cr);
        fill(0x172435);
        if (utility) {
            path({d - 6, 3, d + 32, 4, d + 40, 8, d + 25, 13, d + 7, 12});
            fill(0x111824);
        }
    }
    cairo_move_to(cr, a - 3, y);
    curve(a + (c - a) * .41, y * .50, c - 24, 4, c + 5, 3);
    curve(c + 28, .5, d - 30, 0, d, 3);
    stroke(2.5, 0xffd6ae);
    cairo_move_to(cr, a, y);
    curve(a + (c - a) * .41, y * .50, c - 23, 5, c + 5, 5);
    stroke(mini ? 5 : 4, 0x0a101a);

    // Side glass, rear window return and reflections.
    double tip = e - (mini ? 20 : utility ? 32 : 46);
    cairo_save(cr);
    cairo_move_to(cr, a + 11, y - 2);
    curve(c - 30, 24, c - 14, 12, c + 12, 11);
    curve(c + 29, 9, d - 36, 8, d - 9, 12);
    curve(d + 4, 14, tip - 12, y - 26, tip, y - 20);
    if (mini) {
        curve(tip + 5, y - 10, tip + 4, y - 7, tip - 2, y - 7);
    } else {
        cairo_line_to(cr, tip - 12, y - 19);
        cairo_line_to(cr, tip - 22, y - 11);
    }
    cairo_close_path(cr);
    cairo_set_source_rgb(cr, .05, .08, .13);
    cairo_set_line_width(cr, 7);
    cairo_stroke_preserve(cr);
    cairo_clip(cr);
    auto pGlass = cairo_pattern_create_linear(0, 10, 0, y);
    stop(pGlass, 0, 0x17283d);
    stop(pGlass, .62, 0x395268);
    stop(pGlass, 1, 0x1c3148);
    cairo_set_source(cr, pGlass);
    cairo_paint(cr);
    cairo_pattern_destroy(pGlass);
    path({a, y, c + 7, 8, c + 67, 7, c - 6, y});
    fill(ice, .14);
    path({a + 13, y, c, 8, c + 19, 8, a + 29, y});
    fill(0xffbc80, .77);
    path({k + 5, 8, k + 58, 7, k + 4, y, k - 43, y});
    fill(ice, .16);
    path({k + 4, 8, k + 18, 9, k - 34, y, k - 43, y});
    fill(ice, .32);
    seat(k - 10, y);
    seat(b - 22, y - 1);
    cairo_arc(cr, a + 35, y, 12, PI * 1.13, PI * 1.98);
    stroke(3, 0x0a1220);
    path({k - 7, y, k - 4, 6, k + 8, 6, k + 7, y});
    fill(0x060d17);
    if (mini && (body == Body::Clubman || body == Body::Countryman || body == Body::Mini5)) {
        path({b - 45, y, b - 48, 5, b - 33, 5, b - 36, y});
        fill(dark);
    } else if (utility && !mini) {
        path({b - 42, y, b - 60, 5, b - 53, 5, b - 36, y});
        fill(dark);
    }
    cairo_restore(cr);
    path({a + 8, y, tip - (mini ? 0 : 20), y - (mini ? 6 : 10)});
    stroke(2, mini ? ice : 0xadc0d3);
}

static void lighting(const Profile& p, Body body) {
    double l = p.length, y = p.belt, bottom = p.height - p.gap;
    bool mini = body <= Body::MiniCabrio;
    bool race = body == Body::MPerformance || body == Body::SportSUV;
    if (mini) {
        cairo_save(cr);
        cairo_translate(cr, 19, y + 23);
        cairo_rotate(cr, .58);
        cairo_scale(cr, .61, 1);
        circle(0, 0, 17, 0x0c1620);
        circle(0, 0, 14.5, 0xfff7db);
        circle(0, 0, 10, 0x436077);
        circle(-3, 0, 7, ice);
        cairo_restore(cr);
        path({p.front + 12, y + 20, p.front + 33, y + 19, p.front + 34, y + 25, p.front + 16,
              y + 26});
        fill(dark);
        rect(p.front + 17, y + 21, 13, 2, ice);
    } else {
        path({6, y + 20, 56, y + 15, 43, y + 29, 6, y + 34});
        fill(0x0c1320);
        for (int n = 0; n < 2; ++n) {
            double x = 12 + n * 16, j = y + 24 - n * 3;
            path({x, j, x + 2, j + 5, x + 10, j + 4, x + 14, j - 2});
            stroke(3, race ? 0xffbd50 : 0xbef1ff);
        }
        path({9, y + 21, 54, y + 16});
        stroke(1.8, ice);
        path({6, y + 19, 0, y + 22, 2, y + 38, 8, y + 35});
        fill(dark);
    }
    double q = y - (mini ? 0 : 4);
    if (body == Body::Clubman) {
        cairo_move_to(cr, l - 8, q + 3);
        curve(l - 72, q + 1, l - 56, q + 25, l - 5, q + 20);
        fill(0x5a0f21);
        cairo_move_to(cr, l - 8, q + 6);
        curve(l - 60, q + 3, l - 49, q + 20, l - 7, q + 17);
        stroke(3, 0xff5728);
        path({l - 8, q + 10, l - 34, q + 11});
        stroke(2, 0xffb875);
    } else if (!mini) {
        double x = l - 59;
        path({l - 7, q, x, q + 5, x + 12, q + 19, l - 4, q + 17});
        fill(0x561725);
        path({l - 7, q + 3, x + 9, q + 7, x + 16, q + 13, l - 5, q + 13});
        stroke(3, 0xff5733);
        path({l - 7, q + 5, l - 27, q + 7});
        stroke(2, 0xffb675);
    } else {
        path({l - 13, q + 5, l - 30, q + 6, l - 31, q + 33, l - 9, q + 30});
        fill(0x54131c);
        path({l - 15, q + 8, l - 26, q + 9, l - 26, q + 27, l - 10, q + 26});
        stroke(3, 0xff5733);
    }
    path({3, bottom - 25, race ? 42. : 30., bottom - 28, race ? 28. : 18., bottom - 7, 2,
          bottom - 6});
    fill(0x07101c);
    path({5, bottom - 21, race ? 33. : 20., bottom - 23});
    stroke(2.3, race ? amber : ice);
    path({l - 30, bottom - 19, l - 5, bottom - 23, l - 4, bottom - 19, l - 29, bottom - 16});
    fill(0xf54b28);
    double light = y + (mini ? 23 : 25);
    path({8, light, -112, light - 5, -112, light + 29, 10, light + 4});
    fill(0xffe7b5, .24);
    glow(17, light, 61, 22, 0xffd299, .68);
    glow(15, light - 1, 27, 5, ice, .85);
    glow(l - 16, y + 11, 45, 24, 0xfd311d, .78);
}

static void coachwork(Body body, const Profile& p) {
    auto [l, h, r, f, b, a, k, c, d, e, y, g] = p;
    bool mini = body <= Body::MiniCabrio;
    bool tall = body == Body::SUV || body == Body::Countryman || body == Body::SportSUV;
    bool race = body == Body::MPerformance;
    bool rearDoor = !(body == Body::Mini3 || body == Body::MiniCabrio || body == Body::Coupe ||
                      body == Body::Convertible || body == Body::Hatch3 || race);
    double bottom = h - g, t = y - (mini ? 5 : 10);
    double lip = mini ? 9 : 3;
    cairo_save(cr);
    path({2, bottom, 4, bottom - 23, 8, bottom - 31, 6, y + 37, 9, y + 20});
    curve(20, y + (mini ? 5 : 12), a - 33, y + (mini ? 2 : 6), a, y - 1);
    cairo_line_to(cr, e, t);
    cairo_line_to(cr, l - lip - 12, t - 1);
    curve(l - 7, t - 2, l - lip, t + 4, l - lip, t + 12);
    cairo_line_to(cr, l - 5, bottom - 36);
    curve(l + 2, bottom - 30, l, bottom - 16, l - 6, bottom - 8);
    cairo_line_to(cr, l - 21, bottom);
    cairo_close_path(cr);
    cairo_clip(cr);
    auto finish = cairo_pattern_create_linear(0, y, 2, bottom);
    stop(finish, 0, enamel(175, 0x4e3527));
    stop(finish, .17, enamel(232, 0x110b08));
    stop(finish, .40, enamel(193, 0x080813));
    stop(finish, .78, enamel(90, 0x0b101d));
    stop(finish, .9, enamel(201, 0x18172b));
    stop(finish, 1, enamel(90, 0x0c0f19));
    cairo_set_source(cr, finish);
    cairo_paint(cr);
    cairo_pattern_destroy(finish);
    path({8, y + 22, a, y, e, t, l, t - 7, l, t + 8, a + 30, y + 9, f, y + 17});
    fill(0xffc78d, .46);
    path({36, y + 25, a + 5, y + 17, l - 7, t + 10, l - 7, t + 15, a, y + 22});
    fill(0xffead0, .68);
    path({f + 23, y + 22, l - 26, t + 15, b - 78, y + 22, a + 68, y + 27});
    fill(0x18172e, .36);
    path({f + 40, bottom - 19, b - 24, bottom - 38, b - 48, bottom - 15, f + 18, bottom - 13});
    fill(0x120d28, .36);
    path({f + 30, bottom - 13, b - 31, bottom - 26, b - 38, bottom - 14, f + 21, bottom - 10});
    fill(0xffd9a2, .23);
    rect(0, bottom - (tall ? 12 : 6), l, 14, 0x080f1d);
    path({b + r, bottom, b + r + 9, bottom - 10, l - 9, bottom - 16, l + 2, bottom - 17, l + 2,
          bottom});
    fill(0x09131e);
    path({f + 29, bottom - 4, b - 36, bottom - 6});
    stroke(2.5, race ? amber : 0x748598);
    if (mini)
        path({a, y, e, t});
    else
        path({a, y, e - 64, t});
    stroke(2.7, mini ? ice : 0xadc2d3);
    // Door seams and polished handles.
    double seam = std::max(f + r + 4, a + 3);
    path({a + 4, y + 2, seam + 3, y + 24, seam + 8, bottom - 11, rearDoor ? b - r - 23 : k,
          bottom - 11});
    stroke(1.6, 0x040612, .62);
    path({k, bottom - 12, k + 1, y + 16, k + 1, y - 1});
    stroke(1.6, 0x040612, .62);
    if (rearDoor) {
        path({b - r - 23, bottom - 11, b - r - 20, bottom - 24, b - 35, y + 31, b - 35, t + 3});
        stroke(1.6, 0x040612, .62);
    }
    for (int n = 0; n < (rearDoor ? 2 : 1); ++n) {
        double x = n == 0 ? k - 33 : b - 67;
        double j = n == 0 ? y + 9 : y + 5;
        rect(x, j, 24, 5, dark, .78);
        rect(x + 2, j, 20, 2, ice);
    }
    cairo_restore(cr);
    if (body == Body::LongSedan || body == Body::SportSUV || body == Body::Coupe || race) {
        path({seam + 14, y + 25, seam + 42, y + 24, seam + 28, y + 30, seam + 25, bottom - 18,
              seam + 19, bottom - 22});
        fill(0x080f19);
        path({seam + 19, y + 26, seam + 34, y + 25});
        stroke(2, race ? amber : ice);
    }
    if (race) {
        path({l - 60, t - 1, l - 7, t - 8, l + 5, t - 7, l - 4, t + 1});
        fill(dark);
        path({-3, bottom - 1, f - 19, bottom - 5, f - 18, bottom + 2, -5, bottom + 3});
        fill(dark);
        path({b - r - 24, bottom - 27, b - r - 2, bottom - 44, b - r - 5, bottom - 6, b - r - 41,
              bottom - 5});
        fill(0x0a101d);
        path({b - r - 28, bottom - 22, b - r - 3, bottom - 38});
        stroke(2, amber);
    }
    // Mirror and wheel arch mouldings.
    path({a + 27, y + 4, a + 22, y - 8, a + 6, y - 7, a + 1, y - 14, a + 9, y - 20, a + 25, y - 20,
          a + 31, y - 15, a + 34, y + 4});
    fill(0x09121f);
    path({a + 3, y - 14, a + 10, y - 20, a + 24, y - 20, a + 29, y - 15});
    fill(body == Body::Clubman ? ice : enamel(189, 0x393331));
    for (double x : {f, b}) {
        double arch = r + (mini || tall ? 9 : 4);
        cairo_arc(cr, x, h - r, arch, PI, 2 * PI);
        cairo_line_to(cr, x + arch, bottom);
        cairo_line_to(cr, x - arch, bottom);
        fill(0x0b1421);
        cairo_arc(cr, x, h - r, arch, PI * 1.12, PI * 1.78);
        stroke(1.8, 0xffdea8, .88);
        wheel(x, p, body);
    }
    lighting(p, body);
}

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
static Buffer render(Body body, bool white) {
    whitePaint = white;
    auto s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, width * sample, height * sample);
    cr = cairo_create(s);
    cairo_scale(cr, .54 * sample, .54 * sample);
    cairo_translate(cr, 0, -94);
    scenery();
    const auto& p = designs[int(body)];
    cairo_translate(cr, (width / .54 - p.length) / 2, 393 - p.height);
    glow(p.length * .5, p.height, p.length * .67, 19, 0x010510, 1);
    glow(p.length * .5, p.height - 6, p.length * .52, 13, 0x030712, 1);
    glazing(body, p);
    coachwork(body, p);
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

// The pack is a sequence of fixed-size records without a header. Each texel is
// R,G,B,weight. Add round(weight * paint / 255) to each base channel, clamp to
// 255, and make opaque. Scenery and non-paint surfaces have zero weight.
static void write_garage() {
    constexpr char file[] = "assets/cars.bin";
    FILE* out = std::fopen(file, "wb");
    if (!out) {
        std::perror(file);
        std::exit(1);
    }
    for (int index = 0; index < int(Body::Count); ++index) {
        auto darkPass = render(Body(index), false);
        auto lightPass = render(Body(index), true);
        Buffer data;
        data.reserve(width * height * 4);
        for (size_t i = 0; i < darkPass.size(); i += 3) {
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
