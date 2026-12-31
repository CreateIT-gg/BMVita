// Build with -DBM_TRANSPORT_TEST. All socket operations use memory queues.
#include "dashboard.h"
#include "transport.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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
    bool online = true, enet = true, eof = false;
    int discoveries = 0, dials = 0, socket = -1, writable = 1;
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
bool wifi(bool requireEnet) {
    return adapter.online && (!requireEnet || adapter.enet);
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

void addresses() {
    Session s;
    for (auto ip :
         {"car", "8.8.8.8", "224.0.0.1", "1.2.3", "1.2.3.4.5", "192.168.1.255", "192.168.1.1:6801",
          "192.168.555.1", "172.32.0.1", "127.0.0.1", "169.254.0.1", "169.254.255.1"})
        CHECK(!s.transport.start(ip, 0));
    CHECK(adapter.dials == 0);
    adapter.enet = false;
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
}

void discoveryAndStream() {
    Session s;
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
    CHECK(adapter.out.size() % 10 == 0 && adapter.out.size() <= 450);
    const Bytes allowed{0,    0x20, 0x40, 0x04, 0x05, 0x06, 0x07, 0x0b,
                        0x0f, 0x23, 0x24, 0x33, 0x34, 0x42, 0x5c};
    for (size_t i = 0; i < adapter.out.size(); i += 10) {
        CHECK(std::equal(bitmapRequest.begin(), bitmapRequest.end() - 1, adapter.out.begin() + i));
        const uint8_t pid = adapter.out[i + 9];
        CHECK(std::find(allowed.begin(), allowed.end(), pid) != allowed.end());
    }
}

// A synthetic engine with all ten gauges, including the current-based
// wideband sensor (34) and no voltage-based wideband sensor (24).
Bytes engineData(uint8_t pid) {
    switch (pid) {
    case 0x00:
        return {0x1e, 0x22, 0, 1}; // 04, 05, 06, 07, 0B, 0F, 20
    case 0x20:
        return {0x20, 0, 0x30, 1}; // 23, 33, 34, 40
    case 0x40:
        return {0x40, 0, 0, 0x10}; // 42, 5C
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
    default:
        std::abort();
    }
}

void dashboardStream() {
    adapter = Fake{};
    static Dashboard dashboard;
    static uint32_t pixels[W * H];
    CHECK(dashboard.init());
    uint32_t now = 0;
    auto step = [&](uint32_t keys = 0) {
        CHECK(dashboard.frame(now, Input{keys}, pixels));
        now += 40;
    };
    step();
    CHECK(dashboard.isDemo() && adapter.discoveries == 0);
    for (int i = 0; i < COUNT; ++i)
        CHECK(dashboard.reading(Gauge(i)).valid);
    step(Start);
    step(Cross);
    CHECK(!dashboard.isDemo() && adapter.discoveries == 1);
    for (int i = 0; i < COUNT; ++i)
        CHECK(!dashboard.reading(Gauge(i)).valid);
    step(Square);
    CHECK(dashboard.settings().layout == 1);
    // Keep the empty grid as the reference for dashes. The header changes
    // with connection status, so compare only the instrument area.
    const auto grid = pixels + 68 * W;
    const std::vector<uint32_t> empty(grid, pixels + 488 * W);
    adapter.udp = ident;
    step();
    CHECK(adapter.dials == 1 && adapter.target == adapter.source);
    step();
    CHECK(adapter.out == bitmapRequest);
    bool seen[256]{};
    for (int frame = 0; frame < 25; ++frame) {
        if (!adapter.out.empty()) {
            CHECK(adapter.out.size() == bitmapRequest.size());
            CHECK(std::equal(bitmapRequest.begin(), bitmapRequest.end() - 1, adapter.out.begin()));
            const auto pid = adapter.out.back();
            seen[pid] = true;
            adapter.out.clear();
            const auto data = engineData(pid);
            push({0, 0, 0, uint8_t(4 + data.size()), 0, 1, 0x12, 0xf4, 0x41, pid});
            push(data);
        }
        step();
    }
    CHECK(seen[0] && seen[0x20] && seen[0x40] && seen[0x34]);
    CHECK(!dashboard.isDemo() && !std::equal(empty.begin(), empty.end(), grid));
    const float expected[] = {72, 80, 90, 20, 12.345f, 40, 88.5f, 0.875f, -6.25f, 12.5f};
    static_assert(sizeof(expected) / sizeof(float) == COUNT, "all gauges covered");
    for (int i = 0; i < COUNT; ++i) {
        auto r = dashboard.reading(Gauge(i));
        CHECK(r.valid && std::fabs(r.value - expected[i]) < 0.001f);
        CHECK(r.low == r.value && r.high == r.value); // no simulator peaks
    }

    adapter.eof = true;
    step();
    CHECK(adapter.socket < 0);
    adapter.online = false;
    now += 9000; // exceed even the slowest gauge's freshness window
    step();
    CHECK(!dashboard.isDemo());
    for (int i = 0; i < COUNT; ++i)
        CHECK(!dashboard.reading(Gauge(i)).valid);
    CHECK(std::equal(empty.begin(), empty.end(), grid));
    dashboard.shutdown();
}
} // namespace

int main() {
    addresses();
    discoveryAndStream();
    refusal();
    lateReplies();
    bounds();
    noReply();
    dashboardStream();
    std::puts("Transport and simulated ENET dashboard tests passed");
}
