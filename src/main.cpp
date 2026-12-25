#include <SDL.h>

#include <cstdio>
#include <cstring>
#include <exception>

#include "App.h"

int main(int argc, char** argv) {
    bc::App::Config cfg;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--help") || !std::strcmp(argv[i], "-h")) {
            std::puts("Bulls & Cows\n\nUsage: bullscows [--size WxH]\n  F11 / Alt+Enter toggles fullscreen, Esc pauses.");
            return 0;
        }
        if (!std::strcmp(argv[i], "--size") && i + 1 < argc) {
            int w = 0, h = 0;
            if (std::sscanf(argv[++i], "%dx%d", &w, &h) == 2 && w >= 640 && h >= 480) { cfg.width = w; cfg.height = h; }
            else { std::fprintf(stderr, "Invalid --size (minimum 640x480)\n"); return 2; }
        }
    }
    SDL_SetMainReady();
    try {
        bc::App app(cfg);
        return app.run();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Fatal error: %s\n", e.what());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Bulls & Cows", e.what(), nullptr);
        return 1;
    }
}
