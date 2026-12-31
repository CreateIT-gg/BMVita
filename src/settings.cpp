#include "settings.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>

namespace bm {
namespace {

constexpr size_t capacity = 128;
constexpr size_t pathSize = 512;
constexpr int currentVersion = 2;
static_assert(COUNT <= 10, "Settings v1 and v2 use single-digit gauge IDs");

bool valid(const Settings& s) {
    if (s.theme < 0 || s.theme > 4 || s.layout < 0 || s.layout > 2) return false;
    for (int octet : s.ip)
        if (octet < 0 || octet > 255) return false;
    bool seen[COUNT]{};
    for (Gauge g : s.slots) {
        if (g < BOOST || g >= COUNT || seen[g]) return false;
        seen[g] = true;
    }
    return true;
}

int encode(const Settings& s, char* text, int version = currentVersion) {
    const char* startup = version == 1 ? "" : (s.autoStart ? "autoStart=1\n" : "autoStart=0\n");
    return std::snprintf(text, capacity,
                         "version=%d\ntheme=%d\nlayout=%d\nmetric=%d\nbars=%d\nmanual=%d\n"
                         "ip=%d.%d.%d.%d\nslots=%d,%d,%d,%d,%d\n%s",
                         version, s.theme, s.layout, s.metric, s.bars, s.manual, s.ip[0], s.ip[1],
                         s.ip[2], s.ip[3], s.slots[0], s.slots[1], s.slots[2], s.slots[3],
                         s.slots[4], startup);
}

enum class Record { Missing, Invalid, Valid, Error };

Record readFile(const char* path, Settings& result) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return errno == ENOENT ? Record::Missing : Record::Error;
    char text[capacity]{};
    const size_t size = std::fread(text, 1, capacity, f);
    const bool error = std::ferror(f);
    if (std::fclose(f) || error) return Record::Error;
    if (!size || size == capacity) return Record::Invalid;

    Settings s;
    int version = 0, metric, bars, manual, slots[5], autoStart = 1;
    const int fields = std::sscanf(
        text,
        "version=%1d\ntheme=%1d\nlayout=%1d\nmetric=%1d\nbars=%1d\nmanual=%1d\n"
        "ip=%3d.%3d.%3d.%3d\nslots=%1d,%1d,%1d,%1d,%1d\nautoStart=%1d",
        &version, &s.theme, &s.layout, &metric, &bars, &manual, &s.ip[0], &s.ip[1], &s.ip[2],
        &s.ip[3], &slots[0], &slots[1], &slots[2], &slots[3], &slots[4], &autoStart);
    if (!(version == 1 && fields == 15) && !(version == currentVersion && fields == 16))
        return Record::Invalid;
    s.metric = metric != 0;
    s.bars = bars != 0;
    s.manual = manual != 0;
    s.autoStart = autoStart != 0;
    for (int i = 0; i < 5; ++i)
        s.slots[i] = static_cast<Gauge>(slots[i]);

    // Reject noncanonical booleans, missing final newline, trailing bytes and
    // embedded NULs. Never partially apply a truncated or newer record.
    char canonical[capacity];
    if (!valid(s) || encode(s, canonical, version) != static_cast<int>(size) ||
        std::memcmp(text, canonical, size))
        return Record::Invalid;
    result = s;
    return Record::Valid;
}

bool usable(const char* path) {
    return path && *path && std::strlen(path) + sizeof(".bak") <= pathSize;
}

bool discard(const char* path) {
    return unlink(path) == 0 || errno == ENOENT;
}

bool stage(const char* tmp, const Settings& s) {
    char text[capacity];
    const int n = encode(s, text);
    if (n <= 0 || n >= static_cast<int>(capacity) || !discard(tmp)) return false;
    const int fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (fd < 0) return false;
    const bool ok = write(fd, text, n) == n && fsync(fd) == 0;
    if (close(fd) == 0 && ok) return true;
    unlink(tmp);
    return false;
}

} // namespace

bool Settings::load(const char* path) {
    if (!usable(path)) return false;
    if (readFile(path, *this) == Record::Valid) return true;
    char backup[pathSize];
    std::snprintf(backup, sizeof backup, "%s.bak", path);
    return readFile(backup, *this) == Record::Valid;
}

bool Settings::save(const char* path) const {
    if (!usable(path) || !valid(*this)) return false;
    char tmp[pathSize], backup[pathSize];
    std::snprintf(tmp, sizeof tmp, "%s.tmp", path);
    std::snprintf(backup, sizeof backup, "%s.bak", path);

    Settings old;
    const Record current = readFile(path, old);
    if (current == Record::Error || !stage(tmp, *this)) return false;

    // The Vita filesystem may reject renaming over an existing file. Keep a
    // valid generation at the primary or backup path through each rename.
    if (current == Record::Valid) {
        if (!discard(backup) || std::rename(path, backup)) {
            unlink(tmp);
            return false;
        }
    } else if (current == Record::Invalid && !discard(path)) {
        unlink(tmp);
        return false;
    }

    if (std::rename(tmp, path) == 0) return true;
    if (current == Record::Valid) std::rename(backup, path);
    unlink(tmp);
    return false;
}

} // namespace bm
