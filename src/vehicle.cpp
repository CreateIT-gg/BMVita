#include "vehicle.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace bm {
namespace {
constexpr Vehicle cars[] = {
#include "mini.inc"
#include "bmw.inc"
};
constexpr Artwork artworks[] = {
#include "car_art.inc"
};
constexpr const char* bodies[] = {
    "3-door",     "5-door",      "Clubman", "Countryman",   "Convertible",
    "Sedan",      "Long sedan",  "Touring", "Gran Turismo", "Coupe",
    "Gran Coupe", "Convertible", "3-door",  "5-door",       "Active / Gran Tourer",
    "SUV",        "Sport SUV",   "M Coupe"};
static_assert(sizeof bodies / sizeof *bodies == static_cast<int>(Body::Count));
int wrap(int n, int count) {
    return (n % count + count) % count;
}
bool sameMake(const Vehicle& a, const Vehicle& b) {
    return !strcmp(a.make, b.make);
}
bool sameChassis(const Vehicle& a, const Vehicle& b) {
    return sameMake(a, b) && !strcmp(a.chassis, b.chassis);
}
} // namespace
int vehicleCount() {
    return sizeof cars / sizeof *cars;
}
const Vehicle& vehicle(int i) {
    return cars[(i >= 0 && i < vehicleCount()) ? i : 0];
}

void Vehicle::key(char (&out)[64]) const {
    snprintf(out, sizeof out, "%s-%s-%s", make, chassis, model);
    for (char* c = out; *c; ++c) {
        if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') ||
              *c == '-'))
            *c = '_';
    }
}
int findVehicle(const char* key) {
    char candidate[64];
    for (int i = 0; i < vehicleCount(); i++) {
        cars[i].key(candidate);
        if (!strcmp(key, candidate)) return i;
    }
    return -1;
}
int defaultVehicle() {
    return findVehicle("MINI-F54-Cooper_S");
}
const char* Vehicle::bodyName() const {
    return bodies[static_cast<int>(body)];
}

int Vehicle::referenceRpm(int year) const {
    // Published 189 hp petrol engine maximum for the early Clubman S.
    // This is an indicated redline, not an ECU fuel cut. See the MINI notes.
    if (factoryRpm) return factoryRpm;
    if (!strcmp(chassis, "F54") &&
        (!strcmp(model, "Cooper S") || !strcmp(model, "Cooper S ALL4")) && year >= 2016 &&
        year <= 2019)
        return 6500;
    return 0;
}

int artworkCount() {
    return sizeof artworks / sizeof *artworks;
}
const Artwork& artwork(int i) {
    return artworks[(i >= 0 && i < artworkCount()) ? i : 0];
}
int Vehicle::art() const {
    for (int i = 0; i < artworkCount(); i++)
        if (!strcmp(artworks[i].chassis, chassis) && strstr(model, artworks[i].trim)) return i;
    return 0;
}

unsigned Vehicle::paint() const {
    // An identity color chosen by trim, independent of the dashboard theme.
    if (!strcmp(chassis, "F54") && !strcmp(model, "Cooper S")) return 0xff6922;
    if (strstr(model, "John Cooper Works") || strstr(model, "JCW")) return 0xef2633;
    if (strstr(model, " Competition")) return 0x458cff;
    if (strstr(model, " CS")) return 0x15a47e;
    if (strstr(model, " GTS")) return 0xfe7120;
    if (!strcmp(model, "M3") || !strcmp(model, "M4")) return 0xffcf38;
    constexpr unsigned colors[] = {0x2d8fff, 0xfa6530, 0x16b78b, 0xee304a, 0xf7d23f, 0xc7d8ed,
                                   0x5dd6e5, 0x4d85bb, 0x9162ec, 0xdac8af, 0x35ae61, 0xb6de49};
    unsigned value = 0;
    char name[64];
    key(name);
    for (const char* c = name; *c; c++)
        value = value * 31u + unsigned(*c);
    return colors[value % (sizeof colors / sizeof *colors)];
}

// Entries for a make and chassis are contiguous. The catalogue test enforces
// this so one left/right press always lands on a distinct option.
void Selection::step(int field, int delta) {
    if (!delta) return;
    if (field == 3) {
        year = car().first + wrap(year - car().first + delta, car().last - car().first + 1);
        return;
    }
    const int direction = delta < 0 ? -1 : 1;
    for (; delta; delta -= direction) {
        const auto& previous = car();
        int target = index;
        for (int count = 0; count < vehicleCount(); count++) {
            target = wrap(target + direction, vehicleCount());
            const auto& next = vehicle(target);
            if (field == 0 && !sameMake(previous, next)) break;
            if (field == 1 && sameMake(previous, next) && !sameChassis(previous, next)) break;
            if (field == 2 && sameChassis(previous, next)) break;
        }
        if (field == 0 || field == 1) {
            while (target > 0 && (field == 0 ? sameMake(vehicle(target - 1), vehicle(target))
                                             : sameChassis(vehicle(target - 1), vehicle(target))))
                --target;
        }
        index = target;
    }
    year = std::clamp(year, car().first, car().last);
}
int Selection::options(int field) const {
    if (field == 3) return car().last - car().first + 1;
    int n = 0;
    for (int i = 0; i < vehicleCount(); i++) {
        const auto& v = vehicle(i);
        if (field == 0 && (!i || !sameMake(vehicle(i - 1), v))) n++;
        if (field == 1 && sameMake(car(), v) && (!i || !sameChassis(vehicle(i - 1), v))) n++;
        if (field == 2 && sameChassis(car(), v)) n++;
    }
    return n;
}
void Selection::format(int field, char (&label)[64]) const {
    const auto& v = car();
    if (field == 0) snprintf(label, sizeof label, "%s", v.make);
    if (field == 1) snprintf(label, sizeof label, "%s   %s", v.chassis, v.bodyName());
    if (field == 2) snprintf(label, sizeof label, "%s", v.model);
    if (field == 3) snprintf(label, sizeof label, "%d", year);
}
} // namespace bm
