#pragma once

#include "telemetry.h"

namespace bm {

struct Settings {
    int theme = 0, layout = 0;
    bool metric = false, bars = false, manual = false;
    int ip[4] = {192, 168, 16, 1};
    Gauge slots[5] = {BOOST, OIL, COOLANT, INTAKE, VOLTAGE};
    bool autoStart = true;
    char vehicle[64] = "MINI-F54-Cooper_S";
    int year = 2019;
    int rpmLimit = 0; // Zero uses the model's reference RPM when available.
    int shift = 2;    // 0 off, 1 glow, 2 pulse.

    // Load a complete record or its last good backup. Failure changes nothing.
    // Versions 1 and 2 migrate to the default MINI on the next save.
    bool load(const char* path);
    bool save(const char* path) const;
    // Model years share one dashboard. A null path allows a disk-free preview.
    bool selectVehicle(const char* path, const char* key, int selectedYear);
};

} // namespace bm
