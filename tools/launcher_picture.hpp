#pragma once

// Pictures the launcher reads from outside its own Resources (a mod's
// preview, tools/file_mods.hpp): PNG with SDL's own reader, JPEG with
// stb_image (tools/third_party/stb_image.h, in launcher_picture.cpp).

#include <SDL3/SDL.h>

#include <filesystem>

namespace moderngekko::frontend
{
// The picture at path, a .png, .jpg or .jpeg file, as an RGBA surface; null
// when it can't be read (the reason in SDL_GetError()). Free it with
// SDL_DestroySurface.
SDL_Surface* LoadPictureFile(const std::filesystem::path& path);
}  // namespace moderngekko::frontend
