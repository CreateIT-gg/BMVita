#include "telemetry.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>

using namespace bm;

#define CHECK(expr)                                                                                \
    do {                                                                                           \
        if (!(expr)) {                                                                             \
            std::fprintf(stderr, "telemetry_test:%d failed: %s\n", __LINE__, #expr);               \
            std::abort();                                                                          \
        }                                                                                          \
    } while (false)

namespace {

bool near(float a, float b) {
    return std::fabs(a - b) < 0.001f;
}

void put(Telemetry& t, uint8_t pid, std::initializer_list<uint8_t> data, uint32_t ms) {
    CHECK(t.receive(pid, data.begin(), data.size(), ms));
}

void bitMap(Telemetry& t, uint8_t base, std::initializer_list<int> pids) {
    uint8_t buf[4]{};
    for (int pid : pids) {
        const int index = pid - base - 1;
        CHECK(index >= 0 && index < 32);
        buf[index / 8] |= uint8_t(0x80 >> (index % 8));
    }
    CHECK(t.receive(base, buf, sizeof(buf), 0));
}

void decode() {
    Telemetry t;
    for (auto gauge :
         {BOOST, OIL, COOLANT, INTAKE, VOLTAGE, LOAD, RAIL, LAMBDA, SHORT_TRIM, LONG_TRIM}) {
        CHECK(t.supported(gauge));
        CHECK(!t.get(gauge).valid);
    }
    CHECK(!t.supported(COUNT) && !t.get(COUNT).valid);
    put(t, 0x33, {99}, 21);
    put(t, 0x0B, {225}, 22);
    put(t, 0x5C, {138}, 23);
    put(t, 0x05, {127}, 24);
    put(t, 0x0F, {25}, 25);
    put(t, 0x42, {0x36, 0xB0}, 26);
    put(t, 0x04, {204}, 27);
    put(t, 0x23, {0x04, 0xD2}, 28);
    put(t, 0x24, {0x80, 0, 0x41, 0x02}, 29);
    put(t, 0x06, {96}, 30);
    put(t, 0x07, {144}, 31);
    const float expected[] = {126, 98, 87, -15, 14, 80, 123.4f, 1, -25, 12.5f};
    static_assert(sizeof(expected) / sizeof(float) == COUNT, "all gauges covered");
    for (int i = 0; i < COUNT; ++i) {
        const auto r = t.get(static_cast<Gauge>(i));
        CHECK(r.valid && near(r.value, expected[i]));
        CHECK(r.high == r.value && r.low == r.value);
    }
    put(t, 0x34, {0x60, 0, 0xFE, 0x80}, 32);
    CHECK(near(t.get(LAMBDA).value, 0.75f) && t.get(LAMBDA).high == 1);
    t.clearPeaks();
    CHECK(near(t.get(LAMBDA).high, 0.75f));
    put(t, 0x07, {128}, 33);
    CHECK(t.get(LONG_TRIM).value == 0);
    put(t, 0x04, {255}, 34);
    CHECK(near(t.get(LOAD).value, 100));
    const uint8_t bad[4] = {0, 0, 0, 0};
    CHECK(!t.receive(0x0B, nullptr, 1, 70));
    CHECK(!t.receive(0x0F, bad, 0, 70));
    CHECK(!t.receive(0x42, bad, 1, 70));
    CHECK(!t.receive(0x34, bad, 3, 70));
    CHECK(!t.receive(0x00, bad, 3, 70));
    CHECK(!t.receive(0xFF, bad, sizeof(bad), 70));
    CHECK(!t.receive(0x59, bad, sizeof(bad), 70)); // absolute is not gauge pressure
    CHECK(t.get(BOOST).value == 126 && near(t.get(VOLTAGE).value, 14));
}

void freshness() {
    Telemetry t;
    put(t, 0x0B, {65}, 0);
    CHECK(!t.get(BOOST).valid);
    put(t, 0x33, {90}, 200);
    CHECK(t.get(BOOST).valid && t.get(BOOST).value == -25);
    put(t, 0x0B, {200}, 300);
    CHECK(t.get(BOOST).low == -25 && t.get(BOOST).high == 110);
    t.tick(2300);
    CHECK(!t.get(BOOST).valid);
    put(t, 0x33, {91}, 2500);
    CHECK(!t.get(BOOST).valid); // new BARO must not resuscitate old MAP
    put(t, 0x0B, {180}, 31800);
    CHECK(t.get(BOOST).valid);
    t.tick(32500);
    CHECK(!t.get(BOOST).valid); // old BARO must not fake a fresh boost reading
    t.clearPeaks();
    put(t, 0x0B, {150}, 32999);
    const uint8_t bad = 0;
    CHECK(!t.receive(0x33, &bad, 1, 33000));
    CHECK(!t.get(BOOST).valid);
    put(t, 0x33, {102}, 33001);
    CHECK(t.get(BOOST).high == 48 && t.get(BOOST).low == 48);
    t.reset();
    CHECK(!t.get(BOOST).valid);
    put(t, 0x0B, {220}, 0xFFFFFF00u);
    put(t, 0x33, {96}, 0xFFFFFF08u);
    t.tick(700);
    CHECK(t.get(BOOST).valid && t.get(BOOST).value == 124);
    t.tick(2200);
    CHECK(!t.get(BOOST).valid);
}

void capabilities() {
    Telemetry t;
    CHECK(t.nextPid(0) == 0x00);
    CHECK(t.nextPid(32) == 0xFF);
    bitMap(t, 0x00, {0x0B, 0x20});
    CHECK(t.nextPid(40) == 0x20);
    bitMap(t, 0x20, {0x34, 0x40});
    CHECK(t.nextPid(80) == 0x40);
    bitMap(t, 0x40, {0x5C});
    CHECK(!t.supported(BOOST)); // no ambient channel
    CHECK(t.supported(LAMBDA) && t.supported(OIL));
    CHECK(!t.supported(RAIL) && !t.supported(VOLTAGE));
    CHECK(t.nextPid(120) == 0x5C);
    CHECK(t.nextPid(160) == 0x34);
    CHECK(t.nextPid(300) == 0xFF);
    const uint8_t x = 130;
    CHECK(!t.receive(0x05, &x, 1, 301));
    t.reset();
    bitMap(t, 0, {});
    CHECK(!t.anySupported() && t.nextPid(0) == 0xFF);
    t.reset();
    bitMap(t, 0, {0x04});
    CHECK(t.nextPid(0) == 0x04);
    CHECK(t.nextPid(1999) == 0xFF);
    CHECK(t.nextPid(2000) == 0x04);
    CHECK(t.nextPid(5999) == 0xFF);
    CHECK(t.nextPid(6000) == 0x04);
    put(t, 0x04, {51}, 6010);
    CHECK(t.nextPid(6360) == 0x04); // successful reply restores usual rate

    // If both sensor 1 formats time out repeatedly, keep retrying both
    // at the reduced rate until one answers.
    t.reset();
    bitMap(t, 0, {0x20});
    bitMap(t, 0x20, {0x24, 0x34});
    for (uint32_t ms : {0u, 2000u, 6000u, 14000u, 30000u, 46000u}) {
        CHECK(t.nextPid(ms) == 0x24);
        CHECK(t.nextPid(ms + 100) == 0x34);
    }
    put(t, 0x34, {0x80, 0, 0, 0}, 46110);
    CHECK(t.nextPid(46450) == 0x34);
}

void scheduler() {
    for (auto priority : {BOOST, RAIL}) {
        Telemetry t;
        int sent[256]{};
        uint32_t prev = 0;
        for (uint32_t ms = 0; ms < 30000; ++ms) {
            uint8_t pid = t.nextPid(ms, priority);
            if (pid == 0xFF) continue;
            CHECK(ms == 0 || ms - prev >= 34);
            prev = ms;
            ++sent[pid];
            // Missing support maps and the first wideband query are intentional.
            if (pid == 0 || pid == 0x20 || pid == 0x40 || pid == 0x24) continue;
            const uint8_t bytes[] = {100, 0, 0, 0};
            CHECK(t.receive(pid, bytes, sizeof(bytes), ms));
        }
        CHECK(sent[0] == 1 && sent[0x20] == 1 && sent[0x40] == 1);
        CHECK(sent[0x24] == 1 && sent[0x34] > 1);
        CHECK(sent[0x33] >= 5);
        CHECK(priority == BOOST ? sent[0x0B] > sent[0x23] : sent[0x23] > sent[0x0B]);
        t.tick(30000);
        for (int i = 0; i < COUNT; ++i)
            CHECK(t.get(static_cast<Gauge>(i)).valid);
    }
}

void simulator() {
    Telemetry t;
    t.demo(0, -1.0f);
    const float idle = t.get(BOOST).value;
    t.demo(600, 2.0f);
    CHECK(idle < 0 && t.get(BOOST).value > 100 && t.get(BOOST).low == idle);
    for (int i = 0; i < COUNT; ++i) {
        auto r = t.get(static_cast<Gauge>(i));
        CHECK(r.valid && std::isfinite(r.value) && r.high >= r.value && r.low <= r.value);
    }
    CHECK(t.nextPid(700) == 0);
    for (int i = 0; i < COUNT; ++i)
        CHECK(!t.get(static_cast<Gauge>(i)).valid);
    t.demo(800, 0.7f);
    put(t, 0x05, {80}, 900);
    CHECK(!t.get(OIL).valid);
    CHECK(t.get(COOLANT).value == 40 && t.get(COOLANT).high == 40);
}

} // namespace

int main() {
    decode();
    freshness();
    capabilities();
    scheduler();
    simulator();
    std::puts("Telemetry: decoding, freshness, support maps, scheduling and simulation passed");
}
