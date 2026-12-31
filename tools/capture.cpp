#include "dashboard.h"
#include <png.h>
#include <cstdio>
#include <cstdlib>

using namespace bm;
static Dashboard dashboard;
static uint32_t pixels[W * H], now = 0;
static void capture(const char* path, uint32_t keys = 0) {
    if (!dashboard.frame(now++, Input{keys}, pixels)) std::exit(1);
    // Let the screen transition finish before saving a still.
    for (const auto end = now + 600; now < end; now += 33)
        dashboard.frame(now, Input{}, pixels);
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
int main() {
    if (!dashboard.init(nullptr, bm::Launch::Simulator)) return 1;
    for (; now < 35200; now += 200)
        dashboard.frame(now, Input{}, pixels);
    capture("docs/drive.png");
    capture("docs/garage.png", Start);
    dashboard.frame(now++, Input{Circle}, pixels);
    capture("docs/grid.png", Square | Triangle);
    capture("docs/trace.png", Square | Triangle);
    dashboard.shutdown();
}
