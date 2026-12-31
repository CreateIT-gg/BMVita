#include "transport.h"

#include <string.h>

#ifdef __vita__
#include <psp2/net/net.h>
#include <psp2/net/net_syscalls.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>
#endif

namespace bm {
namespace {

constexpr uint8_t tester = 0xf4;
constexpr uint8_t engine = 0x12;
constexpr uint8_t idlePid = 0xff;
constexpr int wouldBlock = -2;
constexpr uint8_t identifyRequest[] = {0, 0, 0, 0, 0, 0x11};
constexpr uint8_t aliveResponse[] = {0, 0, 0, 2, 0, 0x13, 0, tester};

bool due(uint32_t now, uint32_t time) {
    return static_cast<int32_t>(now - time) >= 0;
}

bool local(uint32_t ip) {
    // RFC 3927 section 2.1 allocates a /16, excluding its first and last /24.
    if ((ip >> 16) == 0xa9fe) return ip >= 0xa9fe0100u && ip <= 0xa9fefeffu;
    return ((ip >> 24) == 10 || (ip >> 20) == 0xac1 || (ip >> 16) == 0xc0a8) && (ip & 255) != 0 &&
           (ip & 255) != 255;
}

// Strict dotted decimal, no DNS and no public or multicast destinations.
uint32_t parseIp(const char* ip) {
    uint32_t addr = 0;
    for (int i = 0; i < 4; ++i) {
        unsigned value = 0, digits = 0;
        while (*ip >= '0' && *ip <= '9') {
            if (++digits > 3) return 0;
            value = 10 * value + (*ip++ - '0');
        }
        if (!digits || value > 255 || *ip++ != (i < 3 ? '.' : '\0')) return 0;
        addr = (addr << 8) | value;
    }
    return local(addr) ? addr : 0;
}

uint32_t payloadSize(const uint8_t* p) {
    return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
}

// The only diagnostic packet this client can generate is one allowlisted
// current-data read. No text commands, raw packet path, or ECU writes.
constexpr uint8_t allowedPids[] = {0x00, 0x20, 0x40, 0x04, 0x05, 0x06, 0x07, 0x0b,
                                   0x0c, 0x0d, 0x0e, 0x0f, 0x10, 0x11, 0x23, 0x24,
                                   0x33, 0x34, 0x3c, 0x42, 0x44, 0x5c};

bool allowed(uint8_t pid) {
    for (auto code : allowedPids)
        if (pid == code) return true;
    return false;
}

// If even the support maps go unanswered, allow a single complete pass
// including the last sensor. Leave one second for frame scheduling.
constexpr size_t maxMisses = sizeof(allowedPids) / sizeof(allowedPids[0]);
constexpr uint32_t requestTimeoutMs = 500;
constexpr uint32_t silenceLimitMs = maxMisses * requestTimeoutMs + 1000;

} // namespace

Wifi classifySsid(const char* ssid) {
    if (!ssid || !*ssid) return Wifi::Unknown;
    if (strcmp(ssid, "ENET_WIFI") == 0) return Wifi::Enet;
    if (strncmp(ssid, "ENET_WIFI_", 10) == 0) return Wifi::Variant;
    return Wifi::Other;
}

void printableSsid(const char* ssid, char (&out)[33]) {
    size_t n = 0;
    int rest = 0; // continuation bytes left in a UTF-8 character
    for (auto p = reinterpret_cast<const uint8_t*>(ssid); *p && n < sizeof out - 1; ++p) {
        if (rest && (*p & 0xc0) == 0x80) {
            --rest;
            continue;
        }
        rest = *p >= 0xf0 ? 3 : *p >= 0xe0 ? 2 : *p >= 0xc0 ? 1 : 0;
        out[n++] = *p >= 32 && *p < 127 ? static_cast<char>(*p) : '?';
    }
    out[n] = 0;
}

namespace wire {

#ifdef __vita__
alignas(64) static uint8_t pool[256 * 1024];

Wifi wifi(char (&name)[33]) {
    name[0] = 0;
    int state = 0;
    if (sceNetCtlInetGetState(&state) < 0) return Wifi::Unknown;
    if (state == SCE_NETCTL_STATE_DISCONNECTED) return Wifi::Offline;
    if (state != SCE_NETCTL_STATE_CONNECTED) return Wifi::Joining;
    SceNetCtlInfo info{};
    if (sceNetCtlInetGetInfo(SCE_NETCTL_INFO_GET_SSID, &info) < 0) return Wifi::Unknown;
    info.ssid[sizeof info.ssid - 1] = 0;
    memcpy(name, info.ssid, sizeof name);
    return classifySsid(info.ssid);
}

// Ask the Vita connection manager to try its saved profiles. This is a local,
// nonblocking request, with no datagram, SSID override or profile edits.
// The manager's result never substitutes for observing the actual association.
int requestJoin() {
    const int s = sceNetSyscallSocket("BMVita join", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);
    if (s < 0) return s;
    const int rc = sceNetSyscallIcmConnect(s, SCE_NET_MSG_DONTWAIT);
    sceNetSyscallClose(s);
    return rc;
}

void close(int fd, int epoll) {
    if (epoll >= 0) sceNetEpollDestroy(epoll);
    if (fd >= 0) sceNetSocketClose(fd);
}

static SceNetSockaddrIn endpoint(uint32_t ip, uint16_t port) {
    SceNetSockaddrIn addr{};
    addr.sin_len = sizeof(addr);
    addr.sin_family = SCE_NET_AF_INET;
    addr.sin_addr.s_addr = sceNetHtonl(ip);
    addr.sin_port = sceNetHtons(port);
    return addr;
}

static int openSocket(int type) {
    const int fd = sceNetSocket("BMVita", SCE_NET_AF_INET, type, 0);
    const int on = 1;
    if (fd < 0) return -1;
    if (sceNetSetsockopt(fd, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &on, sizeof on) < 0) {
        close(fd, -1);
        return -1;
    }
    return fd;
}

static int count(int rc) {
    if (rc >= 0) return rc;
    return rc == static_cast<int>(SCE_NET_ERROR_EWOULDBLOCK) ? wouldBlock : -1;
}

int identify(const uint8_t* bytes, size_t size) {
    const int fd = openSocket(SCE_NET_SOCK_DGRAM);
    if (fd < 0) return -1;
    const int on = 1;
    auto dest = endpoint(0xffffffff, 6811);
    if (sceNetSetsockopt(fd, SCE_NET_SOL_SOCKET, SCE_NET_SO_BROADCAST, &on, sizeof on) < 0 ||
        sceNetSendto(fd, bytes, size, 0, reinterpret_cast<SceNetSockaddr*>(&dest), sizeof dest) !=
            static_cast<int>(size)) {
        close(fd, -1);
        return -1;
    }
    return fd;
}

int receiveId(int fd, uint8_t* dest, size_t capacity, uint32_t& source) {
    SceNetSockaddrIn peer{};
    unsigned size = sizeof peer;
    const int n = count(sceNetRecvfrom(fd, dest, capacity, SCE_NET_MSG_DONTWAIT,
                                       reinterpret_cast<SceNetSockaddr*>(&peer), &size));
    if (n > 0 && peer.sin_family == SCE_NET_AF_INET && sceNetNtohs(peer.sin_port) == 6811)
        source = sceNetNtohl(peer.sin_addr.s_addr);
    return n;
}

int dial(uint32_t ip, int& epoll) {
    const int fd = openSocket(SCE_NET_SOCK_STREAM);
    if (fd < 0) return -1;
    const int on = 1;
    sceNetSetsockopt(fd, SCE_NET_IPPROTO_TCP, SCE_NET_TCP_NODELAY, &on, sizeof on);
    auto dest = endpoint(ip, 6801);
    const int rc = sceNetConnect(fd, reinterpret_cast<SceNetSockaddr*>(&dest), sizeof dest);
    if (rc == 0) return fd;
    if (rc == static_cast<int>(SCE_NET_ERROR_EINPROGRESS) ||
        rc == static_cast<int>(SCE_NET_ERROR_EWOULDBLOCK)) {
        epoll = sceNetEpollCreate("BMVita", 0);
        SceNetEpollEvent ev{};
        ev.events = SCE_NET_EPOLLOUT | SCE_NET_EPOLLERR | SCE_NET_EPOLLHUP;
        if (epoll >= 0 && sceNetEpollControl(epoll, SCE_NET_EPOLL_CTL_ADD, fd, &ev) == 0) return fd;
    }
    close(fd, epoll);
    epoll = -1;
    return -1;
}

int ready(int fd, int& epoll) {
    if (epoll < 0) return 1;
    SceNetEpollEvent ev{};
    const int n = sceNetEpollWait(epoll, &ev, 1, 1);
    if (n == static_cast<int>(SCE_NET_ERROR_ETIMEDOUT) ||
        n == static_cast<int>(SCE_NET_ERROR_EWOULDBLOCK))
        return 0;
    if (n <= 0) return n;
    int error = 0;
    unsigned size = sizeof error;
    if (!(ev.events & SCE_NET_EPOLLOUT) || (ev.events & (SCE_NET_EPOLLERR | SCE_NET_EPOLLHUP)) ||
        sceNetGetsockopt(fd, SCE_NET_SOL_SOCKET, SCE_NET_SO_ERROR, &error, &size) < 0 || error)
        return -1;
    sceNetEpollDestroy(epoll);
    epoll = -1;
    return 1;
}

int read(int fd, uint8_t* dest, size_t capacity) {
    return count(sceNetRecv(fd, dest, capacity, SCE_NET_MSG_DONTWAIT));
}

int write(int fd, const uint8_t* src, size_t size) {
    return count(sceNetSend(fd, src, size, SCE_NET_MSG_DONTWAIT));
}

#elif !defined(BM_TRANSPORT_TEST)
// A native desktop preview must never contact an adapter.
Wifi wifi(char (&name)[33]) {
    name[0] = 0;
    return Wifi::Offline;
}
int requestJoin() {
    return -1;
}
void close(int, int) {}
int identify(const uint8_t*, size_t) {
    return -1;
}
int receiveId(int, uint8_t*, size_t, uint32_t&) {
    return -1;
}
int dial(uint32_t, int&) {
    return -1;
}
int ready(int, int&) {
    return -1;
}
int read(int, uint8_t*, size_t) {
    return -1;
}
int write(int, const uint8_t*, size_t) {
    return -1;
}
#endif

} // namespace wire

bool Transport::openNetwork() {
#ifdef __vita__
    if (ctl_) return true;
    if (sceSysmoduleIsLoaded(SCE_SYSMODULE_NET) != SCE_SYSMODULE_LOADED) {
        if (sceSysmoduleLoadModule(SCE_SYSMODULE_NET) < 0) return false;
        module_ = true;
    }
    SceNetInitParam params{wire::pool, sizeof wire::pool, 0};
    net_ = sceNetInit(&params) >= 0;
    ctl_ = net_ && sceNetCtlInit() >= 0;
    if (!ctl_) shutdown();
    return ctl_;
#else
    return true;
#endif
}

void Transport::updateNetwork() {
    char raw[33]{};
    link_ = openNetwork() ? wire::wifi(raw) : Wifi::Unknown;
    printableSsid(raw, name_);
}

const char* Transport::network() const {
    if (onNetwork()) return name_;
    return link_ == Wifi::Offline   ? "Not connected"
           : link_ == Wifi::Joining ? "Connecting"
                                    : "Name unavailable";
}

bool Transport::start(const char* ip, uint32_t now, bool automatic) {
    stop();
    automatic_ = automatic;
    nextJoin_ = now;
    joins_ = 0;
    lastJoin_ = 0;
    manualIp_ = ip && *ip ? parseIp(ip) : 0;
    if (ip && *ip && !manualIp_) {
        status_ = "Check local IP";
        return false;
    }
#ifdef __vita__
    if (!openNetwork()) {
        status_ = "Network unavailable";
        return false;
    }
#elif !defined(BM_TRANSPORT_TEST)
    status_ = "Requires Vita";
    return false;
#endif
    attempts_ = 0;
    state_ = State::Wifi;
    deadline_ = now + 12000;
    wifiCheck_ = now;
    status_ = "Checking Wi-Fi";
    return true;
}

void Transport::closeSocket() {
    wire::close(fd_, epoll_);
    fd_ = epoll_ = -1;
    buffered_ = written_ = length_ = 0;
    pending_ = idlePid;
    live_ = aliveDue_ = false;
    misses_ = 0;
}

void Transport::stop() {
    closeSocket();
    state_ = State::Off;
    status_ = "Offline";
}

void Transport::shutdown() {
    stop();
#ifdef __vita__
    if (ctl_) sceNetCtlTerm();
    if (net_) sceNetTerm();
    if (module_) sceSysmoduleUnloadModule(SCE_SYSMODULE_NET);
    ctl_ = net_ = module_ = false;
#endif
}

void Transport::fail(const char* reason, uint32_t now) {
    // A parked car may power the adapter or the ECU well after the Vita.
    // Keep automatic sessions armed but cap the retry rate. Manual sessions
    // keep the original limit of two retries.
    constexpr uint32_t delays[] = {1200, 2400, 5000, 10000, 20000, 30000};
    if (!automatic_ && attempts_ >= 2) {
        stop();
    } else {
        closeSocket();
        state_ = State::Retry;
        deadline_ = now + delays[attempts_];
        if (attempts_ + 1u < sizeof(delays) / sizeof(delays[0])) ++attempts_;
    }
    status_ = reason;
}

void Transport::connectTo(uint32_t ip, uint32_t now) {
    closeSocket();
    fd_ = wire::dial(ip, epoll_);
    if (fd_ < 0) return fail("ENET unavailable", now);
    state_ = State::Connecting;
    status_ = "Connecting to ENET";
    deadline_ = now + 3000;
}

void Transport::changeVehicle(Telemetry& telemetry) {
    telemetry.reset();
    if (state_ != State::Reading) return;
    // Drain any outstanding request, including partially transmitted frames.
    // Recheck capabilities on the same socket before displaying new values.
    discardReply_ = pending_ != idlePid;
    live_ = false;
    status_ = "Checking sensors";
}

void Transport::poll(Telemetry& t, uint32_t now, Gauge priority) {
    if (state_ == State::Off) return;
    if (state_ == State::Retry) {
        if (!due(now, deadline_)) return;
        state_ = State::Wifi;
        deadline_ = now + 12000;
        wifiCheck_ = now;
    }

    // Poll slowly while idle. During an automatic session validate the link
    // before processing packets, including the first frame after a resume.
    if ((automatic_ && state_ != State::Wifi) || due(now, wifiCheck_)) {
        wifiCheck_ = now + 500;
        updateNetwork();
        const Wifi link = link_;
        const bool match =
            link == Wifi::Enet ||
            (!automatic_ && (link == Wifi::Variant || (manualIp_ && link == Wifi::Other)));
        if (!match) {
            if (!automatic_) {
                if (state_ != State::Wifi) {
                    t.reset();
                    return fail("Wi-Fi disconnected", now);
                }
                if (due(now, deadline_)) stop();
                status_ = manualIp_ ? "Connect Wi-Fi" : "Join ENET_WIFI";
                return;
            }
            if (state_ != State::Wifi) {
                closeSocket();
                t.reset();
                state_ = State::Wifi;
                attempts_ = 0;
            }
            if (link == Wifi::Offline && due(now, nextJoin_)) {
                nextJoin_ = now + 15000;
                lastJoin_ = wire::requestJoin();
                ++joins_;
            }
            if (link == Wifi::Other || link == Wifi::Variant)
                status_ = "Switch to ENET_WIFI";
            else if (link == Wifi::Joining)
                status_ = "Joining Wi-Fi";
            else if (link == Wifi::Unknown)
                status_ = "Checking Wi-Fi";
            else
                status_ = "Waiting for ENET_WIFI";
            return;
        }
        if (state_ == State::Wifi) {
            if (manualIp_) return connectTo(manualIp_, now);
            fd_ = wire::identify(identifyRequest, sizeof identifyRequest);
            if (fd_ < 0) return fail("ENET unavailable", now);
            state_ = State::Identify;
            status_ = "Finding ENET";
            deadline_ = now + 1700;
            return;
        }
    }

    if (state_ == State::Identify) {
        // Use only the sender and the HSFZ identification prefix. Never
        // decode, retain in a member, display, or log the vehicle identifier.
        uint8_t reply[256];
        uint32_t src = 0;
        int n = wire::receiveId(fd_, reply, sizeof reply, src);
        if (n >= 44 && local(src) && payloadSize(reply) == uint32_t(n - 6) && reply[4] == 0 &&
            reply[5] == 0x11 && !memcmp(reply + 6, "DIAGADR10", 9))
            return connectTo(src, now);
        if (n == -1 || due(now, deadline_)) return fail("No ENET reply", now);
    } else if (state_ == State::Connecting) {
        const int rc = wire::ready(fd_, epoll_);
        if (rc < 0 || due(now, deadline_)) return fail("ENET unavailable", now);
        if (rc == 0) return;
        state_ = State::Reading;
        status_ = "Checking sensors";
        lastGood_ = now;
    }
    if (state_ == State::Reading) {
        readSensors(t, now, priority);
        // A previous link's BARO, peaks, capability maps and pending PID
        // backoff must not influence a new engine session.
        if (state_ != State::Reading) t.reset();
    }
}

void Transport::readSensors(Telemetry& t, uint32_t now, Gauge priority) {
    // Expire before reading. A queued reply from before suspend must not be
    // stamped with the resume time and presented as a current measurement.
    if (pending_ != idlePid && due(now, deadline_)) {
        if (length_ && tx_[5] == 1) return fail("ENET send timeout", now);
        ++misses_;
        pending_ = idlePid;
    }
    if (live_ && now - lastGood_ >= 3500) {
        live_ = false;
        status_ = "Sensor data stale";
    }
    if (misses_ >= maxMisses || now - lastGood_ >= silenceLimitMs)
        return fail("No sensor reply", now);

    // Bound work to one nonblocking read and one write per rendered frame.
    // A TCP read can contain part of a frame, an ACK and data together, etc.
    const int n = wire::read(fd_, rx_ + buffered_, sizeof rx_ - buffered_);
    if (n == -1 || n == 0) return fail("ENET disconnected", now);
    if (n > 0) buffered_ += n;
    size_t used = 0;
    while (buffered_ - used >= 6) {
        const uint8_t* p = rx_ + used;
        uint32_t bytes = payloadSize(p);
        if (bytes > sizeof rx_ - 6) return fail("Invalid ENET reply", now);
        if (buffered_ - used < bytes + 6) break;
        used += 6 + bytes;
        const unsigned control = (unsigned(p[4]) << 8) | p[5];
        if (control == 0x12) aliveDue_ = true;
        if ((control >= 0x40 && control <= 0x4f) || control == 0xff) {
            stop();
            status_ = "ENET request refused";
            return;
        }
        // Acknowledgements do not contain sensor data. Only accept replies
        // from the engine to us while waiting on this particular PID.
        if (control != 1 || bytes < 4 || p[6] != engine || p[7] != tester || pending_ == idlePid ||
            (length_ && tx_[5] == 1))
            continue;
        if (bytes >= 5 && p[8] == 0x7f && p[9] == 1) {
            if (p[10] == 0x78) {
                // Grant the engine extra time once, never indefinitely.
                if (!extended_) deadline_ = now + 1500;
                extended_ = true;
                continue;
            }
            if (p[10] == 0x11) {
                stop();
                status_ = "Mode 01 unsupported";
                return;
            }
            if (++misses_ >= maxMisses) return fail("No sensor reply", now);
            pending_ = idlePid;
        } else if (p[8] == 0x41 && p[9] == pending_ && discardReply_) {
            pending_ = idlePid;
        } else if (p[8] == 0x41 && p[9] == pending_ &&
                   t.receive(pending_, p + 10, bytes - 4, now)) {
            if (!t.anySupported()) {
                stop();
                status_ = "No supported sensors";
                return;
            }
            if (pending_ != 0 && pending_ != 0x20 && pending_ != 0x40) {
                attempts_ = 0;
                lastGood_ = now;
                live_ = true;
                status_ = "ENET connected";
            }
            misses_ = 0;
            pending_ = idlePid;
        }
    }
    if (used) {
        buffered_ -= used;
        memmove(rx_, rx_ + used, buffered_);
    }

    if (!length_ && aliveDue_) {
        memcpy(tx_, aliveResponse, sizeof aliveResponse);
        length_ = sizeof aliveResponse;
        aliveDue_ = false;
    }
    if (!length_ && pending_ == idlePid) {
        const uint8_t pid = t.nextPid(now, priority);
        if (pid == idlePid) return;
        if (!allowed(pid)) {
            stop();
            status_ = "Read blocked";
            return;
        }
        const uint8_t request[] = {0, 0, 0, 4, 0, 1, tester, engine, 1, pid};
        memcpy(tx_, request, sizeof request);
        length_ = sizeof request;
        pending_ = pid;
        discardReply_ = false;
        extended_ = false;
        deadline_ = now + requestTimeoutMs;
    }
    if (!length_) return;
    const int sent = wire::write(fd_, tx_ + written_, length_ - written_);
    if (sent == wouldBlock) return;
    if (sent <= 0) return fail("ENET disconnected", now);
    written_ += sent;
    if (written_ == length_) {
        if (tx_[5] == 1) deadline_ = now + requestTimeoutMs;
        written_ = length_ = 0;
    }
}

} // namespace bm
