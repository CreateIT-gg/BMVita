#include "telemetry.h"

#include <cmath>

namespace bm {
namespace {

// SAE J1979 Mode 01. The first three requests are capability maps, then a
// bounded, single-PID poller gives faster channels more of the available time.
struct Pid {
    uint8_t id, bytes;
    Gauge gauge;
    uint16_t intervalMs;
};
constexpr Pid plan[] = {
    {0x00, 4, COUNT, 0},         {0x20, 4, COUNT, 0},        {0x40, 4, COUNT, 0},
    {0x0C, 2, RPM, 220},         {0x33, 1, BOOST, 5000},     {0x0B, 1, BOOST, 160},
    {0x05, 1, COOLANT, 1800},    {0x5C, 1, OIL, 2000},       {0x0F, 1, INTAKE, 1000},
    {0x42, 2, VOLTAGE, 1200},    {0x04, 1, LOAD, 350},       {0x23, 2, RAIL, 420},
    {0x24, 4, LAMBDA, 350},      {0x34, 4, LAMBDA, 350},     {0x06, 1, SHORT_TRIM, 750},
    {0x07, 1, LONG_TRIM, 2500},  {0x0D, 1, SPEED, 300},      {0x0E, 1, TIMING, 400},
    {0x11, 1, THROTTLE, 350},    {0x10, 2, MAF, 500},        {0x44, 2, TARGET_LAMBDA, 650},
    {0x3C, 2, CATALYST, 2000}};
constexpr size_t count = sizeof(plan) / sizeof(plan[0]);
constexpr uint32_t minIntervalMs = 34;
constexpr uint32_t baroLifetimeMs = 30000;
constexpr uint32_t lifetimeMs[] = {2000, 7000, 7000, 5000, 5000, 2500, 2500, 2500, 4000,
                                   8000, 1500, 2500, 2500, 2500, 2500, 4000, 7000};
static_assert(sizeof(lifetimeMs) / sizeof(lifetimeMs[0]) == COUNT, "one expiry per gauge");

constexpr size_t indexFor(uint8_t pid) {
    for (size_t i = 0; i < count; ++i)
        if (plan[i].id == pid) return i;
    return count;
}

bool inRange(Gauge g) {
    return g >= BOOST && g < COUNT;
}

} // namespace

void Telemetry::reset() {
    const bool priority = rpmPriority_;
    *this = Telemetry{};
    rpmPriority_ = priority;
}

bool Telemetry::freshRpm(uint32_t nowMs) const {
    return samples_[RPM].reading.valid && nowMs - samples_[RPM].updated < 350;
}

void Telemetry::clearPeaks() {
    for (auto& sample : samples_) {
        auto& r = sample.reading;
        sample.hasPeaks = r.valid;
        r.low = r.high = r.valid ? r.value : 0;
    }
}

Reading Telemetry::get(Gauge g) const {
    return inRange(g) ? samples_[g].reading : Reading{};
}

void Telemetry::record(Gauge g, float value, uint32_t nowMs) {
    auto& sample = samples_[g];
    auto& r = sample.reading;
    if (!sample.hasPeaks || value < r.low) r.low = value;
    if (!sample.hasPeaks || value > r.high) r.high = value;
    sample.hasPeaks = r.valid = true;
    r.value = value;
    sample.updated = nowMs;
}

void Telemetry::tick(uint32_t nowMs) {
    for (int i = 0; i < COUNT; ++i)
        if (nowMs - samples_[i].updated >= lifetimeMs[i]) samples_[i].reading.valid = false;

    if (nowMs - manifold_.updated >= lifetimeMs[BOOST]) manifold_.seen = false;
    if (nowMs - barometer_.updated >= baroLifetimeMs) {
        barometer_.seen = false;
        if (!simulating_) samples_[BOOST].reading.valid = false;
    }
}

// Bits are transmitted most-significant first. The low bit announces the
// next block. If the ECU ignores a map request, still try its data PIDs.
bool Telemetry::pidPossible(uint8_t pid) const {
    if (pid == 0) return true;
    const unsigned index = pid - 1;
    const unsigned block = index / 32;
    if (block >= 3) return false;
    for (unsigned i = 0; i < block; ++i)
        if (known_[i] && !(supported_[i] & 1u)) return false;
    return !known_[block] || (supported_[block] & (0x80000000u >> (index % 32))) != 0;
}

bool Telemetry::supported(Gauge g) const {
    if (!inRange(g)) return false;
    if (g == BOOST) return pidPossible(0x0B) && pidPossible(0x33);
    for (const auto& p : plan)
        if (p.gauge == g && pidPossible(p.id)) return true;
    return false;
}

bool Telemetry::anySupported() const {
    for (int i = 0; i < COUNT; ++i)
        if (supported(static_cast<Gauge>(i))) return true;
    return false;
}

uint8_t Telemetry::nextPid(uint32_t nowMs, Gauge priority) {
    static_assert(sizeof(queries_) / sizeof(queries_[0]) == count, "one query per PID");
    if (simulating_) reset();
    if (sentAny_ && nowMs - lastSend_ < minIntervalMs) return 0xFF;

    // Stick with the wideband format that answers. If both formats reach
    // maximum backoff, alternate them so each can recover.
    const auto& voltage = queries_[indexFor(0x24)];
    const auto& current = queries_[indexFor(0x34)];
    const bool tryCurrent =
        current.misses < voltage.misses || (voltage.misses && current.misses == voltage.misses &&
                                            nowMs - current.sent > nowMs - voltage.sent);
    const uint8_t oxygen = !pidPossible(0x24) || (pidPossible(0x34) && tryCurrent) ? 0x34 : 0x24;

    size_t choice = count;
    uint32_t oldest = 0;
    for (size_t i = 0; i < count; ++i) {
        const auto& p = plan[i];
        const auto& q = queries_[i];
        if (!pidPossible(p.id)) continue;
        if (p.gauge == COUNT) {
            // Never spin on a missing bitmap or an ECU reporting no support.
            if (q.started || known_[p.id / 32]) continue;
        } else if ((p.gauge == BOOST && !supported(BOOST)) ||
                   (p.gauge == LAMBDA && p.id != oxygen)) {
            continue;
        }

        if (!q.started) {
            choice = i;
            break;
        }
        const uint32_t age = nowMs - q.sent;
        // A responsive shift light needs regular samples even during the
        // initial sweep. Never preempt two slots in succession on a slow
        // link, and leave unanswered RPM requests on normal backoff.
        const bool shift = p.gauge == RPM && rpmPriority_;
        if (shift && !q.misses && age >= 100 && q.sent != lastSend_) {
            choice = i;
            break;
        }
        uint32_t interval = p.intervalMs;
        if (shift || (p.gauge == priority && p.id != 0x33)) interval = 100;
        // Unanswered PIDs back off to 2/4/8/16 seconds. Use the oldest
        // deadline so that a slow link cannot starve temperature updates.
        if (q.misses) interval = 1000u << q.misses;
        if (age >= interval && (choice == count || age - interval > oldest)) {
            choice = i;
            oldest = age - interval;
        }
    }
    if (choice == count) return 0xFF;
    auto& q = queries_[choice];
    sentAny_ = q.started = true;
    lastSend_ = q.sent = nowMs;
    if (q.misses < 4) ++q.misses;
    return plan[choice].id;
}

void Telemetry::updateBoost(uint32_t nowMs) {
    // MAP and ambient pressure are both absolute. Never assume sea level
    // or refresh an old manifold reading with the timestamp of a BARO reply.
    if (manifold_.seen && barometer_.seen && nowMs - manifold_.updated < lifetimeMs[BOOST] &&
        nowMs - barometer_.updated < baroLifetimeMs) {
        record(BOOST, static_cast<float>(manifold_.kPa - barometer_.kPa), manifold_.updated);
    } else {
        samples_[BOOST].reading.valid = false;
    }
}

bool Telemetry::receive(uint8_t pid, const uint8_t* data, size_t len, uint32_t nowMs) {
    if (simulating_) reset();
    const size_t i = indexFor(pid);
    if (!data || i == count || len < plan[i].bytes || !pidPossible(pid)) {
        if (pid == 0x0C) samples_[RPM].reading.valid = false;
        return false;
    }

    // A zero or implausibly high ambient reading would invent boost.
    if (pid == 0x33 && (data[0] == 0 || data[0] > 120)) {
        barometer_.seen = false;
        samples_[BOOST].reading.valid = false;
        return false;
    }

    queries_[i].misses = 0;
    const uint32_t a = data[0];
    const uint32_t word = len >= 2 ? (a << 8) | data[1] : 0;
    if (plan[i].gauge == COUNT) {
        const int block = pid / 32;
        known_[block] = true;
        supported_[block] = (word << 16) | (uint32_t(data[2]) << 8) | data[3];
        for (int g = 0; g < COUNT; ++g)
            if (!supported(static_cast<Gauge>(g))) samples_[g] = Sample{};
        if (!supported(BOOST)) manifold_.seen = barometer_.seen = false;
        return true;
    }

    float value;
    switch (pid) {
    case 0x0B:
    case 0x33:
        (pid == 0x0B ? manifold_ : barometer_) = Pressure{nowMs, data[0], true};
        updateBoost(nowMs);
        return true;
    case 0x05:
    case 0x5C:
    case 0x0F:
        value = a - 40.0f;
        break;
    case 0x42:
        value = word * 0.001f;
        break; // control module voltage
    case 0x04:
    case 0x11:
        value = a * (100.0f / 255.0f);
        break;
    case 0x0C:
        value = word * 0.25f;
        break;
    case 0x0D:
        value = static_cast<float>(a);
        break;
    case 0x0E:
        value = a * 0.5f - 64.0f;
        break; // timing advance relative to top dead center
    case 0x10:
        value = word * 0.01f;
        break;
    case 0x3C:
        value = word * 0.1f - 40.0f;
        break; // bank 1, sensor 1
    case 0x23:
        value = word * 0.1f;
        break; // 10 kPa per count -> bar gauge
    case 0x24:
    case 0x34:
    case 0x44:
        value = word / 32768.0f;
        break; // first word of measured or commanded equivalence ratio
    case 0x06:
    case 0x07:
        value = (a - 128.0f) * (100.0f / 128.0f);
        break;
    default:
        return false;
    }
    record(plan[i].gauge, value, nowMs);
    return true;
}

void Telemetry::demo(uint32_t nowMs, float throttle, float rpmLimit) {
    if (!simulating_) {
        reset();
        simulating_ = true;
    }
    const float t = nowMs * 0.001f;
    const float pedal = !(throttle > 0) ? 0 : (throttle > 1 ? 1 : throttle);
    const float load = pedal * pedal * (3.0f - 2.0f * pedal);
    const float pulse = std::sin(t * 2.2f);
    const float heat = std::sin(t * 0.31f);
    // The automatic pedal sweep crosses the selected shift point. Holding
    // full throttle keeps the light above threshold for visual testing.
    const float limit = rpmLimit >= 1000 && rpmLimit <= 15000 ? rpmLimit : 6500.f;
    const float rpm = 800 + (limit - 800) * load * (1.08f + 0.025f * pulse);
    const float target = 1.0f - 0.14f * load;
    record(BOOST, -44 + 178 * load + 3 * pulse, nowMs);
    record(OIL, 102 + 5 * heat + 4 * load, nowMs);
    record(COOLANT, 96 + 4 * heat + 4 * load, nowMs);
    record(INTAKE, 31 + 16 * load + 6 * heat, nowMs);
    record(VOLTAGE, 14.2f - 0.22f * load + 0.16f * pulse, nowMs);
    record(LOAD, 14 + 84 * load, nowMs);
    record(RAIL, 49 + 138 * load + 3 * pulse, nowMs);
    record(LAMBDA, target + 0.018f * pulse, nowMs);
    record(SHORT_TRIM, 3.3f * pulse - 1.6f * heat, nowMs);
    record(LONG_TRIM, 2.6f + 1.3f * heat, nowMs);
    record(RPM, rpm, nowMs);
    record(SPEED, std::fmin(255.f, (rpm - 800) * 0.019f), nowMs);
    record(TIMING, 27 - 16 * load + 2 * pulse, nowMs);
    record(THROTTLE, 100 * pedal, nowMs);
    record(MAF, rpm / 60 * (0.2f + 1.78f * load), nowMs);
    record(TARGET_LAMBDA, target, nowMs);
    record(CATALYST, 640 + 40 * heat + 120 * load, nowMs);
}

} // namespace bm
