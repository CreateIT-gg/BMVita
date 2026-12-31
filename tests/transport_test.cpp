// Build with -DBM_TRANSPORT_TEST. All socket operations use memory queues.
#include "dashboard.h"
#include "transport.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define CHECK(expr)                                                                                \
    do {                                                                                           \
        if (!(expr)) {                                                                             \
            std::fprintf(stderr, "transport_test:%d failed: %s\n", __LINE__, #expr);               \
            std::abort();                                                                          \
        }                                                                                          \
    } while (false)

using namespace bm;
using Bytes = std::vector<uint8_t>;

namespace {
struct Fake {
    Wifi network = Wifi::Enet;
    const char* name = "ENET_WIFI";
    bool eof = false;
    int joins = 0, discoveries = 0, dials = 0, socket = -1, writable = 1;
    size_t chunk = 10;
    uint32_t source = 0xa9fe0102, target = 0;
    Bytes udp, tcp, out;
} adapter;

const Bytes ident = [] {
    Bytes frame{0, 0, 0, 50, 0, 0x11, 'D', 'I', 'A', 'G', 'A', 'D', 'R', '1', '0'};
    frame.resize(56, 0); // no identifying vehicle data needed
    return frame;
}();
const Bytes bitmapRequest{0, 0, 0, 4, 0, 1, 0xf4, 0x12, 1, 0};
const Bytes coolantRequest{0, 0, 0, 4, 0, 1, 0xf4, 0x12, 1, 5};
const Bytes ack{0, 0, 0, 4, 0, 2, 0xf4, 0x12, 1, 0};
const Bytes coolantOnly{0, 0, 0, 8, 0, 1, 0x12, 0xf4, 0x41, 0, 8, 0, 0, 0};
const Bytes coolant{0, 0, 0, 5, 0, 1, 0x12, 0xf4, 0x41, 5, 130};

int take(Bytes& input, uint8_t* dest, size_t size) {
    if (input.empty()) return -2;
    const auto n = std::min(size, input.size());
    std::copy_n(input.begin(), n, dest);
    input.erase(input.begin(), input.begin() + n);
    return static_cast<int>(n);
}

void push(const Bytes& b) {
    adapter.tcp.insert(adapter.tcp.end(), b.begin(), b.end());
}
} // namespace

namespace bm::wire {
Wifi wifi(char (&name)[33]) {
    std::snprintf(name, sizeof name, "%s", adapter.name);
    return adapter.network;
}
int requestJoin() {
    CHECK(adapter.network == Wifi::Offline);
    ++adapter.joins;
    return 0;
}
int identify(const uint8_t* bytes, size_t size) {
    CHECK(adapter.socket < 0);
    CHECK(Bytes(bytes, bytes + size) == Bytes({0, 0, 0, 0, 0, 0x11}));
    ++adapter.discoveries;
    return adapter.socket = 1;
}
int receiveId(int fd, uint8_t* dest, size_t capacity, uint32_t& src) {
    CHECK(fd == 1 && adapter.socket == fd);
    src = adapter.source;
    return take(adapter.udp, dest, capacity);
}
int dial(uint32_t ip, int& epoll) {
    CHECK(adapter.socket < 0 && epoll == -1);
    ++adapter.dials;
    epoll = 3;
    adapter.target = ip;
    return adapter.socket = 2;
}
int ready(int fd, int& epoll) {
    CHECK(fd == 2 && adapter.socket == fd && epoll == 3);
    if (adapter.writable) epoll = -1;
    return adapter.writable;
}
void close(int fd, int) {
    CHECK(fd == adapter.socket);
    adapter.socket = -1;
}
int read(int fd, uint8_t* dest, size_t capacity) {
    CHECK(fd == 2 && adapter.socket == fd);
    return adapter.eof ? 0 : take(adapter.tcp, dest, capacity);
}
int write(int fd, const uint8_t* src, size_t size) {
    CHECK(fd == 2 && adapter.socket == fd);
    if (adapter.chunk == 0) return -2;
    const auto n = std::min(size, adapter.chunk);
    adapter.out.insert(adapter.out.end(), src, src + n);
    return static_cast<int>(n);
}
} // namespace bm::wire

namespace {
struct Session {
    Transport transport;
    Telemetry telemetry;
    Session() { adapter = Fake{}; }
    void poll(uint32_t now) {
        telemetry.tick(now);
        transport.poll(telemetry, now, BOOST);
    }
    void manual(uint32_t now = 0) {
        CHECK(transport.start("192.168.4.1", now));
        poll(now);
        CHECK(adapter.target == 0xc0a80401 && adapter.discoveries == 0);
        poll(now + 1);
    }
    bool status(const char* value) { return !std::strcmp(transport.status(), value); }
};

void networkNames() {
    char out[33];
    const auto shown = [&](const char* raw) {
        printableSsid(raw, out);
        return std::string(out);
    };
    CHECK(shown("ENET_WIFI") == "ENET_WIFI");
    CHECK(shown("Caf\xc3\xa9 \xf0\x9f\x9a\x97 5G") == "Caf? ? 5G");
    CHECK(shown("a\x01\x7f"
                "\x80z") == "a???z"); // control and stray bytes
    CHECK(shown("0123456789abcdef0123456789abcdef") == "0123456789abcdef0123456789abcdef");
    CHECK(shown("") == "");

    // The name follows the link without a session and sends nothing.
    Session s;
    const auto now = [&](Wifi link, const char* name) {
        adapter.network = link;
        adapter.name = name;
        s.transport.updateNetwork();
        return std::string(s.transport.network());
    };
    CHECK(now(Wifi::Other, "Home") == "Home" && s.transport.onNetwork());
    CHECK(now(Wifi::Enet, "ENET_WIFI") == "ENET_WIFI");
    // A name left over from an earlier link must never show.
    CHECK(now(Wifi::Offline, "ENET_WIFI") == "Not connected" && !s.transport.onNetwork());
    CHECK(now(Wifi::Joining, "ENET_WIFI") == "Connecting");
    CHECK(now(Wifi::Unknown, "") == "Name unavailable");
    CHECK(!adapter.joins && !adapter.discoveries && !adapter.dials);
    CHECK(s.status("Offline") && !s.transport.connected());

    // Changing networks during a session updates the name. Being on another
    // network still does not count as the adapter.
    adapter.network = Wifi::Other;
    adapter.name = "Home";
    CHECK(s.transport.start("", 0, true));
    s.poll(0);
    CHECK(!std::strcmp(s.transport.network(), "Home") && s.status("Switch to ENET_WIFI"));
    CHECK(!adapter.discoveries && !adapter.dials);
    adapter.network = Wifi::Enet;
    adapter.name = "ENET_WIFI";
    s.poll(600);
    CHECK(!std::strcmp(s.transport.network(), "ENET_WIFI") && s.status("Finding ENET"));
}

void addresses() {
    Session s;
    for (auto ip :
         {"car", "8.8.8.8", "224.0.0.1", "1.2.3", "1.2.3.4.5", "192.168.1.255", "192.168.1.1:6801",
          "192.168.555.1", "172.32.0.1", "127.0.0.1", "169.254.0.1", "169.254.255.1"})
        CHECK(!s.transport.start(ip, 0));
    CHECK(adapter.dials == 0);
    adapter.network = Wifi::Other;
    CHECK(s.transport.start("", 0));
    for (unsigned ms = 0; ms <= 13000; ms += 100)
        s.poll(ms);
    CHECK(adapter.discoveries == 0 && s.status("Join ENET_WIFI"));
    s.manual();
    CHECK(adapter.out == bitmapRequest);
    CHECK(s.transport.start("169.254.12.80", 0));
    s.poll(0);
    CHECK(adapter.target == 0xa9fe0c50);
    CHECK(s.transport.start("169.254.1.0", 0));
    CHECK(s.transport.start("169.254.254.255", 0));
    CHECK(adapter.joins == 0);
}

void networks() {
    CHECK(classifySsid(nullptr) == Wifi::Unknown);
    CHECK(classifySsid("") == Wifi::Unknown);
    CHECK(classifySsid("ENET_WIFI") == Wifi::Enet);
    CHECK(classifySsid("ENET_WIFI_1234") == Wifi::Variant);
    for (auto ssid : {"Home", "ENET", "enet_wifi", "ENET_WIFI ", "ENET_WIFI2", "XENET_WIFI"})
        CHECK(classifySsid(ssid) == Wifi::Other);

    // Explicit discovery still accepts a suffixed adapter. It never asks
    // the system to join a network, even when completely offline.
    Session s;
    adapter.network = Wifi::Offline;
    CHECK(s.transport.start("", 0));
    for (uint32_t ms = 0; ms <= 20000; ms += 100)
        s.poll(ms);
    CHECK(s.status("Join ENET_WIFI") && !adapter.joins && !adapter.discoveries);
    adapter.network = Wifi::Variant;
    CHECK(s.transport.start("", 21000));
    s.poll(21000);
    CHECK(adapter.discoveries == 1 && !adapter.joins);
}

void automaticJoin() {
    // A saved address must not bypass the SSID check during startup. Run the
    // second case across the 32-bit timer wrap as well.
    for (auto ip : {"", "192.168.4.1"}) {
        Session s;
        adapter.network = Wifi::Offline;
        const uint32_t start = *ip ? UINT32_MAX - 5000 : 0;
        CHECK(s.transport.start(ip, start, true));
        for (uint32_t elapsed = 0; elapsed <= 30000; elapsed += 100) {
            s.poll(start + elapsed);
            CHECK(adapter.joins == 1 + int(elapsed / 15000));
            CHECK(s.transport.joinRequests() == unsigned(adapter.joins));
            CHECK(s.transport.joinResult() == 0);
        }
        uint32_t now = start + 30000;
        for (auto state : {Wifi::Joining, Wifi::Other, Wifi::Variant, Wifi::Unknown}) {
            adapter.network = state;
            for (int i = 0; i < 40; ++i)
                s.poll(now += 500);
            CHECK(adapter.joins == 3 && !adapter.discoveries && !adapter.dials);
            CHECK(adapter.socket < 0 && adapter.out.empty());
        }
        adapter.network = Wifi::Enet;
        s.poll(now += 1000);
        if (!*ip) {
            CHECK(adapter.discoveries == 1);
            adapter.udp = ident;
            s.poll(++now);
        }
        s.poll(++now);
        CHECK(adapter.dials == 1 && adapter.target == (*ip ? 0xc0a80401 : adapter.source));
        CHECK(adapter.out == bitmapRequest && adapter.joins == 3);

        // Recheck even within a single idle polling interval. A buffered
        // answer must not trigger the next request on a different network.
        adapter.out.clear();
        push(coolantOnly);
        adapter.network = Wifi::Variant;
        s.poll(now + 40);
        CHECK(adapter.socket < 0 && adapter.out.empty() && adapter.tcp == coolantOnly);
    }
}

void automaticRetries() {
    Session s;
    adapter.writable = -1;
    CHECK(s.transport.start("192.168.4.1", 0, true));
    uint32_t now = 0, lastDial = 0;
    // Continue through two cycles at maximum backoff before recovery.
    while (now < 180000 && adapter.out.empty()) {
        const int before = adapter.dials;
        s.poll(now);
        if (adapter.dials != before) {
            if (before) CHECK(now - lastDial >= 1000 && now - lastDial <= 31000);
            lastDial = now;
            if (adapter.dials == 8) adapter.writable = 1;
        }
        now += 100;
    }
    CHECK(adapter.dials == 8 && adapter.out == bitmapRequest);

    // A definitive ECU refusal must not trigger another automatic attempt.
    push({0, 0, 0, 5, 0, 1, 0x12, 0xf4, 0x7f, 1, 0x11});
    s.poll(now);
    CHECK(s.status("Mode 01 unsupported") && adapter.socket < 0);
    for (auto network : {Wifi::Enet, Wifi::Offline, Wifi::Enet}) {
        adapter.network = network;
        for (int i = 0; i < 120; ++i)
            s.poll(now += 500);
    }
    CHECK(adapter.dials == 8 && !adapter.joins && adapter.out == bitmapRequest);
}

void discoveryAndStream() {
    Session s;
    s.telemetry.prioritizeRpm(true); // The coolant-only map still excludes RPM.
    CHECK(s.transport.start("", 0));
    s.poll(0);
    CHECK(adapter.discoveries == 1 && adapter.dials == 0);
    adapter.udp = ident;
    adapter.udp.resize(15);
    adapter.udp[3] = 9;
    s.poll(5);
    CHECK(adapter.dials == 0);
    adapter.udp = ident;
    adapter.udp[6] = 'X';
    s.poll(10);
    adapter.udp = ident;
    adapter.source = 0x08080808;
    s.poll(20);
    CHECK(adapter.dials == 0);
    adapter.udp = ident;
    adapter.source = 0xa9fe0c07;
    s.poll(30);
    CHECK(adapter.target == adapter.source);
    adapter.writable = 0;
    s.poll(40);
    CHECK(adapter.out.empty());
    adapter.writable = 1;
    adapter.chunk = 3;
    s.poll(50);
    s.poll(60);
    adapter.chunk = 0;
    s.poll(70);
    CHECK(adapter.out.size() == 6);
    adapter.chunk = 10;
    s.poll(80);
    CHECK(adapter.out == bitmapRequest);
    adapter.out.clear();
    push(ack);
    push(Bytes(coolantOnly.begin(), coolantOnly.begin() + 5));
    s.poll(90);
    CHECK(adapter.out.empty() && !s.transport.connected());
    push(Bytes(coolantOnly.begin() + 5, coolantOnly.end()));
    s.poll(100);
    CHECK(adapter.out == coolantRequest && !s.transport.connected());
    adapter.out.clear();
    push({0, 0, 0, 0, 0, 0x12}); // HSFZ alive check, not a diagnostic request
    push({0, 0, 0, 5, 0, 1, 0x12, 0xf4, 0x7f, 1, 0x78});
    s.poll(110);
    CHECK(adapter.out == Bytes({0, 0, 0, 2, 0, 0x13, 0, 0xf4}));
    adapter.out.clear();
    for (int field : {6, 7, 8, 9}) {
        auto unrelated = coolant;
        unrelated[field] ^= 1;
        push(unrelated);
    }
    s.poll(120);
    CHECK(!s.transport.connected() && !s.telemetry.get(COOLANT).valid);
    push(coolant);
    s.poll(130);
    CHECK(s.transport.connected() && s.telemetry.get(COOLANT).value == 90);
    CHECK(adapter.out.empty());
    adapter.eof = true;
    s.poll(150);
    CHECK(!s.transport.connected() && adapter.socket < 0);
}

void refusal() {
    Session s;
    s.manual();
    push({0, 0, 0, 5, 0, 1, 0x12, 0xf4, 0x7f, 1, 0x11});
    s.poll(5);
    s.poll(50000);
    CHECK(adapter.socket < 0 && adapter.dials == 1 && s.status("Mode 01 unsupported"));
    CHECK(s.transport.start("10.0.0.1", 0));
    s.telemetry.reset();
    s.poll(0);
    s.poll(1);
    push({0, 0, 0, 8, 0, 1, 0x12, 0xf4, 0x41, 0, 0, 0, 0, 0});
    s.poll(5);
    CHECK(adapter.socket < 0 && s.status("No supported sensors"));
}

void lateReplies() {
    Session s;
    s.manual();
    push(coolantOnly);
    s.poll(40);
    const Bytes pending{0, 0, 0, 5, 0, 1, 0x12, 0xf4, 0x7f, 1, 0x78};
    push(pending);
    s.poll(180);
    push(pending);
    s.poll(1390);
    push(coolant);
    s.poll(1681);
    CHECK(!s.transport.connected() && !s.telemetry.get(COOLANT).valid);
    adapter.out.clear();
    s.poll(2100);
    CHECK(adapter.out == coolantRequest);
    push(pending);
    s.poll(2300);
    push(coolant);
    s.poll(3100);
    CHECK(s.transport.connected() && s.telemetry.get(COOLANT).value == 90);
    s.poll(7050);
    CHECK(!s.transport.connected() && s.status("Sensor data stale"));
    push(coolant);
    s.poll(19000);
    CHECK(!s.telemetry.get(COOLANT).valid && adapter.socket < 0);
}

void bounds() {
    Session s;
    s.manual();
    push({0xff, 0xff, 0xff, 0xff, 0, 1});
    s.poll(2);
    CHECK(adapter.socket < 0 && s.status("Invalid ENET reply"));
    s.transport.stop();
    s.telemetry.reset();
    adapter.chunk = 1;
    s.manual(UINT32_MAX - 120);
    s.poll(490);
    CHECK(adapter.socket < 0 && s.status("ENET send timeout"));
    CHECK(s.transport.start("", 0));
    for (unsigned ms = 0; ms < 40000; ms += 100)
        s.poll(ms);
    CHECK(adapter.socket < 0 && adapter.discoveries == 3 && s.status("No ENET reply"));
}

void noReply() {
    Session s;
    s.manual();
    for (unsigned ms = 10; ms < 60000; ms += 10)
        s.poll(ms);
    CHECK(adapter.dials == 3 && adapter.socket < 0 && s.status("No sensor reply"));
    CHECK(!s.transport.connected());
    const Bytes allowed{0x00, 0x20, 0x40, 0x04, 0x05, 0x06, 0x07, 0x0b, 0x0c, 0x0d, 0x0e,
                        0x0f, 0x10, 0x11, 0x23, 0x24, 0x33, 0x34, 0x3c, 0x42, 0x44, 0x5c};
    CHECK(adapter.out.size() == 3 * allowed.size() * bitmapRequest.size());
    for (size_t i = 0; i < adapter.out.size(); i += 10) {
        CHECK(std::equal(bitmapRequest.begin(), bitmapRequest.end() - 1, adapter.out.begin() + i));
        const uint8_t pid = adapter.out[i + 9];
        CHECK(std::find(allowed.begin(), allowed.end(), pid) != allowed.end());
    }
}

// A synthetic engine with all seventeen gauges, including the current-based
// wideband sensor (34) and no voltage-based wideband sensor (24).
Bytes engineData(uint8_t pid) {
    switch (pid) {
    case 0x00:
        return {0x1e, 0x3f, 0x80, 1}; // 04-07, 0B-11, 20
    case 0x20:
        return {0x20, 0, 0x30, 0x11}; // 23, 33, 34, 3C, 40
    case 0x40:
        return {0x50, 0, 0, 0x10}; // 42, 44, 5C
    case 0x0b:
        return {167};
    case 0x33:
        return {95};
    case 0x5c:
        return {120};
    case 0x05:
        return {130};
    case 0x0f:
        return {60};
    case 0x42:
        return {0x30, 0x39};
    case 0x04:
        return {102};
    case 0x23:
        return {0x03, 0x75};
    case 0x34:
        return {0x70, 0, 0x80, 0};
    case 0x06:
        return {120};
    case 0x07:
        return {144};
    case 0x0c:
        return {0x25, 0x80};
    case 0x0d:
        return {96};
    case 0x0e:
        return {156};
    case 0x11:
        return {153};
    case 0x10:
        return {0x10, 0x9a};
    case 0x44:
        return {0x78, 0};
    case 0x3c:
        return {0x19, 0xc8};
    default:
        std::abort();
    }
}

uint8_t takeRequest() {
    CHECK(adapter.out.size() == bitmapRequest.size());
    CHECK(std::equal(bitmapRequest.begin(), bitmapRequest.end() - 1, adapter.out.begin()));
    const uint8_t pid = adapter.out.back();
    adapter.out.clear();
    return pid;
}

void reply(uint8_t pid, const Bytes& data) {
    push({0, 0, 0, uint8_t(4 + data.size()), 0, 1, 0x12, 0xf4, 0x41, pid});
    push(data);
}

void sparseEngine() {
    // An engine which skips the three support maps may still answer a PID
    // late in the plan. It must get a chance before the connection restarts.
    Session s;
    s.manual();
    for (unsigned now = 41; now <= 12500 && !s.transport.connected(); now += 40) {
        if (!adapter.out.empty()) {
            const auto pid = takeRequest();
            if (pid == 0x3c) reply(pid, engineData(pid));
        }
        s.poll(now);
    }
    CHECK(adapter.dials == 1 && s.transport.connected());
    CHECK(s.telemetry.get(CATALYST).valid && s.telemetry.get(CATALYST).value == 620);
}

void switchWithRpmInFlight() {
    Session s;
    s.manual();
    unsigned now = 1;
    auto readMaps = [&] {
        for (uint8_t map : {0, 0x20, 0x40}) {
            CHECK(takeRequest() == map);
            reply(map, engineData(map));
            s.poll(now += 50);
        }
    };
    readMaps();
    CHECK(takeRequest() == 0x0c);
    reply(0x0c, {0x6d, 0x60}); // 7000 rpm from the previous model
    s.transport.changeVehicle(s.telemetry);
    s.poll(now += 50);
    CHECK(!s.transport.connected() && !s.telemetry.get(RPM).valid && adapter.dials == 1);
    readMaps();
    CHECK(takeRequest() == 0x0c);
    reply(0x0c, engineData(0x0c));
    s.poll(now += 50);
    CHECK(s.transport.connected() && s.telemetry.get(RPM).high == 2400 && adapter.dials == 1);
}

void shiftPriority() {
    Session s;
    s.telemetry.prioritizeRpm(true);
    s.manual();
    unsigned lastRpm = 0, rpmReads = 0;
    for (unsigned now = 41; now <= 2401; now += 40) {
        if (!adapter.out.empty()) {
            const auto pid = takeRequest();
            if (pid == 0x0c) {
                if (lastRpm) CHECK(now - lastRpm <= 120);
                if (rpmReads == 2 || rpmReads == 3) {
                    // A short positive reply cancels the light immediately.
                    // A complete reply to the same request can still recover.
                    reply(pid, rpmReads == 2 ? Bytes{} : Bytes{0x25});
                    s.poll(now - 1);
                    CHECK(!s.telemetry.freshRpm(now - 1) && adapter.out.empty());
                }
                lastRpm = now;
                ++rpmReads;
            }
            reply(pid, engineData(pid));
        }
        s.poll(now);
        if (rpmReads) CHECK(s.telemetry.freshRpm(now) && s.telemetry.get(RPM).value == 2400);
    }
    CHECK(rpmReads >= 18);
    for (int i = 0; i < COUNT; ++i)
        CHECK(s.telemetry.get(Gauge(i)).valid);
    s.poll(lastRpm + 360);
    CHECK(!s.telemetry.freshRpm(lastRpm + 360));
}

void dashboardStream() {
    adapter = Fake{};
    adapter.network = Wifi::Offline;
    static Dashboard dashboard;
    static uint32_t pixels[W * H];
    CHECK(dashboard.init());
    uint32_t now = 0;
    auto step = [&](uint32_t keys = 0) {
        CHECK(dashboard.frame(now, Input{keys}, pixels));
        now += 40;
    };
    auto checkWaiting = [&] {
        CHECK(!dashboard.isDemo() && adapter.socket < 0);
        for (int i = 0; i < COUNT; ++i)
            CHECK(!dashboard.reading(Gauge(i)).valid);
    };
    checkWaiting();
    step();
    checkWaiting();
    CHECK(adapter.joins == 1 && !adapter.discoveries);
    // Keep the empty instruments as a reference for dashes. The header
    // changes with connection status, so compare only the instrument area.
    const auto body = pixels + 68 * W;
    const std::vector<uint32_t> empty(body, pixels + 488 * W);
    now = 20000;
    step();
    checkWaiting();
    CHECK(adapter.joins == 2 && !adapter.discoveries);

    // No button presses from launch through the second set of live readings.
    for (int session : {1, 2}) {
        adapter.network = Wifi::Enet;
        now += 1000;
        step();
        CHECK(adapter.discoveries == session);
        adapter.udp = ident;
        step();
        CHECK(adapter.dials == session && adapter.target == adapter.source);
        step();
        CHECK(adapter.out == bitmapRequest);
        bool seen[256]{};
        for (int frame = 0; frame < 50; ++frame) {
            if (!adapter.out.empty()) {
                const auto pid = takeRequest();
                seen[pid] = true;
                auto data = engineData(pid);
                if (session == 2 && pid == 0x0b) data[0] = 185;
                if (session == 2 && pid == 0x0c) data = {0x33, 0x90};
                reply(pid, data);
            }
            step();
        }
        CHECK(seen[0] && seen[0x20] && seen[0x40] && seen[0x34] && !seen[0x24]);
        for (int pid : {0x0c, 0x0d, 0x0e, 0x11, 0x10, 0x44, 0x3c})
            CHECK(seen[pid]);
        CHECK(!dashboard.isDemo() && !std::equal(empty.begin(), empty.end(), body));
        const float boost = session == 1 ? 72.f : 90.f;
        const float rpm = session == 1 ? 2400.f : 3300.f;
        const float expected[] = {boost, 80,  90, 20, 12.345f, 40,    88.5f,   0.875f, -6.25f,
                                  12.5f, rpm, 96, 14, 60,      42.5f, 0.9375f, 620};
        static_assert(sizeof(expected) / sizeof(float) == COUNT, "all gauges covered");
        for (int i = 0; i < COUNT; ++i) {
            auto r = dashboard.reading(Gauge(i));
            CHECK(r.valid && std::fabs(r.value - expected[i]) < 0.001f);
            CHECK(r.low == r.value && r.high == r.value); // no peaks from the previous connection
        }

        // A network switch and a TCP close must both clear fresh values on
        // the very next frame, well before the normal freshness timeout.
        adapter.out.clear();
        if (session == 1)
            adapter.network = Wifi::Other;
        else
            adapter.eof = true;
        step();
        checkWaiting();
        CHECK(adapter.out.empty() && std::equal(empty.begin(), empty.end(), body));
        if (session == 1) {
            now += 60000;
            step();
            checkWaiting();
            CHECK(adapter.joins == 2 && adapter.discoveries == 1 && adapter.dials == 1);
        }
    }

    // Selecting the simulator cancels a pending retry and all Wi-Fi work.
    step(Start);
    step(Cross);
    adapter.network = Wifi::Offline;
    now += 60000;
    step();
    CHECK(dashboard.isDemo() && dashboard.reading(BOOST).valid);
    adapter.network = Wifi::Enet;
    now += 60000;
    step();
    CHECK(adapter.joins == 2 && adapter.discoveries == 2 && adapter.dials == 2);
    CHECK(adapter.socket < 0 && adapter.out.empty());
    dashboard.shutdown();
}
} // namespace

int main() {
    networkNames();
    addresses();
    networks();
    automaticJoin();
    automaticRetries();
    discoveryAndStream();
    refusal();
    lateReplies();
    bounds();
    noReply();
    sparseEngine();
    shiftPriority();
    switchWithRpmInFlight();
    dashboardStream();
    std::puts("Transport and simulated ENET dashboard tests passed");
}
