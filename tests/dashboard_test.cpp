#include "dashboard.h"
#include <cassert>
#include <cstdio>
#include <set>
#include <cstdlib>
#include <string>
#include <unistd.h>

using namespace bm;
static Dashboard dashboard;
static uint32_t pixels[W * H], now = 0;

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
    assert(live.frame(3, Input{Circle}, pixels));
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
    assert(s.slots[1] == LOAD && s.slots[0] == OIL);
    step(Square);
    step(0, 900, 420);
    assert(s.layout == 0 && s.slots[0] == LONG_TRIM);
    step(R);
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
    step(Cross);
    assert(!dashboard.isDemo());
    for (int i = 0; i < COUNT; i++)
        assert(!dashboard.reading(Gauge(i)).valid);
    now += 40000;
    step();
    assert(!dashboard.reading(BOOST).valid);
    step(Start);
    step(Cross);
    assert(dashboard.isDemo() && dashboard.reading(BOOST).valid);
    step(Start);
    step(Up);
    step(Cross);
    assert(!dashboard.frame(now, Input{Cross}, pixels));
    dashboard.shutdown();
    launchPreference();
    puts("Dashboard controls and demo isolation passed.");
}
