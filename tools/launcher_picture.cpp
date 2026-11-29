#include "launcher_picture.hpp"

#include "text_paths.hpp"

#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

// Only what the launcher reads with it, and from memory: the file is read
// with the standard library, which takes any path the system can name.
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#endif
#include "third_party/stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace moderngekko::frontend
{
SDL_Surface* LoadPictureFile(const std::filesystem::path& path)
{
  std::string extension = text::PathText(path.extension());
  for (char& c : extension)
    c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
  if (extension == ".png")
  {
    SDL_Surface* surface = SDL_LoadPNG(text::PathText(path).c_str());
    if (!surface)
      return nullptr;
    SDL_Surface* rgba = SDL_ConvertSurface(surface, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(surface);
    return rgba;
  }
  std::ifstream file(path, std::ios::binary);
  if (!file)
  {
    SDL_SetError("can't open %s", text::PathText(path).c_str());
    return nullptr;
  }
  const std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)),
                                         std::istreambuf_iterator<char>());
  int width = 0;
  int height = 0;
  int channels = 0;
  stbi_uc* pixels = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &width,
                                          &height, &channels, 4);
  if (!pixels)
  {
    SDL_SetError("%s: %s", text::PathText(path).c_str(), stbi_failure_reason());
    return nullptr;
  }
  SDL_Surface* surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
  if (surface)
  {
    for (int y = 0; y < height; ++y)
      std::memcpy(static_cast<unsigned char*>(surface->pixels) +
                      static_cast<std::ptrdiff_t>(y) * surface->pitch,
                  pixels + static_cast<std::ptrdiff_t>(y) * width * 4,
                  static_cast<std::size_t>(width) * 4);
  }
  stbi_image_free(pixels);
  return surface;
}
}  // namespace moderngekko::frontend
