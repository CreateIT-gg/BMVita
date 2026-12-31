#pragma once

#include <stddef.h>
#include <stdint.h>

namespace bm {

enum Gauge : int {
    BOOST,
    OIL,
    COOLANT,
    INTAKE,
    VOLTAGE,
    LOAD,
    RAIL,
    LAMBDA,
    SHORT_TRIM,
    LONG_TRIM,
    COUNT
};

// Gauge units, in enum order: kPa relative to ambient, °C, °C, °C, V,
// %, bar gauge, lambda, % and %. Check valid before displaying value.
struct Reading {
    float value = 0;
    float low = 0;
    float high = 0;
    bool valid = false;
};

class Telemetry {
  public:
    void reset();
    void clearPeaks();
    void demo(uint32_t nowMs, float throttle);
    void tick(uint32_t nowMs);
    Reading get(Gauge g) const;

    // Call only when ready to send. 0xFF means idle. 0x00 queries supported PIDs.
    uint8_t nextPid(uint32_t nowMs, Gauge priority = BOOST);
    // Single-PID positive Mode 01 reply, excluding service and PID bytes.
    bool receive(uint8_t pid, const uint8_t* data, size_t len, uint32_t nowMs);
    // False only for a confirmed lack of support. Unknown PIDs are probed.
    bool supported(Gauge g) const;
    bool anySupported() const;

  private:
    struct Sample {
        Reading reading{};
        uint32_t updated = 0;
        bool hasPeaks = false;
    };
    struct Pressure {
        uint32_t updated = 0;
        uint8_t kPa = 0;
        bool seen = false;
    };
    struct Query {
        uint32_t sent = 0;
        uint8_t misses = 0;
        bool started = false;
    };

    void record(Gauge g, float value, uint32_t nowMs);
    void updateBoost(uint32_t nowMs);
    bool pidPossible(uint8_t pid) const;

    Sample samples_[COUNT]{};
    Pressure manifold_{}, barometer_{};
    uint32_t supported_[3]{};
    bool known_[3]{};
    Query queries_[15]{};
    uint32_t lastSend_ = 0;
    bool sentAny_ = false;
    bool simulating_ = false;
};

} // namespace bm
