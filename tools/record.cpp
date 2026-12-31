// Record demo clips from the app's own renderer. Scripted button presses go
// through the same input path as the console. Raw 960x544 RGBA frames at
// 30 fps go to stdout for a video encoder. Run from the repository root.
#include "dashboard.h"
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace bm;
static Dashboard dashboard;
static uint32_t pixels[W * H], frames = 0;
static bool recording = false;

static void frame(uint32_t keys, float throttle) {
    // Exact 30 fps timing without accumulating rounding error.
    dashboard.frame(uint32_t(uint64_t(frames++) * 1000 / 30), Input{keys, -1, -1, throttle},
                    pixels);
    if (recording) fwrite(pixels, sizeof pixels, 1, stdout);
}
static void hold(float seconds, float throttle = -1.f) {
    for (int i = 0; i < int(seconds * 30); ++i)
        frame(0, throttle);
}
static void press(uint32_t key, float seconds, float throttle = -1.f) {
    frame(key, throttle);
    hold(seconds, throttle);
}
static void sweep(float from, float to, float seconds) {
    const int n = int(seconds * 30);
    for (int i = 0; i < n; ++i)
        frame(0, from + (to - from) * (0.5f - 0.5f * cosf(3.1415927f * i / n)));
}

// Ease off from the simulator's automatic throttle cycle down to idle.
static void settle() {
    const float t = frames / 30.f;
    sweep(0.52f + 0.33f * sinf(t * 0.5f) + 0.11f * sinf(t * 1.3f), 0, 1.5f);
}

static void drive() {
    hold(4);
    press(R, 2);
    press(L, 2);
}
static void views() {
    hold(1.5f);
    press(Square, 1);
    for (int i = 0; i < 3; ++i)
        press(Right, 0.5f);
    press(Down, 0.8f);
    press(Up, 0.5f);
    for (int i = 0; i < 3; ++i)
        press(Left, 0.4f);
    press(Square, 3);
    press(Square, 1);
}
static void themes() {
    for (int i = 0; i < 5; ++i) {
        hold(1.4f);
        press(Triangle, 0);
    }
}
static void arrange() {
    hold(1);
    press(Cross, 1);
    press(R, 0.8f);
    for (int i = 0; i < 3; ++i)
        press(Right, 0.4f);
    press(Down, 0.8f);
    press(Cross, 2);
}
static void garage() {
    hold(0.7f);
    press(Start, 1);
    press(Down, 0.3f);
    press(Down, 0.8f);
    press(Square, 1);
    for (int i = 0; i < 5; ++i)
        press(R, 0.7f);
    press(Down, 0.4f);
    press(Cross, 0.8f);
    press(Down, 0.5f);
    press(Down, 0.8f);
    press(Circle, 0.5f);
    press(Circle, 0.7f);
    press(Circle, 0.5f);
}
static void shift() {
    hold(0.5f, 0);
    sweep(0, 0.66f, 1.6f);
    sweep(0.66f, 0.82f, 5.5f); // climb slowly from yellow to red
    sweep(0.82f, 1, 0.5f);
    hold(2.2f, 1);
    sweep(1, 0, 1.8f);
    hold(0.4f, 0);
}

int main(int argc, char** argv) {
    const char* scene = argc > 1 ? argv[1] : "tour";
    if (!dashboard.init(nullptr, Launch::Simulator)) return 1;
    hold(35); // fill the 30-second trace
    const auto is = [&](const char* name) { return !strcmp(scene, name); };
    const bool tour = is("tour");
    // Bring the tachometer to the center before the shift light scene.
    const auto tach = [] {
        while (dashboard.settings().slots[0] != RPM)
            press(L, 0.13f);
    };
    if (is("shift")) {
        tach();
        settle();
        hold(12, 0);
    }
    recording = true;
    if (tour || is("drive")) drive();
    if (tour || is("views")) views();
    if (tour || is("arrange")) arrange();
    if (tour || is("themes")) themes();
    if (tour || is("garage")) garage();
    if (tour) {
        tach();
        settle();
    }
    if (tour || is("shift")) shift();
    if (tour) hold(1);
    dashboard.shutdown();
}
