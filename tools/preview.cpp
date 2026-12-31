#include "dashboard.h"
#include "paint.h"

#include <SDL.h>
#include <cstdio>

namespace {

bm::Dashboard dashboard;
uint32_t pixels[bm::W * bm::H];

uint32_t button(SDL_Keycode key) {
    switch (key) {
    case SDLK_LEFT:
        return bm::Left;
    case SDLK_RIGHT:
        return bm::Right;
    case SDLK_UP:
        return bm::Up;
    case SDLK_DOWN:
        return bm::Down;
    case SDLK_x:
        return bm::Cross;
    case SDLK_o:
        return bm::Circle;
    case SDLK_s:
        return bm::Square;
    case SDLK_t:
        return bm::Triangle;
    case SDLK_q:
        return bm::L;
    case SDLK_e:
        return bm::R;
    case SDLK_KP_ENTER:
    case SDLK_RETURN:
        return bm::Start;
    case SDLK_BACKSPACE:
        return bm::Select;
    default:
        return 0;
    }
}

bool poll(bm::Input& input) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) return false;
        if (event.type == SDL_KEYDOWN) {
            const auto key = event.key.keysym.sym;
            if (key == SDLK_ESCAPE) return false;
            const auto bit = button(key);
            if (!event.key.repeat || (bit & (bm::Left | bm::Right | bm::Up | bm::Down)))
                input.pressed |= bit;
        }
        // SDL's logical renderer scales clicks into Vita coordinates.
        if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT &&
            event.button.x >= 0 && event.button.x < bm::W && event.button.y >= 0 &&
            event.button.y < bm::H) {
            input.x = event.button.x;
            input.y = event.button.y;
        }
    }
    const auto* held = SDL_GetKeyboardState(nullptr);
    if (held[SDL_SCANCODE_SPACE])
        input.throttle = 1.f;
    else if (held[SDL_SCANCODE_Z])
        input.throttle = 0.f;
    return true;
}

int sdlError() {
    std::fprintf(stderr, "BMVita preview failed. SDL reported %s\n", SDL_GetError());
    return 1;
}

int run(SDL_Renderer* renderer, SDL_Texture* screen) {
    std::puts("BMVita desktop preview\n"
              "  Arrows     D-pad             Left click    Touch\n"
              "  X O S T    Cross Circle Square Triangle\n"
              "  Q E        L R               Return        Start\n"
              "  Backspace  Select            Escape        Quit\n"
              "  Hold Space for full throttle or Z for idle. Release for automatic demo.");
    std::fflush(stdout);
    const auto start = SDL_GetTicks();
    for (;;) {
        const auto now = SDL_GetTicks();
        bm::Input input{};
        if (!poll(input) || !dashboard.frame(now - start, input, pixels)) return 0;
        if (SDL_UpdateTexture(screen, nullptr, pixels, bm::W * sizeof(*pixels)) < 0 ||
            SDL_RenderClear(renderer) < 0 || SDL_RenderCopy(renderer, screen, nullptr, nullptr) < 0)
            return sdlError();
        SDL_RenderPresent(renderer);
        const auto elapsed = SDL_GetTicks() - now;
        if (elapsed < 33) SDL_Delay(33 - elapsed);
    }
}

} // namespace

int main(int, char**) {
    if (SDL_Init(SDL_INIT_VIDEO) < 0) return sdlError();
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* screen = nullptr;
    const auto flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    if (SDL_CreateWindowAndRenderer(bm::W, bm::H, flags, &window, &renderer) == 0 &&
        SDL_RenderSetLogicalSize(renderer, bm::W, bm::H) == 0) {
        SDL_SetWindowTitle(window, "BMVita | Desktop preview");
        screen = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STREAMING,
                                   bm::W, bm::H);
    }
    int result = 1;
    if (!screen) {
        result = sdlError();
    } else if (!dashboard.init(nullptr, bm::Launch::Simulator)) {
        std::fputs("BMVita dashboard initialization failed.\n", stderr);
    } else {
        result = run(renderer, screen);
        dashboard.shutdown();
    }
    if (screen) SDL_DestroyTexture(screen);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
    return result;
}
