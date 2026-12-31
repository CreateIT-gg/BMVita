#pragma once

#include "telemetry.h"

namespace bm {

// The OS chooses the access point. A saved gateway address alone is never a
// reason to run automatic vehicle diagnostics on the wrong Wi-Fi network.
enum class Wifi { Offline, Joining, Other, Enet, Variant, Unknown };
Wifi classifySsid(const char* ssid);
// Copy a network name for display. The fonts cover printable ASCII, so any
// other character becomes one question mark.
void printableSsid(const char* ssid, char (&out)[33]);

// One Vita network client, polled once per frame. No socket work in demo mode.
class Transport {
  public:
    Transport() = default;
    ~Transport() { shutdown(); }
    Transport(const Transport&) = delete;
    Transport& operator=(const Transport&) = delete;

    // Empty IP selects vehicle identification on ENET_WIFI.
    // Automatic sessions are gated on the exact ENET_WIFI SSID even with an IP.
    bool start(const char* ip, uint32_t nowMs, bool automatic = false);
    void stop();
    void shutdown(); // stop and release the network library
    // Read the current link, also outside a session. This sends nothing.
    void updateNetwork();
    // The connected network, or what the link is doing. Being on a network
    // says nothing about whether an adapter answers. See status().
    const char* network() const;
    bool onNetwork() const {
        return link_ == Wifi::Enet || link_ == Wifi::Variant || link_ == Wifi::Other;
    }
    void changeVehicle(Telemetry& telemetry);
    void poll(Telemetry& t, uint32_t nowMs, Gauge priority);
    bool connected() const { return live_; }
    unsigned joinRequests() const { return joins_; }
    int joinResult() const { return lastJoin_; }
    const char* status() const { return status_; }

  private:
    enum class State { Off, Wifi, Identify, Connecting, Reading, Retry };
    State state_ = State::Off;
    const char* status_ = "Offline";
    int fd_ = -1;
    int epoll_ = -1;
#ifdef __vita__
    bool net_ = false, ctl_ = false, module_ = false;
#endif
    Wifi link_ = Wifi::Unknown;
    char name_[33]{};
    bool automatic_ = false;
    uint32_t nextJoin_ = 0;
    unsigned joins_ = 0;
    int lastJoin_ = 0;
    bool live_ = false, aliveDue_ = false, extended_ = false, discardReply_ = false;
    uint32_t manualIp_ = 0, deadline_ = 0, lastGood_ = 0, wifiCheck_ = 0;
    uint8_t attempts_ = 0, misses_ = 0, pending_ = 0xff;
    uint8_t rx_[1024]{}, tx_[10]{};
    size_t buffered_ = 0, written_ = 0, length_ = 0;

    bool openNetwork();
    void closeSocket();
    void fail(const char* reason, uint32_t nowMs);
    void connectTo(uint32_t ip, uint32_t nowMs);
    void readSensors(Telemetry& t, uint32_t nowMs, Gauge priority);
};

} // namespace bm

#ifdef BM_TRANSPORT_TEST
// Deterministic host test substitutes these socket operations with memory queues.
namespace bm::wire {
Wifi wifi(char (&name)[33]);
int requestJoin();
int identify(const uint8_t* bytes, size_t size);
int receiveId(int fd, uint8_t* dest, size_t capacity, uint32_t& source);
int dial(uint32_t ip, int& epoll);
int ready(int fd, int& epoll);
void close(int fd, int epoll);
int read(int fd, uint8_t* dest, size_t capacity);
int write(int fd, const uint8_t* src, size_t size);
} // namespace bm::wire
#endif
