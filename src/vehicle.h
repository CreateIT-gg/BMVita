#pragma once

namespace bm {
// Body indices are the on-disk order of the Garage illustration atlas.
enum class Body {
    Mini3,
    Mini5,
    Clubman,
    Countryman,
    MiniCabrio,
    Sedan,
    LongSedan,
    Touring,
    GT,
    Coupe,
    GranCoupe,
    Convertible,
    Hatch3,
    Hatch5,
    MPV,
    SUV,
    SportSUV,
    MPerformance,
    Count
};

struct Vehicle {
    const char* make;
    const char* chassis;
    const char* model;
    int first, last;
    Body body;
    int factoryRpm;
    void key(char (&out)[64]) const;
    bool includes(int year) const { return year >= first && year <= last; }
    unsigned paint() const;
    const char* bodyName() const;
    int referenceRpm(int year) const;
};

int vehicleCount();
const Vehicle& vehicle(int i);
int findVehicle(const char* key);
int defaultVehicle();

struct Selection {
    int index = 0, year = 2019;
    const Vehicle& car() const { return vehicle(index); }
    // 0 manufacturer, 1 chassis, 2 model, 3 model year.
    void step(int field, int delta);
    int options(int field) const;
    void format(int field, char (&label)[64]) const;
};
} // namespace bm
