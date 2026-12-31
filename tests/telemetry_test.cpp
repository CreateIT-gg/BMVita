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
    for (int i = 0; i < COUNT; ++i) {
        const auto gauge = static_cast<Gauge>(i);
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
    put(t, 0x0C, {0x65, 0x91}, 32);
    put(t, 0x0D, {108}, 33);
    put(t, 0x0E, {112}, 34);
    put(t, 0x11, {153}, 35);
    put(t, 0x10, {0x30, 0x39}, 36);
    put(t, 0x44, {0x90, 0}, 37);
    put(t, 0x3C, {0x1C, 0x26}, 38);
    const float expected[] = {126,   98,       87,  -15, 14, 80,      123.4f, 1, -25,
                              12.5f, 6500.25f, 108, -8,  60, 123.45f, 1.125f, 680.6f};
    static_assert(sizeof(expected) / sizeof(float) == COUNT, "all gauges covered");
    for (int i = 0; i < COUNT; ++i) {
        const auto r = t.get(static_cast<Gauge>(i));
        CHECK(r.valid && near(r.value, expected[i]));
        CHECK(r.high == r.value && r.low == r.value);
    }
    put(t, 0x34, {0x60, 0, 0xFE, 0x80}, 39);
    CHECK(near(t.get(LAMBDA).value, 0.75f) && t.get(LAMBDA).high == 1);
    t.clearPeaks();
    CHECK(near(t.get(LAMBDA).high, 0.75f));
    put(t, 0x07, {128}, 40);
    CHECK(t.get(LONG_TRIM).value == 0);
    put(t, 0x04, {255}, 41);
    CHECK(near(t.get(LOAD).value, 100));
    put(t, 0x0E, {0}, 42);
    put(t, 0x0E, {255}, 43);
    CHECK(t.get(TIMING).low == -64 && t.get(TIMING).high == 63.5f);
    put(t, 0x3C, {0, 0}, 44);
    CHECK(t.get(CATALYST).value == -40);
    put(t, 0x44, {0x80, 0}, 45);
    CHECK(t.get(TARGET_LAMBDA).value == 1 && t.get(LAMBDA).value == 0.75f);
    const uint8_t bad[4] = {0, 0, 0, 0};
    CHECK(!t.receive(0x0B, nullptr, 1, 70));
    CHECK(!t.receive(0x0F, bad, 0, 70));
    CHECK(!t.receive(0x42, bad, 1, 70));
    CHECK(!t.receive(0x34, bad, 3, 70));
    CHECK(!t.receive(0x00, bad, 3, 70));
    CHECK(!t.receive(0xFF, bad, sizeof(bad), 70));
    CHECK(!t.receive(0x59, bad, sizeof(bad), 70)); // absolute is not gauge pressure
    for (uint8_t pid : {0x0C, 0x10, 0x44, 0x3C})
        CHECK(!t.receive(pid, bad, 1, 70));
    for (uint8_t pid : {0x0D, 0x0E, 0x11})
        CHECK(!t.receive(pid, bad, 0, 70));
    CHECK(t.get(BOOST).value == 126 && near(t.get(VOLTAGE).value, 14));
    t.tick(10000);
    for (int i = 0; i < COUNT; ++i)
        CHECK(!t.get(Gauge(i)).valid);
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
    for (auto g : {RPM, SPEED, TIMING, THROTTLE, MAF, TARGET_LAMBDA, CATALYST})
        CHECK(!t.supported(g));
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

void shiftLight() {
    Telemetry t;
    CHECK(!t.freshRpm(0));
    const uint32_t start = UINT32_MAX - 100;
    put(t, 0x0C, {0x65, 0x90}, start);
    CHECK(t.get(RPM).value == 6500 && t.freshRpm(start + 349));
    CHECK(!t.freshRpm(start + 350));
    t.tick(start + 350);
    CHECK(t.get(RPM).valid);
    t.tick(start + 1500);
    CHECK(!t.get(RPM).valid);
    put(t, 0x0C, {0, 0}, 2000);
    CHECK(t.freshRpm(2000) && t.get(RPM).value == 0);
    CHECK(!t.receive(0x0C, nullptr, 2, 2001));
    CHECK(!t.freshRpm(2001));
    put(t, 0x0C, {0x65, 0x90}, 2010);
    bitMap(t, 0, {0x0D});
    CHECK(!t.freshRpm(2010) && !t.supported(RPM));

    t.prioritizeRpm(true);
    t.reset();
    bitMap(t, 0, {0x0C});
    CHECK(t.nextPid(0) == 0x0C);
    put(t, 0x0C, {0x65, 0x90}, 10);
    CHECK(t.nextPid(99) == 0xFF && t.nextPid(100) == 0x0C);
    CHECK(t.nextPid(2099) == 0xFF && t.nextPid(2100) == 0x0C); // no reply, back off
    put(t, 0x0C, {0x65, 0x90}, 2110);
    t.prioritizeRpm(false);
    CHECK(t.nextPid(2200) == 0xFF);
    CHECK(t.nextPid(2320) == 0x0C);
}

void priorityScheduling() {
    // Vary adapter throughput. Even a 150 ms link should have room for a
    // different PID between RPM updates rather than starving other sensors.
    for (uint32_t interval : {34u, 40u, 100u, 150u}) {
        Telemetry t;
        t.prioritizeRpm(true);
        t.demo(0, 1);
        CHECK(t.nextPid(0) == 0 && !t.freshRpm(0));
        bitMap(t, 0, {4, 5, 6, 7, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x20});
        bitMap(t, 0x20, {0x23, 0x33, 0x34, 0x3C, 0x40});
        bitMap(t, 0x40, {0x42, 0x44, 0x5C});
        uint32_t previous = 0;
        int sent[256]{};
        for (uint32_t ms = interval; ms < 30000; ms += interval) {
            const auto pid = t.nextPid(ms, RAIL);
            if (pid == 0xFF) continue;
            ++sent[pid];
            const uint8_t bytes[] = {100, 0, 0, 0};
            CHECK(t.receive(pid, bytes, sizeof(bytes), ms));
            if (pid == 0x0C) {
                if (previous) {
                    CHECK(ms - previous >= 100);
                    CHECK(ms - previous <= (interval <= 40 ? 120 : 2 * interval));
                }
                previous = ms;
            }
            CHECK(t.freshRpm(ms));
            if (interval <= 40 && ms >= 1600) {
                t.tick(ms);
                for (int i = 0; i < COUNT; ++i)
                    CHECK(t.get(Gauge(i)).valid);
            }
        }
        for (uint8_t pid : {4, 5, 6, 7, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x23, 0x33,
                            0x34, 0x3C, 0x42, 0x44, 0x5C})
            CHECK(sent[pid] >= 2);
    }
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
    CHECK(t.get(RPM).value == 800 && t.get(THROTTLE).value == 0);
    t.demo(600, 2.0f);
    CHECK(idle < 0 && t.get(BOOST).value > 100 && t.get(BOOST).low == idle);
    CHECK(t.freshRpm(600) && t.get(RPM).value >= 6500 && t.get(THROTTLE).value == 100);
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
    for (float limit : {3000.f, 6500.f, 8500.f}) {
        bool crossed = false;
        for (uint32_t ms = 0; ms <= 4000; ms += 40) {
            const float seconds = ms * 0.001f;
            const float pedal =
                0.52f + 0.33f * std::sin(seconds * 0.92f) + 0.11f * std::sin(seconds * 2.4f);
            t.demo(ms, pedal, limit);
            crossed |= t.get(RPM).value >= limit;
        }
        CHECK(crossed && t.get(RPM).value < limit);
        t.demo(5000, 1, limit);
        CHECK(t.get(RPM).value >= limit);
    }
}

} // namespace

int main() {
    decode();
    freshness();
    capabilities();
    shiftLight();
    priorityScheduling();
    scheduler();
    simulator();
    std::puts("Telemetry: decoding, freshness, support maps, scheduling and simulation passed");
}
