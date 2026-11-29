// The loading screen between the launcher and the game
// (launcher_transition.hpp says when and how much): black, the logo in the
// middle (the title screen's, the same for every game, or else the game's
// from the selection screen), coming in as on the game selection screen and
// breathing, and
// under it a row of chevrons in the launcher's green, lit one after the other
// as if getting ready to boost. Without a logo (a build without the selection
// screen's art), only the chevrons. Under them, what the game says it is doing
// (the Netplay lobby's first check of the game files), and once the loading
// has gone on for a while, how to stop it.
#pragma once

#include "launcher_game_select_layout.hpp"
#include "launcher_look.hpp"
#include "launcher_transition.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

namespace moderngekko::frontend::ui
{
// The logo to show, its size on screen and the part of its picture shown;
// no texture for none. `backlight`: police lights behind it (SirenLights),
// for a logo with black in it (the scene's), which the black screen would
// hide.
struct LoadingLogo
{
  ImTextureID texture = ImTextureID_Invalid;
  float width = 0.0f;
  float height = 0.0f;
  ImVec2 uv_min{0.0f, 0.0f};
  ImVec2 uv_max{1.0f, 1.0f};
  bool backlight = false;
};

// An ellipse of light, `colour` in its middle, fading to nothing at its edge
// (half as strong a little past half way).
inline void AddSoftLight(ImDrawList* list, ImVec2 centre, ImVec2 radius, ImU32 colour)
{
  constexpr int SEGMENTS = 48;
  constexpr float TAU = 6.2831853f;
  const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
  const ImU32 clear = colour & ~IM_COL32_A_MASK;
  const ImU32 alpha = (colour & IM_COL32_A_MASK) >> IM_COL32_A_SHIFT;
  const ImU32 half = clear | ((alpha / 2) << IM_COL32_A_SHIFT);
  list->PrimReserve(SEGMENTS * 9, SEGMENTS * 2 + 1);
  const unsigned int middle = list->_VtxCurrentIdx;
  list->PrimWriteVtx(centre, uv, colour);
  for (int i = 0; i < SEGMENTS; ++i)
  {
    const float angle = TAU * static_cast<float>(i) / SEGMENTS;
    const ImVec2 direction(std::cos(angle) * radius.x, std::sin(angle) * radius.y);
    list->PrimWriteVtx(ImVec2(centre.x + direction.x * 0.55f, centre.y + direction.y * 0.55f), uv,
                       half);
    list->PrimWriteVtx(ImVec2(centre.x + direction.x, centre.y + direction.y), uv, clear);
  }
  for (int i = 0; i < SEGMENTS; ++i)
  {
    const unsigned int inner = middle + 1 + 2 * static_cast<unsigned int>(i);
    const unsigned int next = middle + 1 + 2 * static_cast<unsigned int>((i + 1) % SEGMENTS);
    list->PrimWriteIdx(static_cast<ImDrawIdx>(middle));
    list->PrimWriteIdx(static_cast<ImDrawIdx>(inner));
    list->PrimWriteIdx(static_cast<ImDrawIdx>(next));
    list->PrimWriteIdx(static_cast<ImDrawIdx>(inner));
    list->PrimWriteIdx(static_cast<ImDrawIdx>(inner + 1));
    list->PrimWriteIdx(static_cast<ImDrawIdx>(next + 1));
    list->PrimWriteIdx(static_cast<ImDrawIdx>(inner));
    list->PrimWriteIdx(static_cast<ImDrawIdx>(next + 1));
    list->PrimWriteIdx(static_cast<ImDrawIdx>(next));
  }
}

// Police lights, flashing in turns: red twice, then blue twice, every 1.4
// seconds, each flash a soft rise and fall (under three flashes a second, for
// eyes that mind flashing); 0 to 1 each.
struct SirenLight
{
  float red = 0.0f;
  float blue = 0.0f;
};
inline SirenLight SirenLights(float seconds)
{
  constexpr float PERIOD = 1.4f;
  constexpr float HALF_WIDTH = 0.09f;
  constexpr float PI = 3.14159265f;
  const float at = std::fmod(std::max(seconds, 0.0f), PERIOD);
  const auto pulse = [&](float middle) {
    const float distance = std::abs(at - middle) / HALF_WIDTH;
    return distance >= 1.0f ? 0.0f : 0.5f + 0.5f * std::cos(PI * distance);
  };
  return {std::max(pulse(0.10f), pulse(0.32f)), std::max(pulse(0.80f), pulse(1.02f))};
}

// Seconds of loading before Esc or B stops it (and the screen says so): a
// press meant for the menu the player just left doesn't count.
inline constexpr double LOADING_CANCEL_AFTER = 3.0;

// The lines under the chevrons; empty ones aren't drawn.
struct LoadingText
{
  std::string status;     // what the game is doing, in white
  std::string detail;     // why, under it, dimmer
  std::string hint;       // how to stop, at the bottom
  std::string preparing;  // the bar's name, over it, near the bottom
  int bar_percent = -1;   // how far the bar is, 0 to 100; -1: the transition's
};

// Over the whole window (origin, size), as the transition has it now.
inline void DrawLoadingScreen(ImDrawList* list, ImVec2 origin, ImVec2 size,
                              const GameTransition& transition, double now,
                              const LoadingLogo& logo, float scale,
                              const LoadingText& text = {})
{
  using namespace game_select_motion;
  const float black = transition.Black(now);
  // The launch animation's flash, over the black it hides.
  const float flash = transition.Flash(now);
  if (black <= 0.0f && flash <= 0.0f)
    return;
  const ImVec2 end(origin.x + size.x, origin.y + size.y);
  if (black > 0.0f)
    list->AddRectFilled(origin, end, IM_COL32(0, 0, 0, static_cast<int>(255.0f * black)));
  if (flash > 0.0f)
    list->AddRectFilled(origin, end, IM_COL32(255, 255, 255, static_cast<int>(255.0f * flash)));
  const float alpha = transition.ArtAlpha(now);
  if (alpha <= 0.001f)
    return;
  const float t = transition.ArtSeconds(now);
  constexpr float TAU = 6.2831853f;
  const ImVec2 centre(origin.x + size.x * 0.5f, origin.y + size.y * 0.5f);

  // The logo, a little above the middle; no wider than 60% of the window.
  float row_y = centre.y + 30.0f * scale;
  if (logo.texture != ImTextureID_Invalid && logo.width > 0.0f && logo.height > 0.0f)
  {
    const Pop pop = LogoPop(t);
    const float zoom = pop.scale * (1.0f + 0.02f * std::sin(t * TAU / 1.6f));
    const float fit = std::min(1.0f, size.x * 0.6f / logo.width);
    const float half_w = logo.width * fit * 0.5f;
    const float half_h = logo.height * fit * 0.5f;
    const ImVec2 middle(centre.x, centre.y - 30.0f * scale);
    if (logo.backlight)
    {
      // Red on the left, blue on the right, never quite off (the logo's
      // black against them), purple where they meet.
      const SirenLight siren = SirenLights(t);
      const float strength = 215.0f * alpha * pop.alpha;
      const ImVec2 radius(half_w * 1.05f * zoom, half_h * 1.75f * zoom);
      AddSoftLight(list, ImVec2(middle.x - half_w * 0.45f * zoom, middle.y), radius,
                   IM_COL32(232, 26, 52, static_cast<int>(strength * (0.35f + 0.65f * siren.red))));
      AddSoftLight(list, ImVec2(middle.x + half_w * 0.45f * zoom, middle.y), radius,
                   IM_COL32(34, 96, 255, static_cast<int>(strength * (0.35f + 0.65f * siren.blue))));
    }
    list->AddImage(ImTextureRef(logo.texture),
                   ImVec2(middle.x - half_w * zoom, middle.y - half_h * zoom),
                   ImVec2(middle.x + half_w * zoom, middle.y + half_h * zoom), logo.uv_min,
                   logo.uv_max,
                   IM_COL32(255, 255, 255, static_cast<int>(255.0f * alpha * pop.alpha)));
    row_y = middle.y + half_h + 40.0f * scale;
  }

  // The chevrons: dim, with a light running through them left to right and
  // a little past the last before it starts over.
  constexpr int COUNT = 5;
  const float width = 13.0f * scale;
  const float height = 22.0f * scale;
  const float gap = 11.0f * scale;
  const float thickness = 4.5f * scale;
  const float row_alpha = alpha * Clamp01((t - 0.15f) / 0.3f);
  const float sweep = std::fmod(std::max(t, 0.0f) * 5.5f, COUNT + 2.5f);
  float x = centre.x - (COUNT * width + (COUNT - 1) * gap) * 0.5f;
  for (int i = 0; i < COUNT; ++i, x += width + gap)
  {
    const float lit = std::max(0.0f, 1.0f - std::abs(sweep - static_cast<float>(i) - 0.5f) / 1.6f);
    const std::array<ImVec2, 3> points = {ImVec2(x, row_y - height * 0.5f), ImVec2(x + width, row_y),
                                          ImVec2(x, row_y + height * 0.5f)};
    const auto colour = [&](float amount) {
      return ImGui::ColorConvertFloat4ToU32(ImVec4(LAUNCHER_ACCENT.x, LAUNCHER_ACCENT.y,
                                                   LAUNCHER_ACCENT.z, Clamp01(row_alpha * amount)));
    };
    if (lit > 0.0f)
      list->AddPolyline(points.data(), 3, colour(0.3f * lit), ImDrawFlags_None, thickness * 2.6f);
    list->AddPolyline(points.data(), 3, colour(0.18f + 0.82f * lit * lit), ImDrawFlags_None,
                      thickness);
  }

  // The text lines, centred, in the window's font.
  ImFont* font = ImGui::GetFont();
  const float font_size = ImGui::GetFontSize();
  const auto line = [&](const std::string& line_text, float y, float brightness) {
    if (line_text.empty())
      return;
    const ImVec2 extent = ImGui::CalcTextSize(line_text.c_str());
    const int level = static_cast<int>(255.0f * brightness);
    list->AddText(font, font_size, ImVec2(centre.x - extent.x * 0.5f, y),
                  IM_COL32(level, level, level, static_cast<int>(255.0f * row_alpha)),
                  line_text.c_str());
  };
  const float text_y = row_y + height * 0.5f + 28.0f * scale;
  line(text.status, text_y, 1.0f);
  line(text.detail, text_y + font_size * 1.6f, 0.62f);
  line(text.hint, origin.y + size.y - font_size - 28.0f * scale, 0.5f);

  // The bar near the bottom: its name over it on the left, how far on the
  // right, a thin track and the fill in the accent colour, a light at its
  // head.
  if (!text.preparing.empty())
  {
    const float bar_width = std::min(380.0f * scale, size.x * 0.5f);
    const float bar_height = 4.0f * scale;
    const float bar_x = centre.x - bar_width * 0.5f;
    const float bar_y = origin.y + size.y - font_size - 74.0f * scale;
    // How far: the work the runner reports (Netplay's check of the game
    // files), or the loading screen's own time.
    const float progress = Clamp01(text.bar_percent >= 0 ? static_cast<float>(text.bar_percent) / 100.0f
                                                         : transition.Progress(now));
    const int text_alpha = static_cast<int>(255.0f * row_alpha);
    list->AddText(font, font_size, ImVec2(bar_x, bar_y - font_size - 8.0f * scale),
                  IM_COL32(225, 228, 222, text_alpha), text.preparing.c_str());
    char percent[8];
    std::snprintf(percent, sizeof percent, "%d%%", static_cast<int>(progress * 100.0f + 0.5f));
    const ImVec2 percent_size = ImGui::CalcTextSize(percent);
    list->AddText(font, font_size,
                  ImVec2(bar_x + bar_width - percent_size.x, bar_y - font_size - 8.0f * scale),
                  ImGui::ColorConvertFloat4ToU32(ImVec4(LAUNCHER_ACCENT.x, LAUNCHER_ACCENT.y,
                                                        LAUNCHER_ACCENT.z, row_alpha)),
                  percent);
    list->AddRectFilled(ImVec2(bar_x, bar_y), ImVec2(bar_x + bar_width, bar_y + bar_height),
                        IM_COL32(255, 255, 255, static_cast<int>(30.0f * row_alpha)),
                        bar_height * 0.5f);
    const float fill_x = bar_x + bar_width * progress;
    if (progress > 0.0f)
    {
      list->AddRectFilled(ImVec2(bar_x, bar_y), ImVec2(fill_x, bar_y + bar_height),
                          ImGui::ColorConvertFloat4ToU32(ImVec4(
                              LAUNCHER_ACCENT.x, LAUNCHER_ACCENT.y, LAUNCHER_ACCENT.z, row_alpha)),
                          bar_height * 0.5f);
      AddSoftLight(list, ImVec2(fill_x, bar_y + bar_height * 0.5f),
                   ImVec2(14.0f * scale, 7.0f * scale),
                   ImGui::ColorConvertFloat4ToU32(ImVec4(LAUNCHER_ACCENT.x, LAUNCHER_ACCENT.y,
                                                         LAUNCHER_ACCENT.z, 0.8f * row_alpha)));
    }
  }
}
}  // namespace moderngekko::frontend::ui
