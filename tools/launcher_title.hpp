// The launcher's title screen and the scene behind its pages, from
// Resources/title/ beside the launcher (MODERNGEKKO_LAUNCHER_TITLE_SCREEN;
// layout in launcher_title_layout.hpp). The launcher opens on white with the
// title logo and "PRESS ANY BUTTON"; a press plays the title's sound, the
// logo fades and the camera goes through the scene's layers, each at its own
// depth, to the whole picture. That picture then stays behind the pages: its
// grids keep moving, its layers bob and lean a little with the mouse.
//
// Light enough for integrated graphics: each layer is kept at the size it is
// drawn at (a frame doesn't read the full-size pictures), only its parts that
// show are drawn (a layer that is mostly transparent costs what shows of it),
// and the glass's blur draws the same, a sixteenth of the window.
// Without the folder the launcher opens with its splash and background, as
// before.
#pragma once

#include "launcher_launch.hpp"
#include "launcher_sound.hpp"
#include "launcher_splash.hpp"
#include "launcher_title_layout.hpp"
#include "launcher_ui.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "text_paths.hpp"

namespace moderngekko::frontend::ui
{
class TitleScene
{
public:
  TitleScene() = default;
  TitleScene(const TitleScene&) = delete;
  TitleScene& operator=(const TitleScene&) = delete;
  ~TitleScene() { Unload(); }

  // Resources/title/ beside the launcher. largest_width: the most pixels
  // wide a picture is kept (bigger ones are shrunk as they load).
  // layout_file: the scene's file in that folder; the Netplay lobby draws its
  // own scene, lobby.txt, from the same pictures. sounds: also load the
  // title screen's sounds (the lobby has none).
  bool Load(SDL_Renderer* renderer, const std::filesystem::path& release_directory,
            float largest_width, std::string_view layout_file = "layout.txt",
            bool sounds = true)
  {
    Unload();
    const std::filesystem::path folder = release_directory / "Resources" / "title";
    std::ifstream file(folder / text::TextPath(layout_file));
    if (!file)
      return false;
    const std::optional<TitleLayout> layout = ParseTitleLayout(file);
    if (!layout)
    {
      std::cout << "title: nothing to show in "
                << text::PathText(folder / text::TextPath(layout_file)) << '\n';
      return false;
    }
    m_layout = *layout;
    for (const TitleLayer& layer : m_layout.layers)
    {
      // The logo's layer: where in its picture the logo is (the launch goes
      // to it; the loading screen shows that part).
      const bool logo = layer.launch == TitleLayer::Launch::Logo && m_launch_logo == NO_LAYER;
      LauncherImage image = LoadLauncherImage(renderer, release_directory,
                                              "title/" + layer.picture, "title layer", false,
                                              largest_width, logo, true);
      if (logo && image.texture && image.content_max.x > image.content_min.x &&
          image.content_max.y > image.content_min.y)
      {
        m_launch_logo = m_layers.size();
        m_launch_logo_min = image.content_min;
        m_launch_logo_max = image.content_max;
      }
      m_layers.push_back(image.texture);
      m_tiles.push_back(std::move(image.tiles));
    }
    m_cache.resize(m_layers.size());
    m_logo = LoadLauncherImage(renderer, release_directory, "title/" + m_layout.title,
                               "title logo", false, 0.0f, true);
    if (!m_layers.front() || !m_logo.texture)
    {
      std::cout << "title: its first layer or its logo is missing; opening as before\n";
      Unload();
      return false;
    }
    if (!sounds)
      return true;
    if (!m_layout.sound.empty())
      m_sound = LoadSoundEffect(folder / text::TextPath(m_layout.sound));
    // page.wav and subpage.wav, when there: the launcher plays them as its
    // pages, or a page's sub-pages, change. loading.wav loops while the
    // title screen waits for its press; as a game starts, launch.wav, then
    // loading-game.wav loops while it loads (loading.wav again without it).
    // whatsnew.wav and netplay.wav: PLAY's Y and X; close.wav: a window
    // closing, or going back.
    std::error_code page_error;
    if (std::filesystem::is_regular_file(folder / "page.wav", page_error))
      m_page_sound = LoadSoundEffect(folder / "page.wav");
    if (std::filesystem::is_regular_file(folder / "subpage.wav", page_error))
      m_subpage_sound = LoadSoundEffect(folder / "subpage.wav");
    if (std::filesystem::is_regular_file(folder / "loading.wav", page_error))
      m_loading_sound = LoadSoundEffect(folder / "loading.wav");
    if (std::filesystem::is_regular_file(folder / "launch.wav", page_error))
      m_launch_sound = LoadSoundEffect(folder / "launch.wav");
    if (std::filesystem::is_regular_file(folder / "loading-game.wav", page_error))
      m_game_loading_sound = LoadSoundEffect(folder / "loading-game.wav");
    if (std::filesystem::is_regular_file(folder / "close.wav", page_error))
      m_close_sound = LoadSoundEffect(folder / "close.wav");
    if (std::filesystem::is_regular_file(folder / "whatsnew.wav", page_error))
      m_whats_new_sound = LoadSoundEffect(folder / "whatsnew.wav");
    if (std::filesystem::is_regular_file(folder / "netplay.wav", page_error))
      m_netplay_sound = LoadSoundEffect(folder / "netplay.wav");
    return true;
  }

  void Unload()
  {
    for (SDL_Texture* texture : m_layers)
    {
      if (texture)
        SDL_DestroyTexture(texture);
    }
    m_layers.clear();
    m_tiles.clear();
    m_launch_logo = NO_LAYER;
    if (m_rush)
      SDL_DestroyTexture(m_rush);
    m_rush = nullptr;
    if (m_logo.texture)
      SDL_DestroyTexture(m_logo.texture);
    m_logo = {};
    m_sound.reset();
    m_page_sound.reset();
    m_subpage_sound.reset();
    m_loading_sound.reset();
    m_launch_sound.reset();
    m_game_loading_sound.reset();
    m_close_sound.reset();
    m_whats_new_sound.reset();
    m_netplay_sound.reset();
    for (SDL_Texture*& texture : m_blur)
    {
      if (texture)
        SDL_DestroyTexture(texture);
      texture = nullptr;
    }
    for (LayerCache& cache : m_cache)
    {
      if (cache.texture)
        SDL_DestroyTexture(cache.texture);
    }
    m_cache.clear();
  }

  bool Loaded() const { return !m_layers.empty(); }
  // The pictures' height over their width (the PLAY page places its pill
  // under the scene's tagline with it).
  float PictureAspect() const
  {
    if (m_layout.picture_width > 0.0f && m_layout.picture_height > 0.0f)
      return m_layout.picture_height / m_layout.picture_width;
    float width = 0.0f;
    float height = 0.0f;
    if (m_layers.empty() || !m_layers.front() ||
        !SDL_GetTextureSize(m_layers.front(), &width, &height) || width <= 0.0f)
      return 0.5625f;
    return height / width;
  }
  // The scene blurred, for the glass of the pages (launcher_arcade.hpp);
  // null before the first UpdateBlur().
  SDL_Texture* Blurred() const { return m_blur[BLUR_STEPS - 1]; }

  // The scene blurred, like frosted glass, the way games do it ("dual
  // filter"): drawn small, a quarter of the output's size; halved twice, then
  // doubled twice, each time as four copies a little apart, averaged. Call it
  // before drawing to the window; it leaves the render target as it was.
  void UpdateBlur(SDL_Renderer* renderer, double seconds)
  {
    if (m_layers.empty())
      return;
    int width = 0;
    int height = 0;
    if (!SDL_GetCurrentRenderOutputSize(renderer, &width, &height) || width < 64 || height < 64)
      return;
    SDL_Texture* previous = SDL_GetRenderTarget(renderer);
    // Quarter, eighth, sixteenth, then eighth and quarter again.
    constexpr int DIVISORS[BLUR_STEPS] = {4, 8, 16, 8, 4};
    for (int step = 0; step < BLUR_STEPS; ++step)
    {
      const int w = std::max(1, width / DIVISORS[step]);
      const int h = std::max(1, height / DIVISORS[step]);
      float current_w = 0.0f;
      float current_h = 0.0f;
      if (m_blur[step] && (!SDL_GetTextureSize(m_blur[step], &current_w, &current_h) ||
                           static_cast<int>(current_w) != w || static_cast<int>(current_h) != h))
      {
        SDL_DestroyTexture(m_blur[step]);
        m_blur[step] = nullptr;
      }
      if (!m_blur[step])
      {
        m_blur[step] = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888,
                                         SDL_TEXTUREACCESS_TARGET, w, h);
        if (!m_blur[step])
        {
          SDL_SetRenderTarget(renderer, previous);
          return;
        }
        SDL_SetTextureScaleMode(m_blur[step], SDL_SCALEMODE_LINEAR);
      }
      SDL_SetRenderTarget(renderer, m_blur[step]);
      SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
      SDL_RenderClear(renderer);
      if (step == 0)
      {
        // The scene as the window shows it, small: the same kept layers.
        DrawScene(renderer, seconds, 1.0f, true, width, height);
        continue;
      }
      // Four copies of the step before, half a pixel (going down) or a
      // pixel (going up) apart, each a quarter as bright, added up.
      SDL_Texture* source = m_blur[step - 1];
      const float offset = DIVISORS[step] > DIVISORS[step - 1] ? 0.5f : 1.0f;
      SDL_SetTextureBlendMode(source, SDL_BLENDMODE_ADD);
      SDL_SetTextureColorModFloat(source, 0.25f, 0.25f, 0.25f);
      for (const float dx : {-offset, offset})
      {
        for (const float dy : {-offset, offset})
        {
          const SDL_FRect rect{dx - offset, dy - offset, static_cast<float>(w) + offset * 2.0f,
                               static_cast<float>(h) + offset * 2.0f};
          SDL_RenderTexture(renderer, source, nullptr, &rect);
        }
      }
      SDL_SetTextureColorModFloat(source, 1.0f, 1.0f, 1.0f);
      SDL_SetTextureBlendMode(source, SDL_BLENDMODE_BLEND);
    }
    SDL_SetTextureBlendMode(m_blur[BLUR_STEPS - 1], SDL_BLENDMODE_BLEND);
    SDL_SetRenderTarget(renderer, previous);
  }

  // How long the camera's move takes (0: TitleIntro's own).
  double MoveSeconds() const { return m_layout.move_seconds; }
  const LauncherImage& Logo() const { return m_logo; }
  const SoundEffect* Sound() const { return m_sound.get(); }
  // Resources/title/page.wav, for a change of page; null without it.
  const SoundEffect* PageSound() const { return m_page_sound.get(); }
  // Resources/title/subpage.wav, for a change of sub-page; the page's sound
  // without it.
  const SoundEffect* SubPageSound() const
  {
    return m_subpage_sound ? m_subpage_sound.get() : m_page_sound.get();
  }
  // Resources/title/loading.wav, looped while the title screen waits (and
  // while a game loads, without loading-game.wav); null without it.
  const SoundEffect* LoadingSound() const { return m_loading_sound.get(); }
  // Resources/title/launch.wav, as a game starts; null without it.
  const SoundEffect* LaunchSound() const { return m_launch_sound.get(); }
  // Resources/title/loading-game.wav, looped while a game loads; the title
  // screen's loading.wav without it.
  const SoundEffect* GameLoadingSound() const
  {
    return m_game_loading_sound ? m_game_loading_sound.get() : m_loading_sound.get();
  }
  // Resources/title/close.wav, as a window closes or B goes back; null
  // without it.
  const SoundEffect* CloseSound() const { return m_close_sound.get(); }
  // Resources/title/whatsnew.wav and netplay.wav, for PLAY's Y (what's new)
  // and X (Netplay); null without them.
  const SoundEffect* WhatsNewSound() const { return m_whats_new_sound.get(); }
  const SoundEffect* NetplaySound() const { return m_netplay_sound.get(); }

  // Follows the mouse, smoothly: -1 to 1 across and down the window, 0 when
  // it is outside.
  void TrackMouse(ImVec2 mouse, ImVec2 window, float delta_seconds)
  {
    ImVec2 target(0.0f, 0.0f);
    if (mouse.x > -FLT_MAX * 0.5f && window.x > 0.0f && window.y > 0.0f)
    {
      target.x = std::clamp((mouse.x / window.x) * 2.0f - 1.0f, -1.0f, 1.0f);
      target.y = std::clamp((mouse.y / window.y) * 2.0f - 1.0f, -1.0f, 1.0f);
    }
    const float follow = 1.0f - std::exp(-std::max(delta_seconds, 0.0f) * 3.0f);
    m_mouse.x += (target.x - m_mouse.x) * follow;
    m_mouse.y += (target.y - m_mouse.y) * follow;
  }

  // The scene's logo (layout.txt's "launch logo" layer), for the loading
  // screen: its picture, the part of it the logo is in, and that part's
  // height over its width; no texture without one.
  struct SceneLogo
  {
    SDL_Texture* texture = nullptr;
    ImVec2 uv_min{0.0f, 0.0f};
    ImVec2 uv_max{1.0f, 1.0f};
    float aspect = 0.0f;
  };
  SceneLogo LaunchLogo() const
  {
    SceneLogo logo;
    float width = 0.0f;
    float height = 0.0f;
    if (m_launch_logo >= m_layers.size() || !m_layers[m_launch_logo] ||
        !SDL_GetTextureSize(m_layers[m_launch_logo], &width, &height) || width <= 0.0f)
      return logo;
    logo.texture = m_layers[m_launch_logo];
    logo.uv_min = m_launch_logo_min;
    logo.uv_max = m_launch_logo_max;
    logo.aspect = height * (logo.uv_max.y - logo.uv_min.y) /
                  (width * (logo.uv_max.x - logo.uv_min.x));
    return logo;
  }

  // The scene over the whole window. move: the camera's move, 0 (close, at
  // the focus) to 1 (the whole picture).
  void Render(SDL_Renderer* renderer, double seconds, float move) const
  {
    int width = 0;
    int height = 0;
    if (!SDL_GetCurrentRenderOutputSize(renderer, &width, &height))
      return;
    DrawScene(renderer, seconds, move, move >= 1.0f, width, height);
  }

  // The scene during the launch animation (launch_motion): its sides apart,
  // its logo going to the middle, then the camera rushing at it, blurred:
  // the scene drawn once into a picture of the window's size, then copies of
  // it, each a little bigger, averaged (only for that last second).
  void RenderLaunch(SDL_Renderer* renderer, double seconds, const launch_motion::Frame& frame) const
  {
    int width = 0;
    int height = 0;
    if (!SDL_GetCurrentRenderOutputSize(renderer, &width, &height) || width <= 0 || height <= 0)
      return;
    if (frame.zoom <= 1.001f && frame.blur <= 0.001f)
    {
      DrawScene(renderer, seconds, 1.0f, true, width, height, &frame);
      return;
    }
    float rush_width = 0.0f;
    float rush_height = 0.0f;
    if (m_rush && (!SDL_GetTextureSize(m_rush, &rush_width, &rush_height) ||
                   static_cast<int>(rush_width) != width || static_cast<int>(rush_height) != height))
    {
      SDL_DestroyTexture(m_rush);
      m_rush = nullptr;
    }
    if (!m_rush)
    {
      m_rush = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET,
                                 width, height);
      if (!m_rush)
      {
        DrawScene(renderer, seconds, 1.0f, true, width, height, &frame);
        return;
      }
      SDL_SetTextureScaleMode(m_rush, SDL_SCALEMODE_LINEAR);
    }
    SDL_Texture* previous = SDL_GetRenderTarget(renderer);
    SDL_SetRenderTarget(renderer, m_rush);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    DrawScene(renderer, seconds, 1.0f, true, width, height, &frame);
    SDL_SetRenderTarget(renderer, previous);
    float render_scale_x = 1.0f;
    float render_scale_y = 1.0f;
    SDL_GetRenderScale(renderer, &render_scale_x, &render_scale_y);
    SDL_SetRenderScale(renderer, 1.0f, 1.0f);
    // Toward the middle, where the logo is by then. The first copy covers
    // the window; each next one, a little bigger, counts as much as all
    // those before together (1/2, 1/3...): their average.
    const int copies = frame.blur > 0.001f ? 8 : 1;
    for (int k = 0; k < copies; ++k)
    {
      const float zoom = frame.zoom * (1.0f + frame.blur * 0.022f * static_cast<float>(k));
      const float w = static_cast<float>(width) * zoom;
      const float h = static_cast<float>(height) * zoom;
      const SDL_FRect rect{(static_cast<float>(width) - w) * 0.5f,
                           (static_cast<float>(height) - h) * 0.5f, w, h};
      SDL_SetTextureBlendMode(m_rush, k == 0 ? SDL_BLENDMODE_NONE : SDL_BLENDMODE_BLEND);
      SDL_SetTextureAlphaModFloat(m_rush, 1.0f / static_cast<float>(k + 1));
      SDL_RenderTexture(renderer, m_rush, nullptr, &rect);
    }
    SDL_SetRenderScale(renderer, render_scale_x, render_scale_y);
  }

private:
  // The scene, layer after layer, over the whole output, as a window of
  // window_width x window_height shows it (the output may be smaller: the
  // blur's). cached: each layer from its picture kept at the size the window
  // shows it at (LayerCache), when it is drawn whole.
  // launch: the launch animation's frame (RenderLaunch), or none.
  void DrawScene(SDL_Renderer* renderer, double seconds, float move, bool cached,
                 int window_width, int window_height,
                 const launch_motion::Frame* launch = nullptr) const
  {
    int output_width = 0;
    int output_height = 0;
    float picture_width = 0.0f;
    float picture_height = 0.0f;
    if (m_layers.empty() || !m_layers.front() ||
        !SDL_GetCurrentRenderOutputSize(renderer, &output_width, &output_height) ||
        !SDL_GetTextureSize(m_layers.front(), &picture_width, &picture_height) ||
        window_width <= 0 || window_height <= 0 || output_width <= 0 || output_height <= 0 ||
        picture_width <= 0.0f || picture_height <= 0.0f)
      return;
    const float sx = static_cast<float>(output_width) / static_cast<float>(window_width);
    const float sy = static_cast<float>(output_height) / static_cast<float>(window_height);
    // Window pixels from here on, whatever scale the interface draws at.
    float render_scale_x = 1.0f;
    float render_scale_y = 1.0f;
    SDL_GetRenderScale(renderer, &render_scale_x, &render_scale_y);
    SDL_SetRenderScale(renderer, 1.0f, 1.0f);

    const float width = static_cast<float>(window_width);
    const float height = static_cast<float>(window_height);
    // The grids go faster during the launch.
    const double grid_seconds = seconds + (launch ? launch->grid_seconds : 0.0f);
    for (std::size_t i = 0; i < m_layers.size(); ++i)
    {
      SDL_Texture* texture = m_layers[i];
      const TitleLayer& layer = m_layout.layers[i];
      const float alpha = title_motion::LayerAlpha(layer, move);
      if (!texture || alpha <= 0.0f)
        continue;
      title_motion::Rect place =
          title_motion::LayerRect(m_layout, layer, width, height, picture_width, picture_height,
                                  move, m_mouse.x, m_mouse.y, seconds);
      // Launching: the sides' halves apart, out of the window by the end.
      const bool split = launch && layer.launch == TitleLayer::Launch::Split;
      const float shift = split ? launch->open * width * 0.62f : 0.0f;
      if (split && launch->open >= 1.0f)
        continue;
      // The logo to the middle, a little bigger.
      const bool moving_logo = launch && i == m_launch_logo && launch->logo > 0.0f;
      if (moving_logo)
      {
        const float centre_x = place.x + place.w * (m_launch_logo_min.x + m_launch_logo_max.x) * 0.5f;
        const float centre_y = place.y + place.h * (m_launch_logo_min.y + m_launch_logo_max.y) * 0.5f;
        const float to_x = centre_x + (width * 0.5f - centre_x) * launch->logo;
        const float to_y = centre_y + (height * 0.5f - centre_y) * launch->logo;
        const float grow = 1.0f + 0.25f * launch->logo;
        place = {to_x + (place.x - centre_x) * grow, to_y + (place.y - centre_y) * grow,
                 place.w * grow, place.h * grow};
      }
      const SDL_FRect rect{place.x * sx, place.y * sy, place.w * sx, place.h * sy};
      SDL_Texture* kept =
          cached && alpha >= 0.999f && !moving_logo
              ? CachedLayer(renderer, i, static_cast<int>(std::lround(place.w)),
                            static_cast<int>(std::lround(place.h)))
              : nullptr;
      SDL_SetTextureAlphaModFloat(texture, kept ? 1.0f : alpha);
      if (split && shift > 0.0f)
      {
        // Split where the window's middle is.
        const float middle = std::clamp((width * 0.5f - place.x) / place.w, 0.0f, 1.0f);
        DrawTiles(renderer, kept ? kept : texture, i, rect, 0.0f, middle, -shift * sx);
        DrawTiles(renderer, kept ? kept : texture, i, rect, middle, 1.0f, shift * sx);
      }
      else
      {
        DrawTiles(renderer, kept ? kept : texture, i, rect);
      }
      for (const TitleGrid& grid : m_layout.grids)
      {
        if (grid.layer == i)
          DrawGrid(renderer, grid, place,
                   m_layout.picture_width > 0.0f ? m_layout.picture_width : picture_width, width,
                   height, grid_seconds, alpha, sx, sy, shift);
      }
    }
    SDL_SetRenderScale(renderer, render_scale_x, render_scale_y);
  }

  // A layer's picture (or its kept copy) at `rect`, by its tiles that show:
  // runs of them, row by row; an opaque picture whole, without blending.
  // Only the part from `from` to `to` across (0 to 1), moved `shift` pixels
  // across, when asked (the launch's sides).
  void DrawTiles(SDL_Renderer* renderer, SDL_Texture* texture, std::size_t layer,
                 const SDL_FRect& rect, float from = 0.0f, float to = 1.0f,
                 float shift = 0.0f) const
  {
    if (to <= from)
      return;
    const bool part = from > 0.0f || to < 1.0f || shift != 0.0f;
    const std::vector<std::uint8_t>* tiles = layer < m_tiles.size() ? &m_tiles[layer] : nullptr;
    float texture_width = 0.0f;
    float texture_height = 0.0f;
    if (!SDL_GetTextureSize(texture, &texture_width, &texture_height))
      return;
    if (!tiles || tiles->size() != static_cast<std::size_t>(IMAGE_TILES_X * IMAGE_TILES_Y))
    {
      const SDL_FRect source{texture_width * from, 0.0f, texture_width * (to - from),
                             texture_height};
      const SDL_FRect target{rect.x + rect.w * from + shift, rect.y, rect.w * (to - from),
                             rect.h};
      SDL_RenderTexture(renderer, texture, part ? &source : nullptr, part ? &target : &rect);
      return;
    }
    if (!part && std::ranges::all_of(*tiles, [](std::uint8_t tile) { return tile == 2; }))
    {
      float alpha = 1.0f;
      SDL_GetTextureAlphaModFloat(texture, &alpha);
      SDL_BlendMode mode = SDL_BLENDMODE_BLEND;
      SDL_GetTextureBlendMode(texture, &mode);
      if (alpha >= 0.999f)
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
      SDL_RenderTexture(renderer, texture, nullptr, &rect);
      SDL_SetTextureBlendMode(texture, mode);
      return;
    }
    for (int ty = 0; ty < IMAGE_TILES_Y; ++ty)
    {
      int tx = 0;
      while (tx < IMAGE_TILES_X)
      {
        if ((*tiles)[static_cast<std::size_t>(ty * IMAGE_TILES_X + tx)] == 0)
        {
          ++tx;
          continue;
        }
        const int first = tx;
        while (tx < IMAGE_TILES_X && (*tiles)[static_cast<std::size_t>(ty * IMAGE_TILES_X + tx)] != 0)
          ++tx;
        const float u0 = std::max(static_cast<float>(first) / IMAGE_TILES_X, from);
        const float u1 = std::min(static_cast<float>(tx) / IMAGE_TILES_X, to);
        if (u1 <= u0)
          continue;
        const float v0 = static_cast<float>(ty) / IMAGE_TILES_Y;
        const float v1 = static_cast<float>(ty + 1) / IMAGE_TILES_Y;
        const SDL_FRect source{texture_width * u0, texture_height * v0,
                               texture_width * (u1 - u0), texture_height * (v1 - v0)};
        const SDL_FRect target{rect.x + rect.w * u0 + shift, rect.y + rect.h * v0,
                               rect.w * (u1 - u0), rect.h * (v1 - v0)};
        SDL_RenderTexture(renderer, texture, &source, &target);
      }
    }
  }

  // split_shift: launching, the grid goes this far toward its side of the
  // window (left or right of its middle), with its layer's half.
  void DrawGrid(SDL_Renderer* renderer, const TitleGrid& grid, const title_motion::Rect& place,
                float picture_width, float width, float height, double seconds, float alpha,
                float sx, float sy, float split_shift = 0.0f) const
  {
    m_mesh.clear();
    title_motion::GridMesh(grid, place, picture_width, width, height, seconds, alpha, m_mesh);
    if (m_mesh.empty())
      return;
    float grid_shift = 0.0f;
    if (split_shift != 0.0f)
    {
      float sum = 0.0f;
      for (const title_motion::Vertex& v : m_mesh)
        sum += v.x;
      grid_shift = sum / static_cast<float>(m_mesh.size()) < width * 0.5f ? -split_shift
                                                                           : split_shift;
    }
    SDL_BlendMode previous = SDL_BLENDMODE_BLEND;
    SDL_GetRenderDrawBlendMode(renderer, &previous);
    // light: what is under a line, brighter by its colour (dst + dst x src);
    // where the renderer can't, added instead, a little.
    bool light = false;
    float strength = 1.0f;
    if (grid.blend == TitleBlend::Light)
    {
      light = SDL_SetRenderDrawBlendMode(
          renderer, SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_DST_COLOR, SDL_BLENDFACTOR_ONE,
                                               SDL_BLENDOPERATION_ADD, SDL_BLENDFACTOR_ZERO,
                                               SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD));
      if (!light)
      {
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_ADD);
        strength = 0.35f;
      }
    }
    else
    {
      SDL_SetRenderDrawBlendMode(renderer, grid.blend == TitleBlend::Add ? SDL_BLENDMODE_ADD
                                                                         : SDL_BLENDMODE_BLEND);
    }
    m_vertices.resize(m_mesh.size());
    for (std::size_t k = 0; k < m_mesh.size(); ++k)
    {
      const title_motion::Vertex& v = m_mesh[k];
      SDL_Vertex& out = m_vertices[k];
      out.position = SDL_FPoint{(v.x + grid_shift) * sx, v.y * sy};
      // The light blend reads only the colour: it carries the strength.
      const float scale = light ? v.a : strength;
      out.color = SDL_FColor{v.r * scale, v.g * scale, v.b * scale, v.a};
      out.tex_coord = SDL_FPoint{0.0f, 0.0f};
    }
    SDL_RenderGeometry(renderer, nullptr, m_vertices.data(), static_cast<int>(m_vertices.size()),
                       nullptr, 0);
    SDL_SetRenderDrawBlendMode(renderer, previous);
  }

  // A layer's picture at `width` x `height`, its colours premultiplied by
  // its alpha (drawn with SDL_BLENDMODE_BLEND_PREMULTIPLIED). Made when that
  // size holds for two frames running (not while the window is dragged
  // bigger); null until then, and for an unlikely size.
  struct LayerCache
  {
    SDL_Texture* texture = nullptr;
    int width = 0;
    int height = 0;
    int seen_width = 0;
    int seen_height = 0;
  };
  SDL_Texture* CachedLayer(SDL_Renderer* renderer, std::size_t layer, int width, int height) const
  {
    if (layer >= m_cache.size() || !m_layers[layer] || width <= 0 || height <= 0 ||
        width > 8192 || height > 8192)
      return nullptr;
    LayerCache& cache = m_cache[layer];
    if (cache.texture && cache.width == width && cache.height == height)
      return cache.texture;
    if (cache.seen_width != width || cache.seen_height != height)
    {
      cache.seen_width = width;
      cache.seen_height = height;
      return nullptr;
    }
    if (cache.texture)
      SDL_DestroyTexture(cache.texture);
    cache.texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888,
                                      SDL_TEXTUREACCESS_TARGET, width, height);
    if (!cache.texture)
      return nullptr;
    cache.width = width;
    cache.height = height;
    SDL_Texture* target = SDL_GetRenderTarget(renderer);
    SDL_SetRenderTarget(renderer, cache.texture);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
    SDL_RenderClear(renderer);
    // Drawn blended onto transparent black: the colours come out multiplied
    // by the alpha.
    SDL_Texture* source = m_layers[layer];
    SDL_BlendMode mode = SDL_BLENDMODE_BLEND;
    SDL_GetTextureBlendMode(source, &mode);
    SDL_SetTextureBlendMode(source, SDL_BLENDMODE_BLEND);
    SDL_SetTextureAlphaModFloat(source, 1.0f);
    SDL_RenderTexture(renderer, source, nullptr, nullptr);
    SDL_SetTextureBlendMode(source, mode);
    SDL_SetRenderTarget(renderer, target);
    SDL_SetTextureBlendMode(cache.texture, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
    SDL_SetTextureScaleMode(cache.texture, SDL_SCALEMODE_LINEAR);
    return cache.texture;
  }

  static constexpr std::size_t NO_LAYER = static_cast<std::size_t>(-1);

  TitleLayout m_layout;
  std::vector<SDL_Texture*> m_layers;
  std::size_t m_launch_logo = NO_LAYER;  // the "launch logo" layer
  ImVec2 m_launch_logo_min{0.0f, 0.0f};  // where the logo is in its picture
  ImVec2 m_launch_logo_max{1.0f, 1.0f};
  mutable SDL_Texture* m_rush = nullptr;  // the scene, for the launch's rush
  std::vector<std::vector<std::uint8_t>> m_tiles;  // LauncherImage::tiles, per layer
  mutable std::vector<LayerCache> m_cache;
  LauncherImage m_logo;
  std::shared_ptr<const SoundEffect> m_sound;
  std::shared_ptr<const SoundEffect> m_page_sound;
  std::shared_ptr<const SoundEffect> m_subpage_sound;
  std::shared_ptr<const SoundEffect> m_loading_sound;
  std::shared_ptr<const SoundEffect> m_launch_sound;
  std::shared_ptr<const SoundEffect> m_game_loading_sound;
  std::shared_ptr<const SoundEffect> m_close_sound;
  std::shared_ptr<const SoundEffect> m_whats_new_sound;
  std::shared_ptr<const SoundEffect> m_netplay_sound;
  ImVec2 m_mouse{0.0f, 0.0f};
  static constexpr int BLUR_STEPS = 5;
  SDL_Texture* m_blur[BLUR_STEPS] = {};
  mutable std::vector<title_motion::Vertex> m_mesh;
  mutable std::vector<SDL_Vertex> m_vertices;
};

// The title screen over the scene (origin, size: the window): the white, the
// logo and the prompt, the build's name in the bottom right corner (build:
// "v0.3.0 · BUILD 261128.5b2be4b", or none), and the black it fades in from.
inline void DrawTitleScreen(ImDrawList* list, ImVec2 origin, ImVec2 size, const TitleIntro& intro,
                            double now, const TitleScene& scene, ImFont* bold, const char* prompt,
                            const char* build = nullptr)
{
  const ImVec2 end(origin.x + size.x, origin.y + size.y);
  const float white = intro.White(now);
  if (white > 0.0f)
    list->AddRectFilled(origin, end, splash_detail::WithAlpha(IM_COL32_WHITE, white));
  const LauncherImage& logo = scene.Logo();
  const float logo_alpha = intro.Logo(now);
  float logo_bottom = origin.y + size.y * 0.5f;
  if (logo.texture && logo_alpha > 0.0f && logo.aspect > 0.0f)
  {
    // Big, in the middle, floating: it rises and sinks a little, leans a
    // little, and its shadow on the white grows and fades as it rises.
    const ImVec2 uv_min = logo.content_min;
    const ImVec2 uv_max = logo.content_max;
    const float shown_aspect = logo.aspect * (uv_max.y - uv_min.y) /
                               std::max(0.001f, uv_max.x - uv_min.x);
    const float logo_width = std::min(size.x * 0.74f, size.y * 0.58f / shown_aspect);
    const float logo_height = logo_width * shown_aspect;
    const float phase = static_cast<float>(std::fmod(now, 3.4) / 3.4) * 6.2831853f;
    const float rise = std::sin(phase);  // -1 low, 1 high
    const float lean = std::sin(static_cast<float>(std::fmod(now, 5.1) / 5.1) * 6.2831853f) * 0.012f;
    const ImVec2 centre(origin.x + size.x * 0.5f,
                        origin.y + size.y * 0.44f - rise * size.y * 0.012f);
    const float rest_bottom = origin.y + size.y * 0.44f + logo_height * 0.5f;
    // The shadow, soft: rings of thin grey, wider and lighter as it rises.
    const ImVec2 shadow_at(centre.x, rest_bottom + size.y * 0.05f);
    const float lift = (rise + 1.0f) * 0.5f;
    const float shadow_width = logo_width * 0.36f * (1.0f - 0.12f * lift);
    const float shadow_height = size.y * 0.018f * (1.0f - 0.12f * lift);
    for (int ring = 6; ring >= 1; --ring)
    {
      const float spread = static_cast<float>(ring) / 6.0f;
      list->AddEllipseFilled(
          shadow_at, ImVec2(shadow_width * (0.55f + 0.45f * spread), shadow_height * (0.55f + 0.45f * spread)),
          splash_detail::WithAlpha(IM_COL32(20, 40, 30, 255),
                                   0.045f * (1.0f - 0.35f * lift) * logo_alpha));
    }
    // The logo, turned by `lean` round its centre.
    const float c = std::cos(lean);
    const float s = std::sin(lean);
    const auto corner = [&](float x, float y) {
      return ImVec2(centre.x + x * c - y * s, centre.y + x * s + y * c);
    };
    const float hw = logo_width * 0.5f;
    const float hh = logo_height * 0.5f;
    list->AddImageQuad(
        ImTextureRef(static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(logo.texture))),
        corner(-hw, -hh), corner(hw, -hh), corner(hw, hh), corner(-hw, hh), uv_min,
        ImVec2(uv_max.x, uv_min.y), uv_max, ImVec2(uv_min.x, uv_max.y),
        splash_detail::WithAlpha(IM_COL32_WHITE, logo_alpha));
    logo_bottom = shadow_at.y + shadow_height;
  }
  const float prompt_alpha = intro.Prompt(now);
  if (bold && prompt && prompt_alpha > 0.0f)
  {
    const float text_size = std::max(16.0f, size.y * 0.038f);
    const ImVec2 text = bold->CalcTextSizeA(text_size, FLT_MAX, 0.0f, prompt);
    const ImVec2 position(origin.x + (size.x - text.x) * 0.5f, logo_bottom + size.y * 0.035f);
    splash_detail::AddLeaningText(list, bold, text_size, position,
                                  splash_detail::WithAlpha(IM_COL32(12, 26, 29, 255), prompt_alpha),
                                  prompt, 0.18f);
  }
  // The build's name: small, leaning, after a stroke of the logo's
  // green-yellow; it goes with the logo.
  if (bold && build && *build && logo_alpha > 0.0f)
  {
    const float text_size = std::max(12.0f, size.y * 0.021f);
    const ImVec2 text = bold->CalcTextSizeA(text_size, FLT_MAX, 0.0f, build);
    const float margin = size.y * 0.035f;
    const ImVec2 at(origin.x + size.x - margin - text.x, origin.y + size.y - margin - text.y);
    arcade::AddLeaningBand(list, ImVec2(at.x - text_size * 1.6f, at.y + text.y * 0.2f),
                           ImVec2(at.x - text_size * 0.6f, at.y + text.y * 0.8f),
                           splash_detail::WithAlpha(arcade::Colour(arcade::CHART), logo_alpha), 0.5f);
    arcade::AddLeaningText(list, bold, text_size, at,
                           splash_detail::WithAlpha(IM_COL32(12, 26, 29, 255), 0.62f * logo_alpha),
                           build, 0.14f);
  }
  const float black = intro.Black(now);
  if (black > 0.0f)
    list->AddRectFilled(origin, end, splash_detail::WithAlpha(IM_COL32_BLACK, black));
}
}  // namespace moderngekko::frontend::ui
