#include "util/AppDir.h"
#include <SDL3/SDL.h>
#include <cstdlib>

std::filesystem::path ExeDir() {
    const char* base = SDL_GetBasePath();
    return base ? std::filesystem::path(base) : std::filesystem::current_path();
}

std::filesystem::path AppDir() {
#ifndef _WIN32
    if (const char* image = std::getenv("APPIMAGE"); image && *image) {
        const auto parent = std::filesystem::path(image).parent_path();
        if (!parent.empty()) return parent;
    }
#endif
    return ExeDir();
}
