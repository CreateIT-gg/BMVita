#pragma once
#include <stdint.h>

namespace bm {
using Color = uint32_t;
constexpr int W = 960, H = 544;
constexpr Color rgb(unsigned c) {
    return 0xff000000 | (c & 0xff00) | ((c & 0xff) << 16) | (c >> 16);
}
Color mix(Color a, Color b, int alpha);
enum Align { LeftEdge, Center, RightEdge };
enum Face { Sans, Display };

// All primitives use the Vita's native ABGR8888 framebuffer format.
class Paint {
  public:
    bool init();
    void close();
    uint32_t* pixels = nullptr;
    void pixel(int x, int y, Color c, int alpha = 255);
    void rect(int x, int y, int w, int h, Color c);
    void box(int x, int y, int w, int h, int radius, Color top, Color bottom);
    void line(float x, float y, float x2, float y2, float width, Color c, int alpha = 255);
    void disc(float cx, float cy, float radius, Color color);
    // Soft radial falloff for highlights on the black background.
    void glow(float cx, float cy, float radius, Color color, int alpha);
    // Scale rows toward black, 256 leaves them unchanged.
    void dim(int top, int bottom, int level);
    void ring(int cx, int cy, float r, float width, Color c, int alpha = 255);
    void label(int x, int cy, int size, const char* str, Color c, Align a = LeftEdge,
               Face face = Sans, int tracking = 0, int maxWidth = 0);
    int measure(int size, const char* str, Face face = Sans, int tracking = 0);
};
} // namespace bm
