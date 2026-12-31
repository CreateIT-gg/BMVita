#include "dashboard.h"
#include "console.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace bm {
namespace {
int cycle(int n, int count) {
    return (n + count) % count;
}
} // namespace
void Series::clear() {
    std::fill(values, values + N, NAN);
    head = 0;
}
void Series::push(float v) {
    values[head] = v;
    head = (head + 1) % N;
}
bool Dashboard::init(const char* settingsPath, Launch mode) {
#ifdef __vita__
    if (!settingsPath) settingsPath = "ux0:data/BMVita/settings.ini";
#endif
    path = settingsPath;
    if (path) cfg.load(path);
    cursor = cfg.slots[0];
    for (auto& s : series)
        s.clear();
    for (int i = 0; i < COUNT; i++)
        motion.level[i] = motion.low[i] = motion.high[i] = NAN;
    current = findVehicle(cfg.vehicle);
    if (current < 0) {
        current = defaultVehicle();
        if (current < 0) return false;
        car().key(cfg.vehicle);
        cfg.year = 2019;
        cfg.rpmLimit = 0;
    }
    cfg.year = std::clamp(cfg.year, car().first, car().last);
    loadArt(current);
    if (!p.init()) return false;
    // Arm before frame zero, so a live launch cannot display even one
    // simulator reading. The desktop preview opts into offline simulation.
    if (mode == Launch::Saved && cfg.autoStart) switchSource(true);
    return true;
}
void Dashboard::shutdown() {
    transport.shutdown();
    save();
    p.close();
}
void Dashboard::toast(const char* text) {
    message = text;
    toastAt = now;
}
void Dashboard::changed() {
    dirty = true;
    changedAt = now;
}
void Dashboard::save() {
    if (!dirty) return;
    if (path && !cfg.save(path)) toast("Could not save settings");
    dirty = false;
}
void Dashboard::assign(int which, Gauge g) {
    for (auto& other : cfg.slots)
        if (other == g) {
            other = cfg.slots[which];
            break;
        }
    cfg.slots[which] = g;
    changed();
}
void Dashboard::setLayout(int n) {
    // Moving from the grid to the trace follows its highlighted gauge.
    if (screen == Run && cfg.layout == 1 && n == 2) assign(0, Gauge(cursor));
    cfg.layout = cycle(n, 3);
    cursor = cfg.slots[0];
    screen = Run;
    changed();
}
void Dashboard::switchSource(bool automatic) {
    transport.stop();
    data.reset();
    for (auto& s : series)
        s.clear();
    sampled = false;
    message = nullptr;
    demo = !demo;
    automaticSession = automatic && !demo;
    if (!demo) {
        char addr[16]{};
        if (cfg.manual)
            snprintf(addr, sizeof addr, "%d.%d.%d.%d", cfg.ip[0], cfg.ip[1], cfg.ip[2], cfg.ip[3]);
        // A failed connection is still in ENET mode. Never substitute a simulation.
        sessionStart = now;
        seen = reportLines = loggedJoins = 0;
        lastStatus = nullptr;
        transport.start(addr, now, automaticSession);
        report();
    }
}
void Dashboard::report() {
#ifdef __vita__
    constexpr const char* names[COUNT] = {
        "boost", "oil", "coolant", "intake", "voltage",  "load", "rail",          "lambda",  "stft",
        "ltft",  "rpm", "speed",   "timing", "throttle", "maf",  "target_lambda", "catalyst"};
    unsigned available = seen;
    for (int i = 0; i < COUNT; i++)
        if (data.get(Gauge(i)).valid) available |= 1u << i;
    const char* status = transport.status();
    if (reportLines >= 64 || (lastStatus == status && available == seen)) return;
    lastStatus = status;
    seen = available;
    const char* log = "ux0:data/BMVita/enet.log";
    const char* previous = "ux0:data/BMVita/enet-previous.log";
    if (!reportLines) {
        if (FILE* prior = fopen(log, "rb")) {
            fclose(prior);
            std::remove(previous);
            if (std::rename(log, previous) != 0) {
                reportLines = 64;
                toast("Could not rotate ENET report");
                return;
            }
        }
    }
    FILE* f = fopen(log, reportLines ? "a" : "w");
    if (!f) {
        reportLines = 64;
        toast("Could not save ENET report");
        return;
    }
    if (!reportLines)
        fprintf(f, "BMVita 0.3.2  %s  %s discovery  | elapsed ms, state, gauges seen so far\n",
                automaticSession ? "startup" : "manual start", cfg.manual ? "manual" : "automatic");
    fprintf(f, "%lu  %s  |", static_cast<unsigned long>(now - sessionStart), status);
    for (int i = 0; i < COUNT; i++)
        if (seen & (1u << i)) fprintf(f, " %s", names[i]);
    if (loggedJoins != transport.joinRequests()) {
        loggedJoins = transport.joinRequests();
        fprintf(f, "  | join %u rc 0x%08x", loggedJoins,
                static_cast<unsigned>(transport.joinResult()));
    }
    fputc('\n', f);
    fclose(f);
    ++reportLines;
#endif
}
void Dashboard::resetPeaks() {
    data.clearPeaks();
    toast("Peaks reset");
}
void Dashboard::leaveInput(Input in) {
    const auto tapped = [&](int left) {
        return in.x >= left && in.x < left + leaveWidth && in.y >= leaveTop &&
               in.y < leaveTop + leaveHeight;
    };
    if ((in.pressed & Circle) || tapped(leaveCancel)) {
        screen = Setup;
        return;
    }
    if (!(in.pressed & Cross) && !tapped(leaveOpen)) return;
    // Garage is waiting if the driver declines the system's own prompt.
    screen = Setup;
    save();
    if (!console::openVitaSettings()) toast("Open Settings from LiveArea");
}
bool Dashboard::input(Input in) {
    uint32_t k = in.pressed;
    const int x = in.x, y = in.y;
    if (screen == EditCar || screen == List) {
        carInput(in);
        return true;
    }
    if (screen == Shift) {
        shiftInput(in);
        return true;
    }
    if (screen == Exit) {
        if (k & Cross) return false;
        if (k & (Start | Circle)) screen = Setup;
        return true;
    }
    if (screen == Leave) {
        leaveInput(in);
        return true;
    }
    if (screen == Address) {
        if (k & Circle) {
            screen = Setup;
            return true;
        }
        if (k & Cross) {
            std::copy(draft, draft + 4, cfg.ip);
            cfg.manual = true;
            changed();
            screen = Setup;
            return true;
        }
        octet = cycle(octet + bool(k & Right) - bool(k & Left), 4);
        int step = bool(k & Up) - bool(k & Down) + 10 * (bool(k & R) - bool(k & L));
        draft[octet] = cycle(draft[octet] + step, 256);
        return true;
    }
    if (k & Start) {
        if (screen == Setup) {
            screen = Run;
            save();
        } else {
            screen = Setup;
            row = 0;
        }
        return true;
    }
    if (screen == Setup) {
        if ((k & Square) || (x >= 607 && y >= 74 && y < 340)) {
            openCar();
            return true;
        }
        if ((k & R) || (x >= 607 && y >= 340 && y < 478)) {
            openShift();
            return true;
        }
        if (k & Circle) {
            screen = Run;
            save();
            return true;
        }
        if (k & Triangle) {
            screen = Leave;
            return true;
        }
        if (x >= 42 && x < 590 && y >= garageTop && y < garageTop + garageStep * garageRows) {
            row = (y - garageTop) / garageStep;
            k |= Cross;
        }
        row = cycle(row + bool(k & Down) - bool(k & Up), garageRows);
        int step = (k & Left) ? -1 : (k & (Cross | Right)) ? 1 : 0;
        if (!step) return true;
        switch (row) {
        case 0:
            // One press, one switch. Holding a direction must not keep
            // restarting the connection.
            if (k & ~in.repeated & (Left | Right | Cross)) switchSource();
            return true;
        case 1:
            cfg.theme = cycle(cfg.theme + step, 5);
            break;
        case 2:
            cfg.metric = !cfg.metric;
            break;
        case 3:
            cfg.bars = !cfg.bars;
            break;
        case 4:
            if (!demo) {
                toast("Use Simulator to edit");
                return true;
            }
            cfg.manual = !cfg.manual;
            break;
        case 5:
            if (!demo) {
                toast("Use Simulator to edit");
                return true;
            }
            if (k & Cross) {
                screen = Address;
                octet = 0;
                std::copy(cfg.ip, cfg.ip + 4, draft);
            }
            return true;
        case 6:
            cfg.autoStart = !cfg.autoStart;
            break;
        case 7:
            if (k & Cross) {
                resetPeaks();
                screen = Run;
            }
            return true;
        case 8:
            if (k & Cross) screen = Exit;
            return true;
        }
        changed();
        return true;
    }
    if (y >= 0 && y < 68 && screen == Run) {
        if (x >= 302 && x < 656)
            setLayout((x - 302) / 118);
        else if (x > 675) {
            screen = Setup;
            row = 0;
        }
        return true;
    }
    if (y >= 488 && screen == Run) {
        if (x < 186)
            k |= R;
        else if (x < 325)
            k |= Cross;
        else if (x < 475)
            k |= Square;
        else if (x < 630)
            k |= Triangle;
        else if (x < 792)
            k |= Select;
        else
            k |= Start;
    }
    if (k & Circle) {
        if (screen == Arrange) {
            screen = Run;
            cursor = cfg.slots[0];
        } else
            setLayout(0);
        return true;
    }
    if (k & Triangle) {
        cfg.theme = cycle(cfg.theme + 1, 5);
        changed();
    }
    if (k & Select) resetPeaks();
    if (k & Square) {
        setLayout(cfg.layout + 1);
        return true;
    }
    int lr = bool(k & R) - bool(k & L), dx = bool(k & Right) - bool(k & Left);
    if (screen == Arrange || cfg.layout == 1) {
        if (screen == Arrange && lr) {
            slot = cycle(slot + lr, 5);
            cursor = cfg.slots[slot];
        }
        if (screen == Arrange && y >= 68 && y < 116 && x >= 80 && x < 880) {
            slot = (x - 80) / 160;
            cursor = cfg.slots[slot];
        }
        cursor = cycle(cursor + dx + (screen == Arrange ? 0 : lr), COUNT);
        const int dy = bool(k & Down) - bool(k & Up);
        if (dy) {
            const int col = cursor % gridColumns;
            const int rows = 1 + (COUNT - 1 - col) / gridColumns;
            cursor = cycle(cursor / gridColumns + dy, rows) * gridColumns + col;
        }
        int top = screen == Arrange ? 123 : 83;
        int step = (476 - top) / gridRows;
        if (y >= top && y < top + step * gridRows && x >= gridLeft &&
            x < gridLeft + gridWidth * gridColumns) {
            const int cell = (x - gridLeft) / gridWidth + gridColumns * ((y - top) / step);
            if (cell < COUNT) {
                cursor = cell;
                k |= Cross;
            } else if (screen == Run) {
                openShift();
                return true;
            }
        }
        if (k & Cross) {
            assign(screen == Arrange ? slot : 0, Gauge(cursor));
            setLayout(0);
        }
        return true;
    }
    if (lr || dx || (k & (Up | Down))) {
        int d = lr + dx + bool(k & Down) - bool(k & Up);
        assign(0, Gauge(cycle(cfg.slots[0] + d, COUNT)));
    }
    if (x >= 0 && y >= 80 && y < 477 && cfg.layout == 0) {
        if (x < 265 || x >= 695) {
            assign(0, cfg.slots[1 + (x >= 695 ? 2 : 0) + (y >= 278)]);
            return true;
        }
        k |= Cross;
    }
    if (k & Cross) {
        if (cfg.layout == 2)
            setLayout(0);
        else {
            screen = Arrange;
            slot = 0;
            cursor = cfg.slots[0];
        }
    }
    return true;
}

bool Dashboard::frame(uint32_t nowMs, const Input& in, uint32_t* rgba) {
    now = nowMs;
    if (!input(in)) return false;
    if (dirty && now - changedAt >= 650) save();
    if (demo) {
        float t = now * 0.001f;
        float throttle =
            in.throttle < 0 ? 0.52f + 0.33f * sinf(t * 0.5f) + 0.11f * sinf(t * 1.3f) : in.throttle;
        data.demo(now, throttle, float(redline()));
    } else {
        data.prioritizeRpm(cfg.shift && redline());
        transport.poll(data, now, cfg.layout == 1 && screen == Run ? Gauge(cursor) : cfg.slots[0]);
    }
    data.tick(now);
    // Garage shows the network the Vita is on, in either data source.
    if (screen == Setup && static_cast<int32_t>(now - networkAt) >= 0) {
        transport.updateNetwork();
        networkAt = now + 1000;
    }
    if (!demo) report();
    if (!sampled || now - lastSample >= 200) {
        // Mark gaps from suspend or an interrupted frame instead of drawing
        // a continuous line through a missing interval.
        unsigned steps = sampled ? (now - lastSample) / 200 : 1;
        if (sampled)
            lastSample += steps * 200;
        else
            lastSample = now;
        sampled = true;
        for (int i = 0; i < COUNT; i++) {
            if (steps >= Series::N)
                series[i].clear();
            else
                for (unsigned j = 1; j < steps; j++)
                    series[i].push(NAN);
            auto r = data.get(Gauge(i));
            series[i].push(r.valid ? r.value : NAN);
        }
    }
    p.pixels = rgba;
    draw();
    // A shift cue uses the raw sample, independent of the displayed gauges,
    // and never follows an eased needle through a connection loss.
    const auto rpm = data.get(RPM);
    light.draw(p, now, rpm.value, rpm.valid && data.freshRpm(now), redline(),
               screen == Run ? cfg.shift : 0);
    return true;
}
} // namespace bm
