#pragma once
#include "paint.h"
#include "settings.h"
#include "transport.h"
#include "vehicle.h"
#include "shift.h"
#include <cmath>

namespace bm {
enum Key : uint32_t {
    Left = 1,
    Right = 2,
    Up = 4,
    Down = 8,
    Cross = 16,
    Circle = 32,
    Square = 64,
    Triangle = 128,
    L = 256,
    R = 512,
    Start = 1024,
    Select = 2048
};
struct Input {
    uint32_t pressed = 0;
    int x = -1, y = -1;
    float throttle = -1.f;
    uint32_t repeated = 0; // directions in pressed that come from holding
};

struct Series {
    static constexpr int N = 150; // 30 seconds at 5 Hz
    float values[N]{};
    int head = 0;
    void clear();
    void push(float v);
    float at(int i) const { return values[(head + i) % N]; }
};

enum class Launch { Saved, Simulator };

class Dashboard {
  public:
    bool init(const char* settingsPath = nullptr, Launch mode = Launch::Saved);
    bool frame(uint32_t nowMs, const Input& input, uint32_t* rgba);
    void shutdown();
    const Settings& settings() const { return cfg; }
    bool isDemo() const { return demo; }
    Reading reading(Gauge g) const { return data.get(g); }

    const Vehicle& car() const { return vehicle(current); }
    int redline() const { return cfg.rpmLimit ? cfg.rpmLimit : car().referenceRpm(cfg.year); }

  private:
    enum Screen { Run, Arrange, Setup, Address, Exit, EditCar, List, Shift, Leave };
    int current = 0;
    Selection pick{}, prior{};
    int field = 0, editLimit = 0, editMode = 0, shiftRow = 0, previewIndex = -1;
    ShiftLight light;
    void loadArt(int index);
    void openCar();
    void openShift();
    void selectCar();
    void carInput(Input in);
    void shiftInput(Input in);
    void carView();
    void shiftView();
    void carArt();
    void carCard(const Vehicle& v, int year);
    static constexpr int gridColumns = 6, gridRows = 3, gridWidth = 152;
    static constexpr int gridLeft = 24;
    static constexpr int fieldStart = 111, fieldStep = 61;
    Settings cfg;
    Transport transport;
    Telemetry data;
    Series series[COUNT];
    Paint p;
    Screen screen = Run, shiftOrigin = Setup;
    uint32_t now = 0, lastSample = 0, changedAt = 0, toastAt = 0, networkAt = 0;
    bool dirty = false, demo = true, sampled = false;
    int cursor = 0, slot = 0, row = 0, octet = 0;
    int draft[4]{};
    const char* path = nullptr;
    const char* message = nullptr;
    // Cached static dial face. No per-pixel trigonometry in the render loop.
    int cachedTheme = -1, cachedDial = -1;
    alignas(64) Color dial[400 * 400]{};
    // Presentation only. Numbers, peaks and input never read these values.
    struct Motion {
        uint32_t last = 0, viewAt = 0;
        int view = -1;
        bool metric = false, fading = false;
        float needle = NAN, level[COUNT], low[COUNT], high[COUNT];
        float tab = NAN, row = NAN, x = NAN, y = NAN;
        float quick = 1, smooth = 1; // easing factors for this frame
    } motion;
    void animate();
    Color art[320 * 172]{};
    bool artLoaded = false;
    static constexpr int garageTop = 107, garageStep = 41, garageRows = 9;
    // Vita Settings pop-up: two buttons on one line.
    static constexpr int leaveTop = 322, leaveHeight = 56, leaveWidth = 236;
    static constexpr int leaveOpen = 232, leaveCancel = 492;
    // One small local report per ENET session, no packet data.
    const char* lastStatus = nullptr;
    uint32_t sessionStart = 0;
    unsigned seen = 0, reportLines = 0, loggedJoins = 0;
    bool automaticSession = false;
    void report();
    void changed();
    void save();
    void assign(int which, Gauge g);
    void setLayout(int n);
    void switchSource(bool automatic = false);
    void resetPeaks();
    void leaveInput(Input in);
    void toast(const char* text);
    bool input(Input in);
    void draw();
    void header();
    void footer();
    void drive();
    void face(Gauge g);
    void grid();
    void trace();
    void garage();
    void graph(Gauge g, int x, int y, int w, int h, Color c, bool large);
    int fit(Gauge g, int size, int tracking, int limit);
    void icon(Gauge g, int x, int y, Color c);
};
} // namespace bm
