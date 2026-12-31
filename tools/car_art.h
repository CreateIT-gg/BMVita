// Side views for the Garage, included by make_livearea.cpp. Every chassis has
// its own drawing built from exterior dimensions in millimetres, nose at x = 0
// and the road at y = 0. Published length, wheelbase and height set the
// proportions. The remaining points are eyeballed from reference photographs.
#pragma once

enum Shape { Saloon, Fastback, TwoDoor, Open, Estate, Hatch, Van, Suv, SuvCoupe, Mini, MiniOpen };
enum Face { Rings, Slim, Oval, Block, Round, Split };
enum Tail { Ell, Blade, High, Upright, Wide, Wedge, Square };
enum Rim { Multi, Star, Twin, Vee, Turbine, Eight, Disc };
enum Extra : unsigned {
    TwoDoors = 1,
    M = 2,       // M bodywork, brakes and mirrors
    Sport = 4,   // M Sport or JCW trim
    Rails = 8,   // roof rails
    Clad = 16,   // unpainted arches and sills
    Wing = 32,   // tall fixed rear wing
    Flares = 64, // separate arch blades of the MINI GP
    Electric = 128,
    Gold = 256,
    Armoured = 512,
    WhiteRoof = 1024,
    BlackRoof = 2048,
    CarbonRoof = 4096,
    Gill = 8192,    // vent behind the front wheel
    Kidneys = 16384 // tall grille of the newest cars
};
struct Design {
    const char *chassis, *trim;
    Shape shape;
    double length, base, height, nose; // nose is the front overhang
    double tyre;                       // rolling radius
    // Glasshouse. Windscreen foot from the front axle and its run back to the
    // roof, then roof end and rear glass foot from the rear axle.
    double cowl, screen, roofEnd, glassEnd;
    double hood, front, deck, belt; // heights
    double kink;                    // end of the side glass from the rear axle
    Face face;
    Tail tail;
    Rim rim;
    unsigned extra;
};
#include "car_designs.inc"

struct Point {
    double x, y;
};
using Line = std::vector<Point>;
static void bend(Line& line, Point b, Point c, Point d) {
    const Point a = line.back();
    for (int i = 1; i <= 24; ++i) {
        const double t = i / 24., u = 1 - t;
        line.push_back(
            {u * u * u * a.x + 3 * u * u * t * b.x + 3 * u * t * t * c.x + t * t * t * d.x,
             u * u * u * a.y + 3 * u * u * t * b.y + 3 * u * t * t * c.y + t * t * t * d.y});
    }
}
static double at(const Line& line, double x) {
    for (size_t i = 1; i < line.size(); ++i)
        if (line[i].x >= x) {
            const auto &a = line[i - 1], &b = line[i];
            return a.y + (b.y - a.y) * (x - a.x) / std::max(.01, b.x - a.x);
        }
    return line.back().y;
}
static Line inset(const Line& line, double by) {
    Line out;
    for (size_t i = 0; i < line.size(); ++i) {
        const auto &a = line[i ? i - 1 : 0], &b = line[std::min(i + 1, line.size() - 1)];
        const double dx = b.x - a.x, dy = b.y - a.y, n = std::max(.01, std::hypot(dx, dy));
        out.push_back({line[i].x + dy / n * by, line[i].y - dx / n * by});
    }
    return out;
}
static void trace(const Line& line, bool start = true) {
    for (const auto& p : line) {
        if (start)
            cairo_move_to(cr, p.x, p.y);
        else
            cairo_line_to(cr, p.x, p.y);
        start = false;
    }
}
static void shade(double y0, double y1, std::initializer_list<std::pair<double, Color>> stops) {
    auto p = cairo_pattern_create_linear(0, y0, 0, y1);
    for (const auto& s : stops)
        stop(p, s.first, s.second);
    cairo_set_source(cr, p);
    cairo_fill(cr);
    cairo_pattern_destroy(p);
}

static void drawWheel(const Design& d, double x) {
    const bool m = d.extra & M, sport = m || (d.extra & Sport);
    const double r = d.tyre, rim = r * (sport ? .79 : d.shape == Suv ? .75 : .74);
    const Color metal = d.extra & Gold ? 0xd7a653 : sport ? 0xaab4c2 : 0xc6d2de;
    cairo_save(cr);
    cairo_translate(cr, x, r);
    circle(0, 0, r, 0x090c13);
    cairo_arc(cr, 0, 0, r - 12, PI * .15, PI * .85);
    stroke(12, 0x343c4b);
    circle(0, 0, rim, 0x8693a3);
    circle(0, 0, rim - 14, 0x0a0f17);
    circle(0, 0, rim * .70, 0x3b4554);
    circle(0, 0, rim * .62, 0x2a323f);
    cairo_arc(cr, 0, 0, rim * .60, PI * .78, PI * 1.22);
    stroke(rim * .24, d.extra & Gold       ? 0xe0aa3e
                      : d.extra & Electric ? 0x55606d
                      : m                  ? 0x2b6cf0
                      : sport ? (d.shape == Mini || d.shape == MiniOpen ? 0xe02a2a : 0x2b6cf0)
                              : 0x6c7887);
    auto spoke = [&](double angle, double root, double tip, double lean, Color c) {
        cairo_save(cr);
        cairo_rotate(cr, angle);
        path({-root, rim * .12, -tip + lean, rim - 10, tip + lean, rim - 10, root, rim * .12});
        fill(c);
        cairo_restore(cr);
    };
    const auto ring = [&](int n, auto draw) {
        for (int i = 0; i < n; ++i)
            draw(PI * 2 * i / n + .12);
    };
    switch (d.rim) {
    case Multi:
        ring(15, [&](double a) { spoke(a, 9, 8, 0, metal); });
        break;
    case Star:
        ring(5, [&](double a) {
            spoke(a, 34, 27, 0, metal);
            spoke(a, 9, 7, 0, 0x5d6978);
        });
        break;
    case Twin:
        ring(5, [&](double a) {
            spoke(a - .17, 15, 11, -6, metal);
            spoke(a + .17, 15, 11, 6, metal);
        });
        break;
    case Vee:
        ring(7, [&](double a) {
            spoke(a, 11, 9, -34, metal);
            spoke(a, 11, 9, 34, metal);
        });
        break;
    case Turbine:
        ring(9, [&](double a) { spoke(a, 15, 19, 30, metal); });
        break;
    case Eight:
        ring(8, [&](double a) { spoke(a, 17, 14, 0, metal); });
        break;
    case Disc:
        circle(0, 0, rim - 16, 0x353d49);
        ring(4, [&](double a) { spoke(a, 40, 52, 22, metal); });
        cairo_arc(cr, 0, 0, rim - 24, .3, 1.5);
        stroke(14, 0xd8f03c);
        break;
    }
    circle(0, 0, rim * .19, 0x141b27);
    circle(0, 0, rim * .11, 0x93a1b2);
    cairo_arc(cr, 0, 0, rim - 6, PI * .25, PI * .85);
    stroke(9, 0xe4ebf2, .8);
    cairo_restore(cr);
}

static void drawSeat(double x, double foot, double top, bool lit = false) {
    const double h = top - foot;
    path({x - 170, foot - 60, x - 120, foot + h * .30, x - 90, foot + h * .52, x - 105,
          foot + h * .62, x - 90, foot + h * .92, x - 10, foot + h * .92, x + 10, foot + h * .62,
          x + 15, foot + h * .5, x + 40, foot - 60});
    fill(lit ? 0x6b4534 : 0x0b111c);
    if (!lit) return;
    path({x - 116, foot + h * .30, x - 88, foot + h * .52, x - 101, foot + h * .62, x - 88,
          foot + h * .90, x - 20, foot + h * .90});
    stroke(15, 0xffc48c, .8);
    path({x - 100, foot + h * .57, x + 10, foot + h * .57});
    stroke(14, 0x1a1418);
}

static void drawCar(const Design& d) {
    const double L = d.length, F = d.nose, R = F + d.base, H = d.height, T = d.tyre;
    const bool mini = d.shape == Mini || d.shape == MiniOpen;
    const bool open = d.shape == Open || d.shape == MiniOpen;
    const bool tall = d.shape == Suv || d.shape == SuvCoupe;
    const bool boxy = d.shape == Estate || d.shape == Hatch || d.shape == Van || d.shape == Suv ||
                      d.shape == Mini;
    const bool two = d.extra & TwoDoors, m = d.extra & M, sport = m || (d.extra & Sport);
    const bool clad = d.extra & Clad;
    const double sill = tall ? 235 : sport ? 135 : 165;
    const double cowl = F + d.cowl, roofF = cowl + d.screen, roofR = R + d.roofEnd,
                 foot = R + d.glassEnd;
    const double tailTop = d.deck, archR = T + (tall ? 58 : 44);

    // Outline from the front lip over the roof to the rear lip.
    Line outline{{70, sill + 30}};
    const double lip = d.face == Slim || d.face == Split ? 14 : 0;
    bend(outline, {20, sill + 60}, {6, sill + 130}, {6, sill + 210});
    if (mini) {
        bend(outline, {-2, d.front - 330}, {4, d.front - 130}, {48, d.front - 45});
        bend(outline, {75, d.front + 5}, {130, d.front + 28}, {230, d.front + 48});
    } else {
        bend(outline, {-6 + lip, d.front - 220}, {8 + lip, d.front - 90}, {36 + lip, d.front - 25});
        bend(outline, {52 + lip, d.front + 5}, {110, d.front + 26}, {210, d.front + 48});
    }
    const double x0 = outline.back().x, y0 = outline.back().y;
    bend(outline, {x0 + (cowl - x0) * .30, y0 + (d.hood - y0) * .50},
         {x0 + (cowl - x0) * .66, d.hood - 22}, {cowl, d.hood});
    const size_t cowlAt = outline.size() - 1;
    Line roof; // the closed roof, also used to place the windows
    {
        roof.push_back({cowl, d.hood});
        const double top = H - (mini ? 26 : 38);
        bend(roof, {cowl + d.screen * .42, d.hood + (top - d.hood) * .50},
             {roofF - d.screen * .20, top - 26}, {roofF, top});
        const double peak = roofF + (roofR - roofF) * (boxy ? .45 : .34);
        bend(roof, {roofF + (peak - roofF) * .4, H - 6}, {peak - (peak - roofF) * .3, H},
             {peak, H});
        const double fall = d.shape == SuvCoupe || d.shape == Fastback ? 62
                            : d.shape == Hatch                         ? 56
                            : boxy                                     ? 34
                                                                       : 58;
        bend(roof, {peak + (roofR - peak) * .4, H}, {roofR - (roofR - peak) * .32, H - fall * .5},
             {roofR, H - fall});
        const double dx = foot - roofR, dy = H - fall - d.deck;
        if (boxy)
            bend(roof, {roofR + dx * .45, H - fall - dy * .10},
                 {foot - dx * .22, d.deck + dy * .42}, {foot, d.deck});
        else
            bend(roof, {roofR + dx * .34, H - fall - dy * .20},
                 {foot - dx * .36, d.deck + dy * .20}, {foot, d.deck});
    }
    if (!open) outline.insert(outline.end(), roof.begin() + 1, roof.end());
    const double rearFoot = open ? R - 120 : foot;
    if (open) {
        outline.push_back({cowl + 60, d.belt + 18});
        outline.push_back({rearFoot, d.belt + (mini ? 55 : 48)});
    }
    if (boxy && !open) {
        bend(outline, {foot + (L - foot) * .55, d.deck - 40}, {L - 24, d.deck - 110},
             {L - 20, d.deck - 190});
        bend(outline, {L - 12, d.deck - 300}, {L - 26, sill + 420}, {L - 8, sill + 350});
    } else {
        const double lift = d.shape == Fastback || d.shape == TwoDoor ? 14 : 4;
        bend(outline, {rearFoot + (L - rearFoot) * .4, tailTop + lift - 2},
             {L - 170, tailTop + lift}, {L - 74, tailTop + lift - 8});
        bend(outline, {L - 40, tailTop - 10}, {L - 44, tailTop - 60}, {L - 34, tailTop - 160});
        bend(outline, {L - 22, tailTop - 260}, {L - 24, sill + 400}, {L - 6, sill + 340});
    }
    bend(outline, {L + 4, sill + 220}, {L - 14, sill + 90}, {L - 90, sill + 50});

    auto body = [&] {
        trace(outline);
        cairo_line_to(cr, R + archR, sill + 10);
        cairo_arc(cr, R, T, archR, -.2, PI + .2);
        cairo_line_to(cr, R - archR - 40, sill);
        cairo_line_to(cr, F + archR + 40, sill);
        cairo_arc(cr, F, T, archR, -.2, PI + .2);
        cairo_close_path(cr);
    };
    // Dark underbody and wheel wells sit behind the paint.
    path({130, sill - 5, L - 130, sill - 5, L - 160, sill + 260, 160, sill + 260});
    fill(0x04070d);
    circle(F, T, archR, 0x05080e);
    circle(R, T, archR, 0x05080e);

    if (d.extra & Rails) {
        const double a = roofF + 90, b = roofR - (d.shape == Suv ? 40 : 90);
        cairo_move_to(cr, a, at(roof, a) - 5);
        cairo_curve_to(cr, a + 60, at(roof, a) + 38, a + 160, H + 40, (a + b) / 2, H + 40);
        cairo_curve_to(cr, b - 160, H + 34, b - 60, at(roof, b) + 32, b, at(roof, b) - 8);
        stroke(24, d.shape == Estate || sport ? 0x161d29 : 0xaeb9c6);
    }
    if (!open && !mini) { // aerial fin
        const double x = roofR - 130;
        path({x, at(roof, x) - 6, x + 110, at(roof, x) + 52, x + 150, at(roof, x + 150) - 6});
        fill(0x10151f);
    }
    if (open) {
        const double top = H - (mini ? 40 : 60);
        drawSeat(cowl + (mini ? 1080 : 1230), d.belt - 20, top - 40, true);
        drawSeat(R - (mini ? 260 : 190), d.belt - 20, top - 130, true);
        // Screen, frame and door mirror glass.
        path({cowl, d.hood - 10, roofF - 40, top, roofF + 10, top - 4, cowl + 210, d.belt + 10});
        fill(0x3a5570);
        path({cowl + 60, d.hood, roofF - 26, top - 20, roofF - 6, top - 24, cowl + 130,
              d.hood - 10});
        fill(0xffbc80, .6);
        path({cowl - 10, d.hood - 10, roofF - 40, top, roofF + 14, top - 2});
        stroke(44, 0x111722);
        path({cowl + 60, d.hood + 34, roofF - 44, top + 14});
        stroke(12, 0xffdcb6, .85);
        path({cowl + 230, d.belt + 10, roofF + 10, top - 8});
        stroke(20, 0x111722);
        // Folded hood.
        if (mini) {
            cairo_move_to(cr, R - 60, d.belt - 40);
            cairo_curve_to(cr, R - 90, d.belt + 190, R + 40, d.belt + 205, R + 200, d.belt + 180);
            cairo_curve_to(cr, R + 330, d.belt + 165, R + 400, d.belt + 110, L - 110, d.deck - 40);
            cairo_close_path(cr);
            fill(0x3d485c);
            for (double y : {150., 105.}) {
                cairo_move_to(cr, R - 40, d.belt + y);
                cairo_curve_to(cr, R + 80, d.belt + y + 22, R + 200, d.belt + y + 10, R + 330,
                               d.belt + y - 45);
                stroke(13, 0x1c2432);
            }
        }
    }

    // Paint. The sunset lights the shoulders and the road darkens the flanks.
    body();
    cairo_save(cr);
    cairo_clip_preserve(cr);
    shade(d.belt + 60, sill,
          {{0, enamel(222, 0x21150f)},
           {.14, enamel(236, 0x140c08)},
           {.30, enamel(196, 0x0a0912)},
           {.52, enamel(150, 0x070a14)},
           {.66, enamel(118, 0x0a0e1a)},
           {.78, enamel(172, 0x130f1c)},
           {1, enamel(74, 0x0a0d17)}});
    // Roof, pillars and bonnet catch more sky.
    cairo_rectangle(cr, 0, d.belt + 60, L, H);
    shade(H, d.belt + 60, {{0, enamel(214, 0x291b14)}, {1, enamel(222, 0x21150f)}});
    // Bonnet crown and tail surface.
    Line crown(outline.begin() + 48, outline.begin() + cowlAt + 1);
    trace(inset(crown, 16));
    stroke(34, 0xffd9ad, .55);
    // Shoulder crease and the shadow below it.
    const double c0 = d.front - (mini ? 60 : 30), c1 = d.belt - (mini ? 62 : 74),
                 c2 = d.deck - (boxy ? 190 : 130);
    auto crease = [&](double off) {
        cairo_move_to(cr, mini ? 330 : 470, c0 + off);
        cairo_curve_to(cr, F + 400, c1 - 26 + off, cowl + 500, c1 + off, (F + R) / 2 + 300,
                       c1 + 8 + off);
        cairo_curve_to(cr, R - 300, c1 + 20 + off, R + 100, (c1 + c2) / 2 + 24 + off, L - 60,
                       c2 + off);
    };
    crease(-34);
    stroke(46, 0x0c0b1a, .30);
    crease(0);
    stroke(17, 0xffe3c0, .72);
    // Lower door sculpting.
    cairo_move_to(cr, F + archR + 60, sill + 175);
    cairo_curve_to(cr, F + 900, sill + 150, R - 900, sill + 190, R - archR - 20, sill + 300);
    stroke(30, 0x0b0a18, .34);
    cairo_move_to(cr, F + archR + 60, sill + 145);
    cairo_curve_to(cr, F + 900, sill + 120, R - 900, sill + 160, R - archR - 20, sill + 268);
    stroke(14, 0xffdcb4, .42);
    // Bumpers fall into shade at each end.
    auto ends = cairo_pattern_create_linear(0, 0, L, 0);
    stop(ends, 0, 0x060812, .52);
    stop(ends, .055, 0x060812, 0);
    stop(ends, .94, 0x060812, 0);
    stop(ends, 1, 0x060812, .55);
    cairo_set_source(cr, ends);
    cairo_paint(cr);
    cairo_pattern_destroy(ends);
    if (clad || (mini && !(d.extra & Flares))) {
        const double w = mini ? 34 : 52;
        for (double x : {F, R}) {
            cairo_arc(cr, x, T, archR + w / 2 - 6, -.35, PI + .35);
            stroke(w, 0x111620);
        }
        rect(0, sill - 20, L, clad ? 92 : 62, 0x111620);
        path({F + archR, sill + (clad ? 78 : 48), R - archR, sill + (clad ? 78 : 48)});
        stroke(9, sport ? 0x3a4352 : 0x707c8c);
    } else {
        rect(0, sill - 20, L, sport ? 52 : 42, 0x0b0f18);
        if (sport) {
            path({F + archR + 40, sill + 40, R - archR - 40, sill + 40});
            stroke(9, d.extra & Gold ? 0xc79a4a : 0x4d5868);
        }
    }
    cairo_restore(cr);
    cairo_new_path(cr);

    // Glass follows the roof, with the real pillar positions cut through it.
    const double bPost = two ? F + d.base * (mini ? .80 : .785)
                             : F + d.base * (d.shape == Van ? .60
                                             : mini         ? .60
                                                            : .645);
    const double end = R + d.kink;
    if (!open) {
        const double frame = mini ? 78 : d.shape == Suv || d.shape == Van ? 88 : 74;
        auto edge = inset(roof, frame);
        Line glass;
        const double base = d.belt, rise = mini ? 14 : 34;
        auto waist = [&](double x) { return base + rise * (x - cowl) / (end - cowl); };
        for (const auto& p : edge)
            if (p.y > waist(p.x) + 4 && p.x < end - (mini ? 0 : 20) &&
                (glass.empty() || p.x > glass.back().x))
                glass.push_back(p);
        if (glass.empty()) std::abort();
        const double rear = glass.back().y;
        if (mini) {
            glass.push_back({end + 14, waist(end) + 30});
            glass.push_back({end - 6, waist(end)});
        } else {
            // The forward flick at the foot of the last pillar.
            const double kinkY = waist(end) + std::min(110., (rear - waist(end)) * .55);
            if (kinkY < rear - 5) glass.push_back({end + 22, kinkY});
            glass.push_back({end - 34, waist(end) + 26});
            glass.push_back({end - 84, waist(end)});
        }
        glass.push_back({glass.front().x + 20, waist(glass.front().x)});
        if (mini) {
            // Blacked-out pillars carry the roof as a separate cap.
            Line band = roof;
            band.push_back({foot, d.deck - 20});
            band.push_back({cowl, d.belt - 10});
            trace(band);
            fill(0x0a0f18);
        }
        cairo_save(cr);
        trace(glass);
        cairo_close_path(cr);
        cairo_set_line_join(cr, CAIRO_LINE_JOIN_ROUND);
        color(0x090d15);
        cairo_set_line_width(cr, d.extra & Armoured ? 50 : 26);
        cairo_stroke_preserve(cr);
        cairo_clip_preserve(cr);
        shade(H, d.belt, {{0, 0x14233a}, {.55, 0x3a556d}, {1, 0x1c3148}});
        drawSeat(bPost - (two ? 330 : 60), d.belt, H - 170);
        if (!(two && d.shape != Mini)) drawSeat(R - (tall ? 250 : 330), d.belt, H - 190);
        // Sky and sunset reflections lean with the windscreen.
        const double lean = d.screen * .62;
        auto streak = [&](double x, double w, Color c, double a) {
            path({x, d.belt - 30, x + lean, H, x + lean + w, H, x + w, d.belt - 30});
            fill(c, a);
        };
        streak(cowl + 230, 190, 0xffbc80, .62);
        streak(bPost - 420, 260, ice, .13);
        streak(bPost - 380, 70, ice, .24);
        streak(bPost + 190, 330, ice, .11);
        // Pillars.
        auto post = [&](double x, double w, double tilt) {
            path({x - w / 2, d.belt - 40, x - w / 2 + tilt, H, x + w / 2 + tilt, H, x + w / 2,
                  d.belt - 40});
            fill(0x090d15);
        };
        const double thick = d.extra & Armoured ? 1.5 : 1;
        post(bPost, (two ? 60 : 96) * thick, two ? -26 : -14);
        const bool longRoof = d.shape == Suv || d.shape == Estate || d.shape == Van;
        if (!two && !mini) post(R - (longRoof ? 30 : 74), (longRoof ? 84 : 38) * thick, -34);
        if (d.shape == Van) post(cowl + 420, 42, 200);
        if (!two && d.shape == Mini) post(R - 30, 60, -18);
        cairo_restore(cr);
        cairo_new_path(cr);
        // Bright or black window surround.
        Line sillLine{{glass.front().x + 10, waist(glass.front().x) - 6},
                      {end - 80, waist(end) - 6}};
        trace(sillLine);
        stroke(14, sport ? 0x232b38 : mini ? 0xd3dbe4 : 0xb7c3d0);
        if (mini) {
            Line cap;
            for (const auto& p : roof)
                if (p.x > roofF - 70 && p.y > H - 150) cap.push_back(p);
            Line under = inset(cap, 74);
            trace(cap);
            for (size_t i = under.size(); i-- > 0;)
                cairo_line_to(cr, under[i].x, std::max(under[i].y, H - 140));
            cairo_close_path(cr);
            if (d.extra & WhiteRoof)
                fill(0xf3ead9);
            else if (d.extra & BlackRoof)
                fill(0x171d28);
            else if (d.extra & Sport)
                fill(0xc8202a);
            else
                fill(enamel(206, 0x33241a));
        } else if (d.extra & CarbonRoof) {
            Line cap;
            for (const auto& p : roof)
                if (p.x > roofF && p.x < roofR + 30) cap.push_back(p);
            trace(inset(cap, 16));
            stroke(36, 0x171c26);
        }
        // Windscreen and rear glass seen edge-on, then the sunlit roof edge.
        Line screen, rearGlass, ridge;
        for (const auto& p : roof) {
            if (p.x < roofF - 40) screen.push_back(p);
            if (p.x > roofR + (foot - roofR) * .16 && p.x < foot - 20) rearGlass.push_back(p);
            if (p.x > roofF - 160 && p.x < roofR + 20) ridge.push_back(p);
        }
        trace(inset(screen, 11));
        stroke(26, 0x111a28);
        trace(inset(rearGlass, 11));
        stroke(boxy ? 34 : 24, 0x3b566e);
        trace(inset(ridge, 6));
        stroke(12, 0xffdcb6, .7);
    }

    // Spoilers.
    if (!open && boxy) {
        const double y = at(roof, roofR);
        path({roofR - 90, y - 4, roofR + 60, y + 4, roofR + (sport ? 235 : 180), y - 26,
              roofR + (sport ? 220 : 170), y - 62, roofR + 20, y - 58});
        if (mini)
            fill(0x2a3444);
        else
            fill(enamel(sport ? 120 : 168, 0x271a14));
    }
    if (d.extra & Wing) {
        const double x = boxy ? roofR - 60 : L - 400, y = boxy ? at(roof, x) : at(outline, x + 90);
        const double up = boxy ? 95 : 140;
        const Color accent = boxy ? 0xc8202a : 0xff7a1c;
        for (double leg : {70., 200.}) {
            path({x + leg, y - 60, x + leg + 60, y + up, x + leg + 100, y + up, x + leg + 60,
                  y - 60});
            fill(0x0d121b);
        }
        path({x, y + up - 6, x + 60, y + up + 34, x + 400, y + up + 62, x + 410, y + up + 26,
              x + 60, y + up - 16});
        fill(0x46536a);
        path({x + 40, y + up + 26, x + 390, y + up + 58});
        stroke(12, 0xffdcb6, .8);
        path({x + 330, y + up - 50, x + 402, y + up - 44, x + 420, y + up + 72, x + 344,
              y + up + 66});
        fill(accent);
    } else if (sport && !boxy) {
        const double y = at(outline, L - 200);
        path({L - 290, y - 6, L - 60, y + 30, L - 44, y + 18, L - 80, y - 14});
        fill(m ? 0x121824 : enamel(190, 0x33241a));
    }

    // Shut lines, handles and fuel door.
    const double doorFront = cowl + (mini ? 30 : tall ? 20 : 70);
    const double top = d.belt - 14;
    auto seam = [&](std::initializer_list<double> xy) {
        path(xy);
        stroke(12, 0x04060c, .68);
    };
    const double low = sill + (clad ? 78 : 58);
    seam({doorFront + 40, top, doorFront - 10, top - 190, doorFront + 30, low + 90, doorFront + 70,
          low, bPost - 30, low});
    seam({bPost - 30, low, bPost, low + 90, bPost + 6, top});
    if (!two) {
        const double back = R - archR - 6;
        seam({bPost, low, back - 60, low, back - 10, low + 120, R - archR * .72, T + archR * .78,
              R - 40, T + archR + 40, R - 30, top + 20});
    }
    // Bonnet cut.
    path({mini ? 250. : 330., y0 - 8, cowl - 120, d.hood - 70, cowl + 10, d.hood - 60});
    stroke(9, 0x04060c, .5);
    auto handle = [&](double x) {
        const double y = d.belt - (mini ? 105 : 118);
        rect(x, y - 24, 190, 30, 0x0a0d16, .62);
        rect(x + 6, y - 8, 178, 18, sport && !m ? 0xcdd5de : 0xe6ebf0);
    };
    handle(bPost - 260);
    if (!two) handle(R - (mini ? 270 : 230));

    // Front wing vent.
    if (d.extra & Gill) {
        const double x = F + archR + 46, y = std::min(d.front - 40, d.belt - 190);
        if (m) {
            path({x, y - 10, x + 190, y + 12, x + 172, y - 34, x + 14, y - 62});
            fill(0x0a0e17);
            path({x + 12, y - 28, x + 176, y - 8});
            stroke(11, 0xd5dde6);
        } else {
            path({x - 14, y, x + 14, y - 4, x + 34, y - 190, x + 16, y - 200});
            fill(0x0a0e17);
        }
    }
    if (mini && d.shape != MiniOpen && d.face != Round) {
        // Side scuttle ahead of the door.
        const double x = F + archR + 20, y = d.belt - 150;
        path({x, y - 20, x + 200, y + 24, x + 196, y - 26, x + 16, y - 62});
        fill(0x0c111b);
        path({x + 14, y - 34, x + 186, y + 4});
        stroke(10, d.extra & Electric ? 0xd8f03c : sport ? 0xd42a30 : 0xc4ced8);
    }
    if (d.extra & Electric) {
        path({F + archR + 60, sill + 96, R - archR - 60, sill + 96});
        stroke(13, 0xd8f03c, .85);
    }

    // Mirror.
    const double mx = cowl + (open ? 260 : d.screen * (mini ? .62 : .46)) + 60, my = d.belt + 14;
    path({mx - 10, my - 14, mx + 20, my + 40, mx - 70, my + 58, mx - 76, my + 120, mx - 10,
          my + 146, mx + 90, my + 140, mx + 112, my + 60, mx + 70, my + 30, mx + 60, my - 14});
    fill(0x0b1019);
    path({mx - 76, my + 92, mx - 66, my + 134, mx - 6, my + 150, mx + 84, my + 142, mx + 98,
          my + 98});
    if (d.extra & (CarbonRoof | Flares))
        fill(0x1b212c);
    else if (d.extra & Electric)
        fill(0xd8f03c);
    else if (d.extra & WhiteRoof)
        fill(0xf3ead9);
    else
        fill(enamel(212, 0x33241a));

    // Arches: blades on the GP, a tight gap on everything else.
    for (double x : {F, R}) {
        if (d.extra & Flares) {
            cairo_arc(cr, x, T, archR + 34, -.12, PI + .12);
            stroke(76, 0x181e29);
            cairo_arc(cr, x, T, archR + 66, .3, PI - .3);
            stroke(12, 0x7f8b9a);
        }
        cairo_arc(cr, x, T, archR - 2, .1, PI - .1);
        stroke(12, 0xffdcae, clad || mini ? .32 : .6);
        drawWheel(d, x);
    }

    // Front lights, grille edge and intake.
    const double n = d.front;
    if (d.face == Oval || d.face == Round) {
        cairo_save(cr);
        cairo_translate(cr, d.face == Round ? 190 : 205, n - 92);
        cairo_rotate(cr, d.face == Round ? -.18 : -.30);
        cairo_scale(cr, d.face == Round ? .62 : .60, 1);
        circle(0, 0, 122, 0x0b111b);
        circle(0, 0, 106, 0xfff6dc);
        circle(0, 0, 78, 0x3d566c);
        circle(-14, 8, 50, ice);
        cairo_restore(cr);
        path({14, n - 160, 40, n - 70, 66, n - 70, 46, n - 170, 40, n - 420, 14, n - 410});
        fill(d.face == Round ? 0x0d131d : 0x1a212d);
        if (d.face == Oval) {
            path({20, n - 150, 46, n - 66});
            stroke(16, 0xd6dee6);
        }
    } else if (d.face == Block) {
        cairo_move_to(cr, 90, n - 60);
        cairo_curve_to(cr, 150, n - 6, 270, n - 6, 330, n - 34);
        cairo_curve_to(cr, 372, n - 90, 350, n - 200, 290, n - 226);
        cairo_curve_to(cr, 210, n - 244, 120, n - 230, 96, n - 200);
        cairo_close_path(cr);
        color(0xf4eddc);
        cairo_fill_preserve(cr);
        stroke(22, 0x0d131d);
        circle(200, n - 122, 62, 0x3d566c);
        circle(186, n - 116, 40, ice);
        path({12, n - 150, 44, n - 60, 70, n - 70, 50, n - 400, 12, n - 390});
        fill(0x1a212d);
    } else {
        const bool slim = d.face != Rings;
        const double back = tall ? 520 : slim ? 500 : 470, h = slim ? 92 : 128;
        path({66, n - 30, 200, n + 4, back, n + (tall ? 0 : 16), back - 70, n - h * .62, 210,
              n - h - 8, 54, n - h - 6});
        fill(0x0a0f19);
        if (slim) {
            for (double x : {130., 285.}) {
                path({x, n - 20, x + 105, n - 6, x + 80, n - 62, x + 14, n - 72});
                stroke(17, 0xe9f6ff);
            }
        } else {
            for (double x : {146., 290.}) {
                circle(x, n - 62 + (x > 200 ? 8 : 0), x > 200 ? 40 : 46, 0xdaf1ff);
                circle(x, n - 62 + (x > 200 ? 8 : 0), x > 200 ? 25 : 30, 0x33485c);
            }
            path({90, n - 24, back - 40, n + 6});
            stroke(11, 0xbfe6ff, .8);
        }
        // The kidneys show as a dark edge with a bright rim.
        const double deep = d.extra & Kidneys ? 330 : tall ? 240 : slim ? 210 : 175;
        path({18, n - 40, 56, n - 26, 50, n - deep, 12, n - deep + 10});
        fill(0x090d15);
        path({26, n - 34, 18, n - deep + 6});
        stroke(13, sport ? 0x3d4655 : 0xc9d4df);
    }
    const double air = sill + 60;
    path({14, air + 130, sport ? 215. : 170., air + 112, sport ? 170. : 130., air + 36, 34,
          air + 30});
    fill(0x080c14);
    if (!sport && !mini) {
        circle(150, air + 84, 26, 0xd9e6f0);
    } else if (sport) {
        path({22, air + 122, 205, air + 106});
        stroke(12, d.extra & Gold ? 0xd7a653 : 0x5b6675);
        path({22, sill + 58, 90, sill + 34, F - archR + 6, sill + 26, F - archR + 6, sill, 50,
              sill + 10});
        fill(0x0c111a);
    }

    // Rear lights.
    const double q = open || !boxy ? d.deck : d.deck - (mini ? 40 : 60);
    const Color lamp = 0x6a1420, lit = 0xff4a2e;
    auto lens = [&](std::initializer_list<double> shell, std::initializer_list<double> tube,
                    double w) {
        path(shell);
        fill(lamp);
        path(tube);
        stroke(w, lit);
    };
    switch (d.tail) {
    case Ell:
        lens({L - 42, q - 50, L - 330, q - 74, L - 250, q - 190, L - 30, q - 206},
             {L - 50, q - 78, L - 250, q - 98, L - 210, q - 160, L - 44, q - 170}, 22);
        break;
    case Blade:
        lens({L - 42, q - 52, L - 410, q - 66, L - 330, q - 136, L - 32, q - 160},
             {L - 48, q - 80, L - 330, q - 90, L - 280, q - 118, L - 44, q - 130}, 19);
        break;
    case High:
        lens({L - 30, q - 60, L - 330, q - 84, L - 300, q - 170, L - 150, q - 250, L - 20, q - 250},
             {L - 40, q - 92, L - 280, q - 112, L - 250, q - 150, L - 60, q - 160}, 24);
        break;
    case Upright:
        lens({L - 60, q - 60, L - 200, q - 66, L - 214, q - 300, L - 28, q - 290},
             {L - 76, q - 92, L - 172, q - 96, L - 180, q - 262, L - 56, q - 256}, 24);
        break;
    case Wide:
        lens({L - 30, q - 110, L - 360, q - 130, L - 390, q - 200, L - 330, q - 258, L - 20,
              q - 262},
             {L - 40, q - 140, L - 320, q - 158, L - 336, q - 200, L - 300, q - 226, L - 40,
              q - 232},
             23);
        break;
    case Wedge:
        lens({L - 56, q - 80, L - 230, q - 170, L - 40, q - 300},
             {L - 66, q - 122, L - 170, q - 172, L - 58, q - 246}, 26);
        break;
    case Square:
        lens({L - 50, q - 46, L - 290, q - 60, L - 296, q - 170, L - 210, q - 240, L - 24, q - 236},
             {L - 60, q - 80, L - 246, q - 92, L - 240, q - 160, L - 60, q - 176}, 24);
        break;
    }
    path({L - 14, sill + 300, L - 170, sill + 290});
    stroke(18, 0xb82a22);
    if (sport) {
        path({R + archR - 6, sill + 4, L - 90, sill + 40, L - 30, sill + 96, R + archR + 30,
              sill + 62});
        fill(0x0a0e16);
    }
    if (d.extra & Kidneys || d.face == Split) {
        // Newer cars have a crisp black rear apron.
        path({R + archR + 30, sill + 60, L - 60, sill + 120});
        stroke(16, 0x39424f);
    }
}

// Lamp glow and the beam on the road ahead.
static void drawBeams(const Design& d) {
    const double y = d.front - 80, L = d.length;
    path({40, y + 30, -1250, y + 60, -1250, y - 330, 40, y - 40});
    auto beam = cairo_pattern_create_linear(-1250, 0, 60, 0);
    stop(beam, 0, 0xffe7b5, 0);
    stop(beam, 1, 0xffe7b5, .42);
    cairo_set_source(cr, beam);
    cairo_fill(cr);
    cairo_pattern_destroy(beam);
    glow(150, y, 560, 210, 0xffd299, .50);
    glow(140, y, 230, 80, ice, .60);
    glow(L - 90, d.deck - 160, 420, 230, 0xfd311d, .62);
}
