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
           a.manual == b.manual && std::equal(std::begin(a.ip), std::end(a.ip), b.ip) &&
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
        4, 2, true, true, true, {169, 254, 0, 255}, {LONG_TRIM, LOAD, SHORT_TRIM, LAMBDA, RAIL}};
    Settings loaded;
    CHECK(!loaded.load(path));
    CHECK(!loaded.load(nullptr) && !loaded.save(""));
    CHECK(!loaded.save(std::string(600, 'a').c_str()));
    CHECK(custom.save(path));
    CHECK(loaded.load(path) && same(loaded, custom));
    const auto record = readFile(path);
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
    mutate("version=", "2");
    mutate("theme=", "5");
    mutate("layout=", "3");
    mutate("metric=", "9");
    mutate("ip=", "192.168.1.256");
    mutate("slots=", "1,2,3,4,2");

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
