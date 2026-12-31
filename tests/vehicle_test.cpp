#include "vehicle.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>

using namespace bm;

#define CHECK(expr)                                                                                \
    do {                                                                                           \
        if (!(expr)) {                                                                             \
            std::fprintf(stderr, "vehicle_test:%d failed: %s\n", __LINE__, #expr);                 \
            std::abort();                                                                          \
        }                                                                                          \
    } while (false)

namespace {

std::string label(const Selection& pick, int field) {
    char value[64];
    pick.format(field, value);
    return value;
}

void defaultsAndLimits() {
    Selection pick;
    CHECK(pick.index == defaultVehicle());
    CHECK(pick.index == findVehicle("MINI-F54-Cooper_S"));
    CHECK(pick.car().body == Body::Clubman);
    CHECK(pick.year == 2019 && pick.car().referenceRpm(pick.year) == 6500);
    CHECK(pick.car().referenceRpm(2015) == 0);
    CHECK(pick.car().referenceRpm(2016) == 6500);
    pick.step(3, 1);
    CHECK(pick.year == 2020 && pick.car().referenceRpm(pick.year) == 0);
    CHECK(findVehicle("") == -1 && findVehicle("MINI-F54-unknown") == -1);
    CHECK(&vehicle(-1) == &vehicle(0) && &vehicle(vehicleCount()) == &vehicle(0));

    pick = {findVehicle("BMW-F87-M2"), 2015};
    CHECK(pick.index >= 0 && pick.car().body == Body::MPerformance);
    CHECK(pick.car().referenceRpm(2015) == 7000);
    pick.step(2, 1);
    CHECK(pick.index == findVehicle("BMW-F87-M2_Competition"));
    CHECK(pick.year == 2018 && pick.car().referenceRpm(2018) == 7600);
    pick.step(3, -1);
    CHECK(pick.year == 2021);
    pick.step(2, -1);
    CHECK(pick.year == 2018 && label(pick, 2) == "M2");
}

void catalogue() {
    std::set<std::string> keys;
    std::set<Body> bodies;
    std::string previousMake, previousChassis;
    for (int i = 0; i < vehicleCount(); ++i) {
        const auto& car = vehicle(i);
        if (previousMake != car.make) {
            CHECK(previousMake.empty() ? std::string(car.make) == "MINI"
                                       : previousMake == "MINI" && std::string(car.make) == "BMW");
            previousMake = car.make;
            previousChassis.clear();
        }
        CHECK(*car.chassis == 'F' && previousChassis <= car.chassis);
        previousChassis = car.chassis;
        CHECK(*car.model && car.first <= car.last);
        CHECK(!car.includes(car.first - 1) && !car.includes(car.last + 1));
        CHECK(car.body >= Body::Mini3 && car.body < Body::Count);
        CHECK(*car.bodyName() && car.paint() <= 0xffffffu);
        bodies.insert(car.body);

        char key[64];
        car.key(key);
        std::string expected = std::string(car.make) + "-" + car.chassis + "-" + car.model;
        for (char& c : expected)
            if (c != '-' && !std::isalnum(static_cast<unsigned char>(c))) c = '_';
        CHECK(expected == key && findVehicle(key) == i);
        // Preset keys must also be distinct on case-insensitive filesystems.
        for (char& c : expected)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        CHECK(keys.insert(expected).second);
    }
    CHECK(previousMake == "BMW");
    CHECK(bodies.size() == static_cast<size_t>(Body::Count));
}

// Walk the picker itself in both directions without jumping to known indices.
void browse(int direction) {
    std::set<int> seen;
    Selection make;
    CHECK(make.options(0) == 2);
    for (int m = 0; m < 2; ++m) {
        CHECK(label(make, 0) == (m == 0 ? "MINI" : "BMW"));
        Selection chassis = make;
        const int chassisCount = make.options(1);
        CHECK(chassisCount >= (m == 0 ? 8 : 51));
        for (int c = 0; c < chassisCount; ++c) {
            CHECK(label(chassis, 0) == label(make, 0));
            Selection trim = chassis;
            const int trimCount = chassis.options(2);
            for (int t = 0; t < trimCount; ++t) {
                CHECK(seen.insert(trim.index).second);
                const auto& car = trim.car();
                CHECK(label(trim, 0) == label(make, 0));
                // F04 has both standard and long sedans under the same code.
                CHECK(std::string(car.chassis) == chassis.car().chassis);
                CHECK(label(trim, 1).find(car.chassis) == 0);
                CHECK(label(trim, 1).find(car.bodyName()) != std::string::npos);
                CHECK(label(trim, 2) == car.model && car.includes(trim.year));
                const int years = car.last - car.first + 1;
                CHECK(trim.options(3) == years);
                Selection year = trim;
                for (int y = 0; y < years; ++y) {
                    CHECK(year.index == trim.index && car.includes(year.year));
                    CHECK(label(year, 3) == std::to_string(year.year));
                    int expected = year.year + direction;
                    if (expected < car.first) expected = car.last;
                    if (expected > car.last) expected = car.first;
                    year.step(3, direction);
                    CHECK(year.year == expected);
                }
                CHECK(year.year == trim.year);
                year.step(3, -direction * years * 2);
                CHECK(year.year == trim.year);
                const int before = trim.year;
                trim.step(2, direction);
                CHECK(trim.year == std::clamp(before, trim.car().first, trim.car().last));
            }
            CHECK(trim.index == chassis.index);
            chassis.step(1, direction);
        }
        CHECK(chassis.index == make.index);
        make.step(0, direction);
    }
    CHECK(make.index == defaultVehicle());
    CHECK(static_cast<int>(seen.size()) == vehicleCount());
}

// Each model has a drawing of its own chassis, and no drawing is left unused.
void artwork() {
    std::set<int> used;
    for (int i = 0; i < vehicleCount(); ++i) {
        const auto& car = vehicle(i);
        const int art = car.art();
        CHECK(art >= 0 && art < artworkCount());
        CHECK(std::string(bm::artwork(art).chassis) == car.chassis);
        CHECK(std::string(car.model).find(bm::artwork(art).trim) != std::string::npos);
        used.insert(art);
    }
    CHECK(static_cast<int>(used.size()) == artworkCount());
}

} // namespace

int main() {
    defaultsAndLimits();
    catalogue();
    artwork();
    browse(1);
    browse(-1);
    std::printf("Vehicle catalogue and picker passed for %d models.\n", vehicleCount());
}
