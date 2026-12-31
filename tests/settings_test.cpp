#include "settings.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

using namespace bm;

#define CHECK(expr)                                                                                \
    do {                                                                                           \
        if (!(expr)) {                                                                             \
            std::fprintf(stderr, "settings_test:%d failed: %s\n", __LINE__, #expr);                \
            std::abort();                                                                          \
        }                                                                                          \
    } while (false)

namespace {

bool same(const Settings& a, const Settings& b) {
    return a.theme == b.theme && a.layout == b.layout && a.metric == b.metric && a.bars == b.bars &&
           a.manual == b.manual && a.autoStart == b.autoStart &&
           std::equal(std::begin(a.ip), std::end(a.ip), b.ip) &&
           std::equal(std::begin(a.slots), std::end(a.slots), b.slots) &&
           std::strcmp(a.vehicle, b.vehicle) == 0 && a.year == b.year && a.rpmLimit == b.rpmLimit &&
           a.shift == b.shift;
}

void writeFile(const std::string& path, const std::string& bytes) {
    std::ofstream file(path, std::ios::binary);
    CHECK(file.write(bytes.data(), bytes.size()));
}

std::string readFile(const char* path) {
    std::ifstream file(path, std::ios::binary);
    CHECK(file);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

const Settings defaults;
const Settings custom{
    4, 2, true, true, true, {169, 254, 0, 255}, {LONG_TRIM, LOAD, SHORT_TRIM, LAMBDA, RAIL}, false};
const std::string v1 = "version=1\ntheme=4\nlayout=2\nmetric=1\nbars=1\nmanual=1\n"
                       "ip=169.254.0.255\nslots=9,5,8,7,6\n";
const std::string v2 = "version=2\ntheme=4\nlayout=2\nmetric=1\nbars=1\nmanual=1\n"
                       "ip=169.254.0.255\nslots=9,5,8,7,6\nautoStart=0\n";
constexpr char other[] = "BMW-F30-330i";

void validation(const char* path) {
    Settings loaded;
    CHECK(!loaded.load(path) && loaded.autoStart && loaded.year == 2019);
    CHECK(std::strcmp(loaded.vehicle, "MINI-F54-Cooper_S") == 0);
    CHECK(!loaded.rpmLimit && loaded.shift == 2);
    CHECK(!loaded.load(nullptr) && !loaded.save(nullptr) && !loaded.save(""));
    CHECK(!loaded.save(std::string(600, 'a').c_str()));
    CHECK(custom.save(path));
    CHECK(loaded.load(path) && same(loaded, custom));
    const auto record = readFile(path);
    CHECK(record.find("version=3\n") == 0);
    CHECK(record.find("autoStart=0\n") != std::string::npos);
    CHECK(record.find("live") == std::string::npos);

    // Invalid saves and selections leave the current settings untouched.
    Settings bad = custom;
    bad.theme = -1;
    CHECK(!bad.save(path));
    bad = custom;
    bad.layout = 3;
    CHECK(!bad.save(path));
    bad = custom;
    bad.ip[0] = 256;
    CHECK(!bad.save(path));
    bad = custom;
    bad.slots[1] = COUNT;
    CHECK(!bad.save(path));
    bad.slots[1] = bad.slots[0];
    CHECK(!bad.save(path));
    bad = custom;
    std::memset(bad.vehicle, 'a', sizeof bad.vehicle);
    CHECK(!bad.save(path));
    bad = custom;
    bad.shift = -1;
    CHECK(!bad.save(path));
    bad = custom;
    bad.rpmLimit = 12001;
    CHECK(!bad.save(path));
    CHECK(!loaded.selectVehicle(path, nullptr, 2020));
    for (const auto* key : {"", ".", "../test", "foo/bar", "a b", "a.b", "a\nb", "ä"})
        CHECK(!loaded.selectVehicle(path, key, 2020));
    CHECK(!loaded.selectVehicle(path, std::string(64, 'a').c_str(), 2020));
    CHECK(!loaded.selectVehicle(path, other, 0));
    CHECK(!loaded.selectVehicle(path, other, 10000));
    CHECK(readFile(path) == record && same(loaded, custom));

    // Reject every torn write, unexpected data and fields outside their ranges.
    loaded = defaults;
    auto reject = [&](const std::string& bytes) {
        writeFile(path, bytes);
        CHECK(!loaded.load(path) && same(loaded, defaults));
    };
    for (const auto* text : {&v1, &v2, &record})
        for (size_t i = 0; i < text->size(); ++i)
            reject(text->substr(0, i));
    reject(v1 + "autoStart=0\n");
    reject(v2.substr(0, v2.find("slots=")) + "slots=10,2,3,4,5\nautoStart=0\n");
    reject(record + "live=1\n");
    reject(record + '\0');
    reject(std::string(600000, '1'));
    auto mutate = [&](const std::string& key, const std::string& value) {
        auto data = record;
        CHECK(data.find(key) != std::string::npos);
        const size_t pos = data.find(key) + key.size();
        reject(data.replace(pos, data.find('\n', pos) - pos, value));
    };
    mutate("version=", "1");
    mutate("version=", "4");
    mutate("theme=", "5");
    mutate("layout=", "3");
    mutate("metric=", "9");
    mutate("ip=", "192.168.1.256");
    mutate("slots=", "1,2,3,4,2");
    mutate("slots=", "1,2,3,4,99");
    mutate("autoStart=", "2");
    mutate("autoStart=", "01");
    mutate("year=", "201");
    mutate("profiles=", "0");
    mutate("profiles=", "99999");
    mutate("vehicle=", "../test");
    mutate("vehicle=", std::string("car\0more", 8));
    mutate("rpmLimit=", "1999");
    mutate("rpmLimit=", "-500");
    mutate("shift=", "3");
    reject(record + "autoStart=1\n");
    CHECK(unlink(path) == 0);
}

void migration(const char* path, const std::string& backup) {
    // A v1 record gains the startup and shift display defaults.
    writeFile(path, v1);
    Settings migrated = custom, loaded = custom;
    migrated.autoStart = true;
    CHECK(loaded.load(path) && same(loaded, migrated));
    CHECK(readFile(path) == v1);
    CHECK(loaded.save(path));
    CHECK(readFile(backup.c_str()) == v1);
    const auto upgraded = readFile(path);
    CHECK(upgraded.find("version=3\n") == 0);
    CHECK(upgraded.find("autoStart=1\n") != std::string::npos);
    loaded = custom;
    CHECK(loaded.load(path) && same(loaded, migrated));
    writeFile(path, upgraded.substr(0, upgraded.find("autoStart=")));
    loaded = custom;
    CHECK(loaded.load(path) && same(loaded, migrated));

    // Switching models before any v3 save must retain an existing v2 F54 dashboard.
    writeFile(path, v2);
    CHECK(loaded.load(path) && same(loaded, custom));
    CHECK(loaded.selectVehicle(path, other, 2017));
    CHECK(readFile(backup.c_str()) == v2);
    Settings next;
    CHECK(next.load(path) && same(next, loaded));
    CHECK(next.theme == defaults.theme && next.layout == defaults.layout);
    CHECK(next.shift == defaults.shift && !next.rpmLimit && !next.metric && !next.bars);
    CHECK(!next.autoStart && next.manual && next.ip[0] == 169);
    CHECK(next.selectVehicle(path, custom.vehicle, 2019) && same(next, custom));
    CHECK(unlink(path) == 0 && unlink(backup.c_str()) == 0);
}

void profiles(const char* path, const std::string& backup, const std::string& tmp) {
    Settings active = custom;
    active.rpmLimit = 2000;
    active.shift = 1;
    active.slots[0] = CATALYST;
    Settings mini = active;
    CHECK(active.selectVehicle(path, other, 2017));
    CHECK(std::strcmp(active.vehicle, other) == 0 && active.year == 2017);
    CHECK(active.slots[0] == BOOST && !active.rpmLimit && active.shift == 2);
    active.theme = 2;
    active.layout = 1;
    active.rpmLimit = 12000;
    active.shift = 0;
    active.slots[0] = RPM;
    active.slots[1] = SPEED;
    active.ip[1] = 20;
    active.autoStart = true;
    active.manual = false;
    const Settings bmw = active;

    // The current model, edits and disk survive a failed switch.
    const auto before = readFile(path);
    CHECK(mkdir(tmp.c_str(), 0700) == 0);
    CHECK(!active.selectVehicle(path, mini.vehicle, 2018));
    CHECK(!active.save(path));
    CHECK(same(active, bmw) && readFile(path) == before);
    CHECK(rmdir(tmp.c_str()) == 0);

    // Globals follow the user across models. Years do not create new dashboards.
    CHECK(active.selectVehicle(path, mini.vehicle, 2018));
    mini.autoStart = true;
    mini.manual = false;
    mini.ip[1] = 20;
    mini.year = 2018;
    CHECK(same(active, mini));
    active.theme = 3;
    CHECK(active.selectVehicle(path, active.vehicle, 2019));
    mini.theme = 3;
    mini.year = 2019;
    CHECK(same(active, mini));
    Settings restart;
    CHECK(restart.load(path) && same(restart, mini));
    CHECK(restart.selectVehicle(path, other, 2017) && same(restart, bmw));
    CHECK(readFile(path).find("profiles=2\n") != std::string::npos);

    // Duplicate profiles or a partial final row invalidate the whole generation.
    const auto good = readFile(path);
    auto duplicate = good;
    duplicate.replace(duplicate.find(mini.vehicle), std::strlen(mini.vehicle), other);
    writeFile(path, duplicate);
    CHECK(restart.load(path) && same(restart, mini));
    writeFile(path, good.substr(0, good.find("vehicle=", good.find("vehicle=") + 1)));
    CHECK(restart.load(path) && same(restart, mini));
    CHECK(restart.selectVehicle(path, other, 2017) && same(restart, bmw));
    CHECK(restart.save(path));
    CHECK(unlink(path) == 0);
    writeFile(tmp, "incomplete");
    CHECK(restart.load(path) && same(restart, bmw));
    CHECK(restart.selectVehicle(path, mini.vehicle, 2019) && same(restart, mini));

    // Maximum-length keys and differently cased keys have independent profiles.
    std::string key(63, 'A');
    CHECK(restart.selectVehicle(path, key.c_str(), 2015));
    restart.shift = 0;
    CHECK(restart.selectVehicle(path, std::string(63, 'a').c_str(), 2015));
    CHECK(restart.shift == 2 && restart.selectVehicle(path, key.c_str(), 2016));
    CHECK(restart.shift == 0 && restart.year == 2016);

    CHECK(unlink(path) == 0 && unlink(backup.c_str()) == 0);
    CHECK(restart.selectVehicle(nullptr, other, 2020));
    CHECK(restart.year == 2020 && std::strcmp(restart.vehicle, other) == 0);
    CHECK(restart.ip[1] == 20 && access(path, F_OK) != 0);
}

void manyProfiles(const char* path, const std::string& backup) {
    // Exercise a larger file than the expected catalogue without hundreds of fsync calls.
    std::string file =
        "version=3\nmanual=0\nip=192.168.16.1\nautoStart=1\nyear=2020\nprofiles=800\n";
    for (int i = 0; i < 800; ++i)
        file += "vehicle=Model_" + std::to_string(i) +
                "\ntheme=1\nlayout=0\nmetric=0\nbars=1\nslots=10,2,5,8,9\nrpmLimit=7000\nshift=1\n";
    writeFile(path, file);
    Settings loaded;
    CHECK(loaded.load(path));
    CHECK(loaded.selectVehicle(path, "Model_799", 2022));
    CHECK(loaded.year == 2022 && loaded.theme == 1 && loaded.rpmLimit == 7000);
    CHECK(readFile(path).find("profiles=800\n") != std::string::npos);
    CHECK(unlink(path) == 0 && unlink(backup.c_str()) == 0);
}
} // namespace

int main() {
    char dir[] = "/tmp/bmvita-settings-XXXXXX";
    CHECK(mkdtemp(dir));
    const auto primary = std::string(dir) + "/settings.ini";
    const auto backup = primary + ".bak", tmp = primary + ".tmp";
    const char* path = primary.c_str();
    validation(path);
    migration(path, backup);
    profiles(path, backup, tmp);
    manyProfiles(path, backup);
    CHECK(rmdir(dir) == 0);
    std::puts("settings tests passed");
}
