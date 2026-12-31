#include "dashboard.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace bm {
namespace {
int wrap(int i, int n) {
    return (i % n + n) % n;
}
} // namespace

void Dashboard::loadArt(int index) {
    if (previewIndex == index && artLoaded) return;
    const auto& v = vehicle(index);
#ifdef __vita__
    FILE* f = fopen("app0:assets/cars.bin", "rb");
#else
    FILE* f = fopen("assets/cars.bin", "rb");
#endif
    artLoaded = false;
    if (!f) return;
    // Shared sky first, then this drawing's own rows.
    constexpr size_t shared = 320 * sharedRows, own = sizeof art / sizeof *art - shared;
    const long offset = static_cast<long>((shared + v.art() * own) * sizeof *art);
    artLoaded = fread(art, sizeof *art, shared, f) == shared && fseek(f, offset, SEEK_SET) == 0 &&
                fread(art + shared, sizeof *art, own, f) == own;
    fclose(f);
    if (!artLoaded) return;
    // The atlas's fourth byte contains the fraction of each pixel belonging
    // to painted bodywork. Preserve glass, lighting and metal highlights.
    const Color color = rgb(v.paint());
    for (auto& pixel : art) {
        const unsigned weight = pixel >> 24;
        Color painted = 0xff000000u;
        for (int bits = 0; bits < 24; bits += 8) {
            const unsigned base = (pixel >> bits) & 255u;
            const unsigned add = (((color >> bits) & 255u) * weight + 127) / 255;
            painted |= std::min(255u, base + add) << bits;
        }
        pixel = painted;
    }
    previewIndex = index;
}
void Dashboard::openCar() {
    screen = EditCar;
    field = 0;
    pick = {current, cfg.year};
    message = nullptr;
    loadArt(current);
}
void Dashboard::openShift() {
    shiftOrigin = screen;
    screen = Shift;
    editLimit = cfg.rpmLimit;
    editMode = cfg.shift;
    shiftRow = 0;
    message = nullptr;
}

void Dashboard::selectCar() {
    char key[64];
    pick.car().key(key);
    const bool different = current != pick.index || pick.year != cfg.year;
    if (!cfg.selectVehicle(path, key, pick.year)) {
        toast("Could not save vehicle");
        return;
    }
    if (different) {
        // No history or sensor sample crosses the model boundary.
        transport.changeVehicle(data);
        for (auto& s : series)
            s.clear();
        sampled = false;
        for (int i = 0; i < COUNT; i++)
            motion.level[i] = motion.high[i] = motion.low[i] = NAN;
        motion.needle = NAN;
    }
    current = pick.index;
    loadArt(current);
    dirty = false;
    cachedDial = -1;
    cursor = cfg.slots[0];
    screen = Setup;
    toast("Dashboard loaded");
}

void Dashboard::carInput(Input in) {
    auto key = in.pressed;
    const int x = in.x, y = in.y;
    if (screen == List) {
        if (key & Circle) {
            pick = prior;
            screen = EditCar;
            loadArt(pick.index);
            return;
        }
        int delta = bool(key & (Down | Right)) - bool(key & (Up | Left)) +
                    5 * (bool(key & R) - bool(key & L));
        if (x >= 26 && x < 578 && y >= 123 && y < 459) {
            const int item = (y - 123) / 48;
            const int count = pick.options(field);
            const int start = 3 - std::min(3, (count - 1) / 2);
            if (item >= start && item < start + count) {
                delta = item - 3;
                key |= Cross;
            }
        }
        if (delta) {
            pick.step(field, delta);
            loadArt(pick.index);
        }
        if (key & Cross) {
            screen = EditCar;
            field++;
        }
        return;
    }
    if (key & Circle) {
        screen = Setup;
        loadArt(current);
        return;
    }
    if (key & Start) {
        selectCar();
        return;
    }
    field = wrap(field + bool(key & Down) - bool(key & Up), 5);
    int step = bool(key & Right) - bool(key & Left);
    if (x >= 28 && x < 575 && y >= fieldStart && y < fieldStart + 4 * fieldStep) {
        field = (y - fieldStart) / fieldStep;
        if (x < 89)
            step = -1;
        else if (x >= 510)
            step = 1;
        else
            key |= Cross;
    }
    if (x >= 28 && x < 575 && y >= 378 && y < 460) {
        selectCar();
        return;
    }
    if (int jump = bool(key & R) - bool(key & L)) {
        field = 1;
        step = jump;
    }
    if (step && field < 4) {
        pick.step(field, step);
        loadArt(pick.index);
    }
    if (key & Cross) {
        if (field == 4)
            selectCar();
        else {
            prior = pick;
            screen = List;
        }
    }
}

void Dashboard::shiftInput(Input in) {
    auto k = in.pressed;
    const int x = in.x, y = in.y;
    if (k & Circle) {
        screen = shiftOrigin;
        return;
    }
    shiftRow = wrap(shiftRow + bool(k & Down) - bool(k & Up), 4);
    int direction = bool(k & Right) - bool(k & Left);
    if (x >= 32 && x < 572) {
        if (y >= 139 && y < 240) {
            shiftRow = 0;
            direction = x < 302 ? -1 : 1;
        }
        if (y >= 251 && y < 320) {
            shiftRow = 1;
            editMode = std::min(2, (x - 32) / 180);
        }
        if (y >= 327 && y < 376) {
            shiftRow = 2;
            k |= Cross;
        }
        if (y >= 388 && y < 458) {
            shiftRow = 3;
            k |= Cross;
        }
    }
    const int jump = bool(k & R) - bool(k & L);
    if (jump) shiftRow = 0;
    if (shiftRow == 0 && (direction || jump)) {
        const int base = editLimit ? editLimit : car().referenceRpm(cfg.year);
        editLimit = base ? std::clamp(base + direction * 50 + jump * 500, 2000, 12000) : 2000;
    }
    if (shiftRow == 1 && direction) editMode = wrap(editMode + direction, 3);
    if ((k & Start) || ((k & Cross) && shiftRow == 3)) {
        Settings updated = cfg;
        updated.rpmLimit = editLimit;
        updated.shift = editMode;
        if (path && !updated.save(path)) {
            toast("Could not save shift light");
            return;
        }
        cfg = updated;
        dirty = false;
        cachedDial = -1;
        screen = shiftOrigin;
        toast("Shift light saved");
    } else if (k & Cross) {
        // Restoring drops the custom value, then offers Save like any other
        // edit. Cross on the mode skips past it so it is never hit by accident.
        if (shiftRow == 2) editLimit = 0;
        shiftRow = shiftRow == 0 ? 1 : 3;
    }
}
} // namespace bm
