#include "settings.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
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
           std::equal(std::begin(a.slots), std::end(a.slots), b.slots);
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

} // namespace

int main() {
    char dir[] = "/tmp/bmvita-settings-XXXXXX";
    CHECK(mkdtemp(dir));
    const auto primary = std::string(dir) + "/settings.ini";
    const auto backup = primary + ".bak", tmp = primary + ".tmp";
    const char* path = primary.c_str();
    const Settings defaults;
    const Settings custom{
        4,    2, true, true, true, {169, 254, 0, 255}, {LONG_TRIM, LOAD, SHORT_TRIM, LAMBDA, RAIL},
        false};
    Settings loaded;
    CHECK(!loaded.load(path) && loaded.autoStart);
    CHECK(!loaded.load(nullptr) && !loaded.save(""));
    CHECK(!loaded.save(std::string(600, 'a').c_str()));
    CHECK(custom.save(path));
    CHECK(loaded.load(path) && same(loaded, custom));
    const auto record = readFile(path);
    CHECK(record.find("version=2\n") == 0);
    CHECK(record.find("autoStart=0\n") != std::string::npos);
    CHECK(record.find("live") == std::string::npos);

    // Invalid saves leave a good record in place.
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
    CHECK(readFile(path) == record);

    // Reject every torn write, unexpected data and fields outside their ranges.
    loaded = defaults;
    auto reject = [&](const std::string& bytes) {
        writeFile(path, bytes);
        CHECK(!loaded.load(path) && same(loaded, defaults));
    };
    for (size_t i = 0; i < record.size(); ++i)
        reject(record.substr(0, i));
    reject(record + "live=1\n");
    reject(record + '\0');
    reject(std::string(4000, '1'));
    auto mutate = [&](const std::string& key, const std::string& value) {
        auto data = record;
        const size_t pos = data.find(key) + key.size();
        reject(data.replace(pos, data.find('\n', pos) - pos, value));
    };
    mutate("version=", "1");
    mutate("version=", "3");
    mutate("theme=", "5");
    mutate("layout=", "3");
    mutate("metric=", "9");
    mutate("ip=", "192.168.1.256");
    mutate("slots=", "1,2,3,4,2");
    mutate("autoStart=", "2");
    mutate("autoStart=", "01");
    reject(record + "autoStart=1\n");

    // A complete v1 record migrates on the next save and remains available
    // for rollback until another valid generation replaces the backup.
    const std::string legacy = "version=1\ntheme=4\nlayout=2\nmetric=1\nbars=1\nmanual=1\n"
                               "ip=169.254.0.255\nslots=9,5,8,7,6\n";
    for (size_t i = 0; i < legacy.size(); ++i)
        reject(legacy.substr(0, i));
    reject(legacy + "autoStart=0\n");
    writeFile(path, legacy);
    Settings migrated = custom;
    migrated.autoStart = true;
    loaded = custom;
    CHECK(loaded.load(path) && same(loaded, migrated));
    CHECK(readFile(path) == legacy);
    CHECK(loaded.save(path));
    CHECK(readFile(backup.c_str()) == legacy);
    const auto upgraded = readFile(path);
    CHECK(upgraded.find("version=2\n") == 0);
    CHECK(upgraded.find("autoStart=1\n") != std::string::npos);
    loaded = custom;
    CHECK(loaded.load(path) && same(loaded, migrated));
    writeFile(path, upgraded.substr(0, upgraded.find("autoStart=")));
    loaded = custom;
    CHECK(loaded.load(path) && same(loaded, migrated));

    // A failed staging write cannot damage the active record.
    CHECK(defaults.save(path));
    CHECK(mkdir(tmp.c_str(), 0700) == 0);
    CHECK(!custom.save(path));
    CHECK(loaded.load(path) && same(loaded, defaults));
    CHECK(rmdir(tmp.c_str()) == 0);

    // Recover from an interrupted rename and preserve a known good backup
    // through consecutive saves over damaged primaries.
    CHECK(custom.save(path));
    CHECK(loaded.load(path) && same(loaded, custom));
    CHECK(unlink(path) == 0);
    writeFile(tmp, "incomplete");
    CHECK(loaded.load(path) && same(loaded, defaults));
    CHECK(custom.save(path));
    writeFile(path, "bad");
    CHECK(loaded.load(path) && same(loaded, defaults));
    CHECK(custom.save(path));
    writeFile(path, "bad");
    CHECK(loaded.load(path) && same(loaded, defaults));
    CHECK(custom.save(path) && defaults.save(path));
    writeFile(path, "bad");
    CHECK(loaded.load(path) && same(loaded, custom));
    CHECK(unlink(path) == 0 && unlink(backup.c_str()) == 0);
    CHECK(rmdir(dir) == 0);
    std::puts("settings tests passed");
}
