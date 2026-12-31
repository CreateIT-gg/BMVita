#include "dashboard.h"
#include "console.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <cstdlib>
#include <string>
#include <unistd.h>

using namespace bm;
static Dashboard dashboard;
static uint32_t pixels[W * H], now = 0;

// Stands in for the console, recording each request to leave for Vita Settings.
static int settingsOpened = 0;
static bool settingsAvailable = true;
static const char* settingsFile = nullptr;
static bool savedFirst = false;
bool bm::console::openVitaSettings() {
    ++settingsOpened;
    Settings stored;
    savedFirst = settingsFile && stored.load(settingsFile) && !stored.autoStart;
    return settingsAvailable;
}

static void step(uint32_t keys = 0, int x = -1, int y = -1, float throttle = -1.f) {
    bool running = dashboard.frame(now, Input{keys, x, y, throttle}, pixels);
    now += 200;
    assert(running);
    auto& s = dashboard.settings();
    assert(s.layout >= 0 && s.layout < 3 && s.theme >= 0 && s.theme < 5);
    std::set<int> seen;
    for (auto g : s.slots)
        assert(g >= 0 && g < COUNT && seen.insert(g).second);
}
// Triangle in Garage asks first. Only Cross or its button leaves the app.
static void vitaSettings() {
    char folder[] = "/tmp/bmvita-leave-XXXXXX";
    assert(mkdtemp(folder));
    const auto path = std::string(folder) + "/settings.ini";
    settingsFile = path.c_str();
    settingsOpened = 0;
    static Dashboard app;
    assert(app.init(path.c_str(), Launch::Simulator));
    uint32_t at = 0;
    auto press = [&](uint32_t key, int x = -1, int y = -1) {
        assert(app.frame(at += 100, Input{key, x, y}, pixels));
    };
    const auto& conf = app.settings();
    auto onDashboard = [&] { // Triangle changes the theme only there.
        const int theme = conf.theme;
        press(Triangle);
        return conf.theme != theme;
    };
    press(0);
    assert(onDashboard() && settingsOpened == 0);
    press(Start);
    press(0, 250, 372); // On launch, an unsaved change
    assert(!conf.autoStart);

    // The opening press never confirms, even with Cross pressed alongside it.
    press(Triangle | Cross);
    press(0);
    assert(settingsOpened == 0);
    // Other buttons and touches outside both buttons do nothing.
    const int theme = conf.theme;
    for (uint32_t key : {Triangle, Square, Start, Select, L, R, Up, Down, Left, Right})
        press(key);
    press(0, 480, 200);
    press(0, 480, 350); // between the buttons
    press(0, 40, 350);
    press(0, 860, 30);
    assert(settingsOpened == 0 && conf.theme == theme && app.isDemo());
    // Circle, alone or with Cross, returns to Garage without leaving.
    press(Circle | Cross);
    assert(settingsOpened == 0);
    press(Triangle);
    press(Circle);
    press(Cross); // the On launch row again, not the pop-up
    assert(settingsOpened == 0 && conf.autoStart);
    // Cancel button.
    press(Triangle);
    press(0, 610, 350);
    assert(settingsOpened == 0);
    press(Circle);
    assert(onDashboard());

    // Cross asks the console once, after saving, and leaves Garage waiting.
    press(Start);
    Settings before;
    assert(before.load(path.c_str()) && before.autoStart);
    press(0, 250, 372); // off now, but not yet on disk
    assert(!conf.autoStart);
    press(Triangle);
    press(Cross);
    assert(settingsOpened == 1 && savedFirst);
    press(0);
    assert(settingsOpened == 1);
    press(Triangle);
    press(0, 350, 350); // its button
    assert(settingsOpened == 2);
    // A refusal keeps the app open, in Garage.
    settingsAvailable = false;
    press(Triangle);
    press(Cross);
    assert(settingsOpened == 3);
    settingsAvailable = true;
    press(Circle);
    assert(onDashboard() && settingsOpened == 3);
    app.shutdown();
    settingsFile = nullptr;
    unlink((path + ".bak").c_str());
    assert(unlink(path.c_str()) == 0 && rmdir(folder) == 0);
}

static void launchPreference() {
    char folder[] = "/tmp/bmvita-launch-XXXXXX";
    assert(mkdtemp(folder));
    const auto path = std::string(folder) + "/settings.ini";
    static Dashboard live, simulator;
    assert(live.init(path.c_str()));
    assert(live.frame(0, Input{}, pixels));
    assert(!live.isDemo() && live.settings().autoStart);
    assert(!live.reading(BOOST).valid);
    assert(live.frame(1, Input{Start}, pixels));
    // The On launch touch row affects the next launch only.
    assert(live.frame(2, Input{0, 250, 372}, pixels));
    assert(!live.settings().autoStart && !live.isDemo());
    // Circle leaves Garage, saves the change and keeps the app and its
    // session running. On the dashboard it cycles the theme again.
    const int theme = live.settings().theme;
    assert(live.frame(3, Input{Circle}, pixels));
    Settings stored;
    assert(stored.load(path.c_str()) && !stored.autoStart);
    assert(!live.isDemo() && live.settings().theme == theme);
    assert(live.frame(4, Input{Triangle}, pixels));
    assert(live.settings().theme == (theme + 1) % 5);
    assert(live.frame(5, Input{Triangle | Start}, pixels)); // Garage
    assert(live.frame(6, Input{Circle}, pixels));
    assert(live.settings().theme == (theme + 1) % 5);
    live.shutdown();

    assert(simulator.init(path.c_str()));
    assert(simulator.frame(0, Input{}, pixels));
    assert(simulator.isDemo() && simulator.reading(BOOST).valid);
    assert(simulator.frame(1, Input{Start}, pixels));
    for (int i = 0; i < 3; ++i)
        assert(simulator.frame(2 + i, Input{Up}, pixels));
    assert(simulator.frame(5, Input{Cross}, pixels));
    assert(simulator.settings().autoStart && simulator.isDemo());
    simulator.shutdown();
    Settings saved;
    assert(saved.load(path.c_str()) && saved.autoStart);
    assert(unlink((path + ".bak").c_str()) == 0);
    assert(unlink(path.c_str()) == 0 && rmdir(folder) == 0);
}

static void modelDashboards() {
    char folder[] = "/tmp/bmvita-garage-XXXXXX";
    assert(mkdtemp(folder));
    const auto path = std::string(folder) + "/settings.ini";
    static Dashboard app;
    assert(app.init(path.c_str(), Launch::Simulator));
    auto input = [&](uint32_t key = 0, int x = -1, int y = -1, float pedal = 0.f) {
        now += 100;
        assert(app.frame(now, Input{key, x, y, pedal}, pixels));
    };
    const auto& conf = app.settings();
    // Full throttle should light the edges even without a tach on screen.
    assert(app.redline() == 6500 && conf.shift == 2 && !conf.rpmLimit);
    input(0, -1, -1, 1.f);
    assert(pixels[0] != rgb(0));
    input();
    assert(pixels[0] == rgb(0));
    // Every grid cell can be selected, including the shorter last row.
    for (int i = 0; i < COUNT; ++i) {
        input(Square);
        input(0, 100 + (i % 6) * 152, 145 + (i / 6) * 131);
        assert(conf.layout == 0 && conf.slots[0] == i);
    }
    // The shift shortcut is separate from the 17 assignable gauges.
    input(Square);
    input(0, 860, 419);
    input(Left);
    input(Circle);
    assert(app.redline() == 6500 && conf.layout == 1);
    input(0, 860, 419);
    input(Right);
    input(Start);
    assert(app.redline() == 6550 && conf.layout == 1);
    // Restore is a row of its own, reached and applied with the D-pad and Cross.
    input(0, 860, 419);
    input(Down);
    input(Down);
    input(Cross);
    assert(conf.rpmLimit == 6550); // still an edit until saved
    input(Cross);
    assert(app.redline() == 6500 && !conf.rpmLimit && conf.layout == 1);
    input(Circle);
    input(Cross);
    input(0, 702, 295);
    assert(conf.slots[0] == RPM);
    input(Triangle);
    input(Start);
    input(0, 812, 375);
    input(Right);
    input(R);
    input(Down);
    input(Left);
    input(Start);
    assert(app.redline() == 7050 && conf.shift == 1 && conf.theme == 1);
    // A cancelled list followed by a cancelled editor leaves the model alone.
    input(Square);
    input(Cross);
    input(Down);
    input(Circle);
    input(Circle);
    assert(app.redline() == 7050 && conf.slots[0] == RPM);
    input(0, 835, 192); // open vehicle
    input(0, 300, 259); // list of models
    input(0, 300, 383); // two forward to JCW
    input(0, 330, 419);
    assert(std::string(conf.vehicle) == "MINI-F54-John_Cooper_Works_ALL4");
    assert(!app.redline() && conf.theme == 0 && conf.slots[0] == BOOST);
    input(Circle);
    input(0, -1, -1, 1.f);
    assert(pixels[0] == rgb(0)); // unknown limit never guesses
    input(Start);
    input(R);
    input(Right);
    input(R);
    input(0, 450, 186);
    input(0, 65, 287);
    input(0, 246, 428);
    assert(conf.rpmLimit == 2550 && conf.shift == 0);
    input(Square);
    input(Down);
    input(Down);
    input(Left);
    input(Left);
    input(Start);
    assert(conf.rpmLimit == 7050 && conf.shift == 1 && conf.theme == 1 && conf.slots[0] == RPM);
    // Triangle no longer clears the value, and leaving discards a restore.
    input(R);
    input(Triangle);
    input(Start);
    assert(conf.rpmLimit == 7050);
    input(R);
    input(0, 300, 351);
    input(Circle);
    assert(conf.rpmLimit == 7050);
    // Cross on a mode moves to Save without touching the custom value.
    input(R);
    input(Down);
    input(Cross);
    input(Cross);
    assert(conf.rpmLimit == 7050);
    // Restore by touch, save, and confirm it survives a restart.
    input(R);
    input(0, 300, 351);
    input(0, 246, 428);
    assert(app.redline() == 6500 && conf.rpmLimit == 0);
    {
        static Dashboard restarted;
        assert(restarted.init(path.c_str(), Launch::Simulator));
        assert(std::string(restarted.settings().vehicle) == "MINI-F54-Cooper_S");
        assert(restarted.redline() == 6500 && !restarted.settings().rpmLimit);
        assert(restarted.settings().shift == 1);
    }
    input(Square);
    input(Up);
    input(Up);
    input(Right);
    input(Start);
    assert(conf.year == 2020 && conf.slots[0] == RPM && app.redline() == 0);
    input(Square);
    input(Right);
    input(Start);
    assert(std::string(app.car().make) == "BMW" && conf.slots[0] == BOOST);
    app.shutdown();
    Settings disk;
    assert(disk.load(path.c_str()) && std::string(disk.vehicle) == conf.vehicle);
    assert(disk.selectVehicle(path.c_str(), "MINI-F54-Cooper_S", 2019));
    assert(disk.slots[0] == RPM && disk.shift == 1 && disk.rpmLimit == 0);
    assert(unlink((path + ".bak").c_str()) == 0);
    assert(unlink(path.c_str()) == 0 && rmdir(folder) == 0);
}

int main() {
    assert(dashboard.init(nullptr, bm::Launch::Simulator));
    auto& s = dashboard.settings();
    step(0, -1, -1, 0.f);
    assert(dashboard.isDemo() && dashboard.reading(BOOST).value < 0);
    step(0, -1, -1, 1.f);
    assert(dashboard.reading(BOOST).value > 120);
    for (int i = 0; i < COUNT; i++)
        assert(dashboard.reading(Gauge(i)).valid);
    step(0, 50, 120);
    assert(s.slots[0] == OIL && s.slots[1] == BOOST);
    step(Cross);
    step(R);
    step(Down);
    step(Cross);
    assert(s.slots[1] == RAIL && s.slots[0] == OIL);
    step(Square);
    step(0, 556, 280);
    assert(s.layout == 0 && s.slots[0] == LONG_TRIM);
    step(R);
    assert(s.slots[0] == RPM);
    step(Square);
    step(0, 70, 140);
    assert(s.slots[0] == BOOST);
    step(Square);
    step(Right);
    step(0, 580, 35);
    assert(s.layout == 2 && s.slots[0] == OIL);
    step(L);
    assert(s.slots[0] == BOOST);
    step(Select);
    step(Start);
    step(Down);
    step(Left);
    assert(s.theme == 4);
    step(Down);
    step(Cross);
    assert(s.metric);
    step(Down);
    step(Right);
    assert(s.bars);
    step(Down);
    step(Down);
    step(Cross);
    step(Right);
    step(R);
    step(Circle);
    assert(!s.manual && s.ip[1] == 168);
    step(Cross);
    step(Right);
    step(R);
    step(Cross);
    assert(s.manual && s.ip[1] == 178);
    step(Circle);
    step(Circle);
    for (int i = 0; i < 5; i++) {
        step(Triangle);
        for (int j = 0; j < COUNT; j++)
            step(R);
        step(Square);
        step(Square);
        step(Square);
    }
    step(Start);
    // Data source shows what is in use. Left, Right, Cross and a tap each
    // switch it once and stay in Garage, so it can be switched straight back.
    for (uint32_t key : {Right, Left, Cross}) {
        step(key);
        assert(!dashboard.isDemo() && !dashboard.reading(BOOST).valid);
        step(key);
        assert(dashboard.isDemo() && dashboard.reading(BOOST).valid);
    }
    step(0, 250, 128);
    assert(!dashboard.isDemo());
    step(0, 250, 128);
    assert(dashboard.isDemo());
    // Holding a direction repeats it, but must not switch again.
    step(Right);
    for (int i = 0; i < 10; ++i) {
        assert(dashboard.frame(now, Input{Right, -1, -1, -1.f, Right}, pixels));
        now += 120;
        assert(!dashboard.isDemo());
    }
    // Still in Garage: Down reaches Theme.
    const int theme = s.theme;
    step(Down);
    step(Right);
    assert(s.theme == (theme + 1) % 5 && !dashboard.isDemo());
    step(Up);
    step(Circle);
    for (int i = 0; i < COUNT; i++)
        assert(!dashboard.reading(Gauge(i)).valid);
    now += 40000;
    step();
    assert(!dashboard.reading(BOOST).valid);
    step(Start);
    step(Cross);
    assert(dashboard.isDemo() && dashboard.reading(BOOST).valid);
    step(Circle);
    step(Start);
    step(Up);
    step(Cross);
    assert(!dashboard.frame(now, Input{Cross}, pixels));
    dashboard.shutdown();
    vitaSettings();
    launchPreference();
    modelDashboards();
    puts("Dashboard controls and demo isolation passed.");
}
