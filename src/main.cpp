#include "dashboard.h"

#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/touch.h>

#include <stdint.h>
#include <string.h>

namespace {

constexpr unsigned width = 960, height = 544;
alignas(64) uint32_t pixels[width * height];
bm::Dashboard dashboard;

struct Binding {
    uint32_t button;
    bm::Key key;
};

constexpr Binding buttons[] = {{SCE_CTRL_LEFT, bm::Left},     {SCE_CTRL_RIGHT, bm::Right},
                               {SCE_CTRL_UP, bm::Up},         {SCE_CTRL_DOWN, bm::Down},
                               {SCE_CTRL_CROSS, bm::Cross},   {SCE_CTRL_CIRCLE, bm::Circle},
                               {SCE_CTRL_SQUARE, bm::Square}, {SCE_CTRL_TRIANGLE, bm::Triangle},
                               {SCE_CTRL_LTRIGGER, bm::L},    {SCE_CTRL_RTRIGGER, bm::R},
                               {SCE_CTRL_START, bm::Start},   {SCE_CTRL_SELECT, bm::Select}};

struct Controls {
    // Ignore the button or touch used to open the LiveArea bubble.
    bool first = true, touching = true;
    uint32_t previous = 0, repeatAt = 0;

    bm::Input read(uint32_t now) {
        bm::Input input{};
        SceCtrlData pad{};
        if (sceCtrlPeekBufferPositive(0, &pad, 1) > 0) {
            if (pad.buttons & SCE_CTRL_INTERCEPTED) {
                first = touching = true;
                return input;
            }

            uint32_t held = 0;
            for (auto binding : buttons)
                if (pad.buttons & binding.button) held |= binding.key;
            if (!first) input.pressed = held & ~previous;

            constexpr uint32_t directions = bm::Left | bm::Right | bm::Up | bm::Down;
            if (first || ((held ^ previous) & directions)) {
                repeatAt = now + 400;
            } else if ((held & directions) && static_cast<int32_t>(now - repeatAt) >= 0) {
                input.repeated = held & directions;
                input.pressed |= input.repeated;
                repeatAt = now + 120;
            }
            first = false;
            previous = held;
            // Center lets the simulator drive itself. Up is full throttle.
            if (pad.ly < 104) input.throttle = 1.f - pad.ly / 208.f;
            if (pad.ly > 151) input.throttle = (255 - pad.ly) / 208.f;
        }

        SceTouchData touch{};
        if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &touch, 1) > 0) {
            if (touch.reportNum && !touching) {
                const auto& point = touch.report[0];
                if (point.x >= 0 && point.x < 1920 && point.y >= 0 && point.y < 1088) {
                    input.x = point.x / 2;
                    input.y = point.y / 2;
                }
            }
            touching = touch.reportNum != 0;
        }
        return input;
    }
};

int run(uint8_t* display, unsigned stride) {
    SceDisplayFrameBuf frame{sizeof(frame), display, width, SCE_DISPLAY_PIXELFORMAT_A8B8G8R8,
                             width,         height};
    Controls controls;
    const auto start = sceKernelGetSystemTimeWide();
    uint32_t previous = 0, powerTick = 0;
    for (unsigned next = 0;; next ^= 1) {
        const int vblank = sceDisplayGetVcount();
        const auto now = static_cast<uint32_t>((sceKernelGetSystemTimeWide() - start) / 1000);
        if (now - previous >= 1000) controls = {}; // Discard held actions on resume.
        previous = now;
        if (now - powerTick >= 10000) {
            sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
            powerTick = now;
        }

        if (!dashboard.frame(now, controls.read(now), pixels)) return 0;
        // Only stream completed images into uncached display memory. Keep all
        // read/modify/write blending on the cached CPU surface.
        frame.base = display + stride * next;
        memcpy(frame.base, pixels, sizeof(pixels));
        if (sceDisplaySetFrameBuf(&frame, SCE_DISPLAY_SETBUF_NEXTFRAME) < 0) return 1;
        // Target 30 Hz without adding another full frame of delay on slow draws.
        const unsigned periods = sceDisplayGetVcount() == vblank ? 2 : 1;
        if (sceDisplayWaitVblankStartMulti(periods) < 0) return 1;
    }
}

} // namespace

int main() {
    constexpr unsigned alignment = 256 * 1024; // CDRAM block granularity
    constexpr unsigned stride = (sizeof(pixels) + alignment - 1) & ~(alignment - 1);
    const SceUID block = sceKernelAllocMemBlock(
        "BMVita display", SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW, 2 * stride, nullptr);
    if (block < 0) return 1;
    void* display = nullptr;
    if (sceKernelGetMemBlockBase(block, &display) < 0) {
        sceKernelFreeMemBlock(block);
        return 1;
    }

    sceIoMkdir("ux0:data", 0777);
    sceIoMkdir("ux0:data/BMVita", 0777);
    int result = 1;
    if (dashboard.init()) {
        sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
        sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
        result = run(static_cast<uint8_t*>(display), stride);
        sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_STOP);
        dashboard.shutdown();
        sceDisplaySetFrameBuf(nullptr, SCE_DISPLAY_SETBUF_NEXTFRAME);
        sceDisplayWaitVblankStart();
    }
    sceKernelFreeMemBlock(block);
    return result;
}
