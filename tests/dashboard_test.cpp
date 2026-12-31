#include "dashboard.h"
#include <cassert>
#include <cstdio>
#include <set>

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
int main() {
    assert(dashboard.init());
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
    puts("Dashboard controls and demo isolation passed.");
}
