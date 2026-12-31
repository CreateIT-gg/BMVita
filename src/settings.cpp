#include "settings.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <string>
#include <string_view>
#include <unistd.h>
#include <vector>

namespace bm {
namespace {

// One file and one backup across all models. The first profile is active.
// The header owns the connection preferences and selected model year.
constexpr int maxProfiles = 2048;
constexpr size_t maxBytes = 256 * (maxProfiles + 1);
constexpr size_t pathSize = 512;
using Profiles = std::vector<Settings>;

bool validKey(const char* key) {
    if (!key || !*key) return false;
    for (size_t i = 0; i < sizeof(Settings::vehicle); ++i) {
        const char c = key[i];
        if (!c) return true;
        if (!(c >= 'A' && c <= 'Z') && !(c >= 'a' && c <= 'z') && !(c >= '0' && c <= '9') &&
            c != '-' && c != '_')
            return false;
    }
    return false;
}

bool valid(const Settings& s) {
    if (!validKey(s.vehicle) || s.year < 1000 || s.year > 9999) return false;
    if (s.rpmLimit && (s.rpmLimit < 2000 || s.rpmLimit > 12000)) return false;
    if (s.shift < 0 || s.shift > 2) return false;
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

// Canonical unsigned decimal only. Limit each number before conversion, require
// every delimiter and reject trailing bytes, including embedded NULs.
struct Reader {
    std::string_view text;

    bool take(std::string_view label) {
        if (text.substr(0, label.size()) != label) return false;
        text.remove_prefix(label.size());
        return true;
    }
    bool number(std::string_view label, int& value, char delimiter = '\n') {
        if (!take(label)) return false;
        const size_t n = text.find(delimiter);
        if (n == 0 || n > 5 || (n > 1 && text[0] == '0')) return false;
        value = 0;
        for (size_t i = 0; i < n; ++i) {
            if (text[i] < '0' || text[i] > '9') return false;
            value = value * 10 + text[i] - '0';
        }
        text.remove_prefix(n + 1);
        return true;
    }
    bool flag(std::string_view label, bool& value) {
        int n;
        if (!number(label, n) || n > 1) return false;
        value = n != 0;
        return true;
    }
    bool connection(Settings& s) {
        return flag("manual=", s.manual) && number("ip=", s.ip[0], '.') &&
               number("", s.ip[1], '.') && number("", s.ip[2], '.') && number("", s.ip[3]);
    }
    bool display(Settings& s) {
        return number("theme=", s.theme) && number("layout=", s.layout) &&
               flag("metric=", s.metric) && flag("bars=", s.bars);
    }
    bool slots(Settings& s, int limit) {
        if (!take("slots=")) return false;
        for (int i = 0; i < 5; ++i) {
            int id;
            if (!number("", id, i == 4 ? '\n' : ',') || id >= limit) return false;
            s.slots[i] = static_cast<Gauge>(id);
        }
        return true;
    }
    bool profile(Settings& s) {
        if (!take("vehicle=")) return false;
        const size_t n = text.find('\n');
        if (!n || n >= sizeof s.vehicle || text.substr(0, n).find('\0') != std::string_view::npos)
            return false;
        std::memcpy(s.vehicle, text.data(), n);
        s.vehicle[n] = '\0';
        text.remove_prefix(n + 1);
        return display(s) && slots(s, COUNT) && number("rpmLimit=", s.rpmLimit) &&
               number("shift=", s.shift) && valid(s);
    }
};

auto findProfile(Profiles& rows, const char* key) {
    return std::find_if(rows.begin(), rows.end(),
                        [key](const Settings& s) { return std::strcmp(s.vehicle, key) == 0; });
}

bool parse(Reader in, Profiles& rows) {
    int version;
    if (!in.number("version=", version)) return false;
    Settings s;
    if (version == 1 || version == 2) {
        // The old single dashboard belongs to the original F54. Preserve it
        // even when the first action after upgrading is choosing another car.
        if (!in.display(s) || !in.connection(s) || !in.slots(s, 10) ||
            (version == 2 && !in.flag("autoStart=", s.autoStart)) || !valid(s))
            return false;
        rows.push_back(s);
    } else {
        int count;
        if (version != 3 || !in.connection(s) || !in.flag("autoStart=", s.autoStart) ||
            !in.number("year=", s.year) || !in.number("profiles=", count) || count < 1 ||
            count > maxProfiles)
            return false;
        rows.reserve(count);
        for (int i = 0; i < count; ++i) {
            if (!in.profile(s) || findProfile(rows, s.vehicle) != rows.end()) return false;
            rows.push_back(s);
        }
    }
    return in.text.empty();
}

enum class Record { Missing, Invalid, Valid, Error };

Record readFile(const char* path, Profiles& rows) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return errno == ENOENT ? Record::Missing : Record::Error;
    std::string text;
    char buf[1024];
    while (text.size() <= maxBytes) {
        const size_t n = std::fread(buf, 1, sizeof buf, f);
        text.append(buf, n);
        if (n < sizeof buf) break;
    }
    const bool error = std::ferror(f);
    if (std::fclose(f) || error) return Record::Error;
    if (text.size() <= maxBytes && parse({text}, rows)) return Record::Valid;
    rows.clear();
    return Record::Invalid;
}

bool usable(const char* path) {
    return path && *path && std::strlen(path) + sizeof(".bak") <= pathSize;
}

bool discard(const char* path) {
    return unlink(path) == 0 || errno == ENOENT;
}

bool stage(const char* tmp, const Profiles& rows) {
    const auto& active = rows.front();
    char buf[256];
    int n =
        std::snprintf(buf, sizeof buf,
                      "version=3\nmanual=%d\nip=%d.%d.%d.%d\nautoStart=%d\nyear=%d\nprofiles=%d\n",
                      active.manual, active.ip[0], active.ip[1], active.ip[2], active.ip[3],
                      active.autoStart, active.year, static_cast<int>(rows.size()));
    if (n <= 0 || n >= static_cast<int>(sizeof buf)) return false;
    std::string text(buf, n);
    for (const Settings& s : rows) {
        n = std::snprintf(buf, sizeof buf,
                          "vehicle=%s\ntheme=%d\nlayout=%d\nmetric=%d\nbars=%d\n"
                          "slots=%d,%d,%d,%d,%d\nrpmLimit=%d\nshift=%d\n",
                          s.vehicle, s.theme, s.layout, s.metric, s.bars, s.slots[0], s.slots[1],
                          s.slots[2], s.slots[3], s.slots[4], s.rpmLimit, s.shift);
        if (n <= 0 || n >= static_cast<int>(sizeof buf)) return false;
        text.append(buf, n);
    }
    if (!discard(tmp)) return false;
    const int fd = open(tmp, O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (fd < 0) return false;
    const bool ok =
        write(fd, text.data(), text.size()) == static_cast<ssize_t>(text.size()) && fsync(fd) == 0;
    if (close(fd) == 0 && ok) return true;
    unlink(tmp);
    return false;
}

bool publish(const char* path, const char* backup, Record current, const Profiles& rows) {
    char tmp[pathSize];
    std::snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (!stage(tmp, rows)) return false;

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

Settings& profile(Profiles& rows, const char* key) {
    auto hit = findProfile(rows, key);
    if (hit != rows.end()) return *hit;
    rows.emplace_back();
    std::strcpy(rows.back().vehicle, key); // validKey bounds every key.
    return rows.back();
}

bool update(const Settings& old, const char* path, const char* key, int year, Settings& result) {
    if (!valid(old) || !validKey(key) || year < 1000 || year > 9999) return false;
    Profiles rows;
    char backup[pathSize];
    Record current = Record::Missing;
    if (path) {
        if (!usable(path)) return false;
        std::snprintf(backup, sizeof backup, "%s.bak", path);
        current = readFile(path, rows);
        if (current == Record::Error) return false;
        if (current != Record::Valid && readFile(backup, rows) == Record::Error) return false;
    }

    // Snapshot even unsaved edits. Selecting a different year of the same model
    // finds this same entry. Never restore an old connection from a profile.
    profile(rows, old.vehicle) = old;
    Settings& active = profile(rows, key);
    if (rows.size() > maxProfiles) return false;
    active.year = year;
    active.manual = old.manual;
    active.autoStart = old.autoStart;
    std::copy(old.ip, old.ip + 4, active.ip);
    std::swap(rows.front(), active);

    if (path && !publish(path, backup, current, rows)) return false;
    result = rows.front();
    return true;
}

} // namespace

bool Settings::load(const char* path) {
    if (!usable(path)) return false;
    Profiles rows;
    if (readFile(path, rows) != Record::Valid) {
        char backup[pathSize];
        std::snprintf(backup, sizeof backup, "%s.bak", path);
        if (readFile(backup, rows) != Record::Valid) return false;
    }
    *this = rows.front();
    return true;
}

bool Settings::save(const char* path) const {
    Settings saved;
    return path && update(*this, path, vehicle, year, saved);
}

bool Settings::selectVehicle(const char* path, const char* key, int selectedYear) {
    return update(*this, path, key, selectedYear, *this);
}

} // namespace bm
