// The loading screen between the launcher and the game
// (launcher_transition.hpp says when and how much): black, the logo (the
// title screen's, the same for every game, or else the game's from the
// selection screen), coming in as on the game selection screen and
// breathing, and under it a row of chevrons in the launcher's green, lit one
// after the other as if getting ready to boost. Without a logo (a build
// without the selection screen's art), only the chevrons. Near the bottom,
// the bar with its name; under it, what the game says it is doing (the
// Netplay lobby's first check of the game files), and at the foot, once the
// loading has gone on for a while, how to stop it. Laid out for the window
// it fills, the launcher's or the whole screen.
#pragma once

#include "launcher_game_select_layout.hpp"
#include "launcher_look.hpp"
#include "launcher_transition.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <string>

namespace moderngekko::frontend::ui
{
// The logo to show, its size on screen and the part of its picture shown;
// no texture for none. `backlight`: police lights behind it (SirenLights),
// for a logo with black in it (the scene's), which the black screen would
// hide. `sized_for`: the height of the window its size was chosen for; in a
// taller one (the launcher gone fullscreen) it grows with it. 0: as it is.
struct LoadingLogo
{
  ImTextureID texture = ImTextureID_Invalid;
  float width = 0.0f;
  float height = 0.0f;
  ImVec2 uv_min{0.0f, 0.0f};
  ImVec2 uv_max{1.0f, 1.0f};
  bool backlight = false;
  float sized_for = 0.0f;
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
  const float centre_x = origin.x + size.x * 0.5f;
  const float row_alpha = alpha * Clamp01((t - 0.15f) / 0.3f);
  ImFont* font = ImGui::GetFont();
  const float font_size = ImGui::GetFontSize();

  // From the foot up, each with room to breathe: the hint; the lines under
  // the bar (room for one is always kept, so the bar stays put when one
  // comes); the bar; its name and how far, over it.
  const float margin = std::max(24.0f * scale, size.y * 0.05f);
  const float hint_y = end.y - margin - font_size;
  const float line_step = font_size * 1.45f;
  const int lines_under = (text.status.empty() ? 0 : 1) + (text.detail.empty() ? 0 : 1);
  const float under_y = hint_y - font_size * 1.6f -
                        line_step * static_cast<float>(std::max(lines_under, 1) - 1) - font_size;
  const float bar_height = 4.0f * scale;
  const float bar_y = under_y - font_size * 0.9f - bar_height;
  const float label_y = bar_y - font_size * 0.6f - font_size;
  const float block_top = text.preparing.empty() ? under_y : label_y;

  // The logo and the chevrons, together, a little above the middle of the
  // room left over them; the logo smaller if it must, to fit.
  const float chevron_width = 13.0f * scale;
  const float chevron_height = 22.0f * scale;
  const float logo_gap = std::max(26.0f * scale, font_size * 1.4f);
  const float room_top = origin.y + margin;
  const float room_height = std::max(0.0f, block_top - font_size * 2.0f - room_top);
  float logo_w = 0.0f;
  float logo_h = 0.0f;
  if (logo.texture != ImTextureID_Invalid && logo.width > 0.0f && logo.height > 0.0f)
  {
    const float grow = logo.sized_for > 0.0f ? size.y / logo.sized_for : 1.0f;
    logo_w = logo.width * grow;
    logo_h = logo.height * grow;
    // No wider than 60% of the window, and room for its pop (8%) and its
    // breathing.
    const float fit = std::min({1.0f, size.x * 0.6f / logo_w,
                                std::max(0.0f, room_height - logo_gap - chevron_height) /
                                    (logo_h * 1.1f)});
    logo_w *= fit;
    logo_h *= fit;
  }
  const float group = (logo_h > 0.0f ? logo_h + logo_gap : 0.0f) + chevron_height;
  const float group_top = room_top + std::max(0.0f, room_height - group) * 0.46f;
  const float row_y = group_top + group - chevron_height * 0.5f;
  if (logo_h > 0.0f)
  {
    const Pop pop = LogoPop(t);
    const float zoom = pop.scale * (1.0f + 0.02f * std::sin(t * TAU / 1.6f));
    const float half_w = logo_w * 0.5f;
    const float half_h = logo_h * 0.5f;
    const ImVec2 middle(centre_x, group_top + half_h);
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
  }

  // The chevrons: dim, with a light running through them left to right and
  // a little past the last before it starts over.
  constexpr int COUNT = 5;
  const float gap = 11.0f * scale;
  const float thickness = 4.5f * scale;
  const float sweep = std::fmod(std::max(t, 0.0f) * 5.5f, COUNT + 2.5f);
  float x = centre_x - (COUNT * chevron_width + (COUNT - 1) * gap) * 0.5f;
  for (int i = 0; i < COUNT; ++i, x += chevron_width + gap)
  {
    const float lit = std::max(0.0f, 1.0f - std::abs(sweep - static_cast<float>(i) - 0.5f) / 1.6f);
    const std::array<ImVec2, 3> points = {ImVec2(x, row_y - chevron_height * 0.5f),
                                          ImVec2(x + chevron_width, row_y),
                                          ImVec2(x, row_y + chevron_height * 0.5f)};
    const auto colour = [&](float amount) {
      return ImGui::ColorConvertFloat4ToU32(ImVec4(LAUNCHER_ACCENT.x, LAUNCHER_ACCENT.y,
                                                   LAUNCHER_ACCENT.z, Clamp01(row_alpha * amount)));
    };
    if (lit > 0.0f)
      list->AddPolyline(points.data(), 3, colour(0.3f * lit), ImDrawFlags_None, thickness * 2.6f);
    list->AddPolyline(points.data(), 3, colour(0.18f + 0.82f * lit * lit), ImDrawFlags_None,
                      thickness);
  }

  // A line of text, centred, in the window's font: smaller if it would be
  // wider than the window (less its margins).
  const auto line = [&](const std::string& line_text, float y, float brightness) {
    if (line_text.empty())
      return;
    float line_size = font_size;
    ImVec2 extent = font->CalcTextSizeA(line_size, FLT_MAX, 0.0f, line_text.c_str());
    const float widest = size.x - margin * 2.0f;
    if (extent.x > widest && extent.x > 0.0f)
    {
      line_size *= widest / extent.x;
      extent = font->CalcTextSizeA(line_size, FLT_MAX, 0.0f, line_text.c_str());
    }
    const int level = static_cast<int>(255.0f * brightness);
    list->AddText(font, line_size, ImVec2(centre_x - extent.x * 0.5f, y + font_size - line_size),
                  IM_COL32(level, level, level, static_cast<int>(255.0f * row_alpha)),
                  line_text.c_str());
  };
  line(text.status, under_y, 1.0f);
  line(text.detail, text.status.empty() ? under_y : under_y + line_step, 0.62f);
  line(text.hint, hint_y, 0.5f);

  // The bar: its name over it on the left, how far on the right, a thin
  // track and the fill in the accent colour, a light at its head.
  if (!text.preparing.empty())
  {
    const float bar_width =
        std::clamp(size.x * 0.4f, std::min(380.0f * scale, size.x * 0.6f), size.x * 0.6f);
    const float bar_x = centre_x - bar_width * 0.5f;
    // How far: the work the runner reports (Netplay's check of the game
    // files), or the loading screen's own time.
    const float progress = Clamp01(text.bar_percent >= 0 ? static_cast<float>(text.bar_percent) / 100.0f
                                                         : transition.Progress(now));
    const int text_alpha = static_cast<int>(255.0f * row_alpha);
    char percent[8];
    std::snprintf(percent, sizeof percent, "%d%%", static_cast<int>(progress * 100.0f + 0.5f));
    const ImVec2 percent_size = font->CalcTextSizeA(font_size, FLT_MAX, 0.0f, percent);
    // The name, smaller if it would reach the percentage.
    float name_size = font_size;
    const float name_room = bar_width - percent_size.x - font_size;
    const float name_width = font->CalcTextSizeA(font_size, FLT_MAX, 0.0f, text.preparing.c_str()).x;
    if (name_width > name_room && name_width > 0.0f)
      name_size *= std::max(0.0f, name_room) / name_width;
    list->AddText(font, name_size, ImVec2(bar_x, label_y + font_size - name_size),
                  IM_COL32(225, 228, 222, text_alpha), text.preparing.c_str());
    list->AddText(font, font_size, ImVec2(bar_x + bar_width - percent_size.x, label_y),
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
