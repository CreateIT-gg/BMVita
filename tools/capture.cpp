#include "dashboard.h"
#include <png.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

using namespace bm;
static Dashboard dashboard;
static uint32_t pixels[W * H], now = 0;
static void save(const char* path) {
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    image.width = W;
    image.height = H;
    image.format = PNG_FORMAT_RGBA;
    if (!png_image_write_to_file(&image, path, 0, pixels, 0, nullptr)) {
        fprintf(stderr, "%s: %s\n", path, image.message);
        std::exit(1);
    }
    png_image_free(&image);
}
static void capture(const char* path, uint32_t keys = 0, float throttle = -1.f) {
    if (!dashboard.frame(now++, Input{keys, -1, -1, throttle}, pixels)) std::exit(1);
    // Let the screen transition finish before saving a still.
    for (const auto end = now + 600; now < end; now += 33)
        dashboard.frame(now, Input{0, -1, -1, throttle}, pixels);
    save(path);
}
int main() {
    if (!dashboard.init(nullptr, bm::Launch::Simulator)) return 1;
    for (; now < 35200; now += 200)
        dashboard.frame(now, Input{}, pixels);
    capture("docs/drive.png");
    capture("docs/garage.png", Start);
    capture("docs/shift.png", R);
    dashboard.frame(now++, Input{Circle}, pixels);
    dashboard.frame(now++, Input{Square}, pixels);
    dashboard.frame(now++, Input{Right}, pixels);
    Selection picker{defaultVehicle(), 2019};
    picker.step(0, 1);
    for (int i = 0; i < picker.options(1) && strcmp(picker.car().chassis, "F82"); ++i) {
        picker.step(1, 1);
        dashboard.frame(now++, Input{R}, pixels);
    }
    if (strcmp(picker.car().chassis, "F82")) return 1;
    dashboard.frame(now++, Input{Down}, pixels);
    dashboard.frame(now++, Input{Right}, pixels);
    capture("docs/vehicle.png");
    dashboard.frame(now++, Input{Circle}, pixels);
    dashboard.frame(now++, Input{Circle}, pixels);
    capture("docs/grid.png", Square | Triangle);
    capture("docs/trace.png", Square | Triangle);
    dashboard.frame(now++, Input{Circle}, pixels);
    dashboard.frame(now++, Input{Cross}, pixels);
    dashboard.frame(now++, Input{0, 700, 295, 1.f}, pixels);
    capture("docs/tach.png", Triangle, 1.f);
    // The same view in every palette, starting again from Sunset.
    dashboard.frame(now++, Input{L}, pixels);
    while (dashboard.settings().slots[0] != BOOST)
        dashboard.frame(now++, Input{L}, pixels);
    while (dashboard.settings().theme != 0)
        dashboard.frame(now++, Input{Triangle}, pixels);
    for (const auto end = now + 35000; now < end; now += 200)
        dashboard.frame(now, Input{}, pixels);
    for (const char* path :
         {"docs/themes/sunset.png", "docs/themes/glacier.png", "docs/themes/matcha.png",
          "docs/themes/arcade.png", "docs/themes/rally.png"}) {
        // Save each palette at a similar engine speed for an easy comparison.
        float before;
        do {
            before = dashboard.reading(RPM).value;
            dashboard.frame(now, Input{}, pixels);
            now += 33;
        } while (before >= 4700 || dashboard.reading(RPM).value < 4700);
        save(path);
        dashboard.frame(now++, Input{Triangle}, pixels);
    }
    dashboard.frame(now++, Input{Start}, pixels);
    capture("docs/vita-settings.png", Triangle);
    dashboard.shutdown();
}
