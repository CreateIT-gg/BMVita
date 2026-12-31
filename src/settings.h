#pragma once

#include "telemetry.h"

namespace bm {

struct Settings {
    int theme = 0, layout = 0;
    bool metric = false, bars = false, manual = false;
    int ip[4] = {192, 168, 16, 1};
    Gauge slots[5] = {BOOST, OIL, COOLANT, INTAKE, VOLTAGE};
    bool autoStart = true;

    // Load a complete record or its last good backup. Failure changes nothing.
    // Version 1 settings inherit the default ENET startup preference.
    bool load(const char* path);
    bool save(const char* path) const;
};

} // namespace bm
