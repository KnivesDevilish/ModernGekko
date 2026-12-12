#pragma once

// How a mod's charge meter (mod_hud.hpp) is drawn. The arc: segments to the
// left of the middle of the game's picture, opening towards it, that fill
// from the bottom in each level's colour; the level reached in a segmented
// digit beside it; a flash at each new level and a burst at the release. The
// flame (style = flame): a spark that catches and grows into a flame as the
// charge goes up, hotter at each level (red, orange, yellow, white with a
// blue heart at the last), with tongues climbing its sides and bits of it
// flying off the tip; it flares at each new level and bursts at the release.
// The sprite (style = sprite): the mod's own pictures, the frames of the
// level's stage played over and over, growing with the charge; at a new level
// they pop and the last level's pictures fade into the new ones, and at the
// release they grow, rise and fade. With bar = yes, under it: a slanted bar
// of one segment per level that fills as it charges, the level reached as a
// number beside it and MAX at the last, as the game's own gauges look.
// A bar ([bar...] in hud.ini): a slanted bar that fills from the left (or,
// upright, from the bottom) in its colour, turning towards its low colour as
// it empties, with marks every tenth and its label on its left (over it when
// upright), and its level beside its foot; it flashes where it fills when it
// goes up, glows while low, blinks while empty, shows a blinking warning
// while critical, and at a new level a halo of light runs up it and a banner
// sweeps across the picture (DrawBar, DrawLevelUpBanner).
// Only Dear ImGui's draw list, so it can be drawn outside the game too.

#include "mod_hud_core.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <vector>

namespace moderngekko::detail
{
namespace mod_hud_draw
{
inline constexpr float PI = 3.14159265358979f;

inline ImU32 Color(std::uint32_t rgb, float alpha, float bright = 1.0f, float white = 0.0f)
{
  const auto channel = [&](int shift) {
    const float v = ((rgb >> shift) & 0xFF) / 255.0f * bright;
    return std::clamp(v + (1.0f - v) * white, 0.0f, 1.0f);
  };
  return ImGui::ColorConvertFloat4ToU32(
      ImVec4(channel(16), channel(8), channel(0), std::clamp(alpha, 0.0f, 1.0f)));
}

inline void Arc(ImDrawList* list, ImVec2 center, float radius, float from, float to, ImU32 color,
                float thickness)
{
  if (to - from < 0.002f || thickness <= 0.0f)
    return;
  const int segments = std::max(2, static_cast<int>((to - from) / (PI / 48)));
  list->PathArcTo(center, radius, from, to, segments);
  list->PathStroke(color, ImDrawFlags_None, thickness);
}

// A digit as a seven-segment display, leaning forward: `pos` its top left,
// `height` its height.
inline void Digit(ImDrawList* list, int digit, ImVec2 pos, float height, ImU32 color,
                  float thickness)
{
  // Segments a b c d e f g, as on a calculator.
  static constexpr std::array<std::uint8_t, 10> SEGMENTS = {0x3F, 0x06, 0x5B, 0x4F, 0x66,
                                                            0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  const float w = height * 0.52f;
  const float h = height;
  const float lean = height * 0.16f;
  const auto at = [&](float x, float y) {  // x, y from 0 to 1, y down
    return ImVec2(pos.x + x * w + (1.0f - y) * lean, pos.y + y * h);
  };
  const float m = 0.08f;  // gap at the corners
  const std::array<std::array<ImVec2, 2>, 7> lines = {{
      {at(m, 0), at(1 - m, 0)},              // a
      {at(1, m), at(1, 0.5f - m)},           // b
      {at(1, 0.5f + m), at(1, 1 - m)},       // c
      {at(m, 1), at(1 - m, 1)},              // d
      {at(0, 0.5f + m), at(0, 1 - m)},       // e
      {at(0, m), at(0, 0.5f - m)},           // f
      {at(m, 0.5f), at(1 - m, 0.5f)},        // g
  }};
  const std::uint8_t on = SEGMENTS[std::clamp(digit, 0, 9)];
  for (int s = 0; s < 7; ++s)
  {
    if (on & (1 << s))
      list->AddLine(lines[s][0], lines[s][1], color, thickness);
  }
}
// The flame's colours: how hot, 0 to 1, from a deep red through red, orange
// and yellow to white.
inline ImVec4 Heat(float heat, float alpha)
{
  static constexpr std::array<float, 6> STOPS = {0.0f, 0.22f, 0.45f, 0.66f, 0.86f, 1.0f};
  static constexpr std::array<std::array<float, 3>, 6> COLOURS = {{{0.35f, 0.02f, 0.03f},
                                                                   {0.78f, 0.06f, 0.05f},
                                                                   {0.98f, 0.30f, 0.06f},
                                                                   {1.00f, 0.62f, 0.10f},
                                                                   {1.00f, 0.90f, 0.35f},
                                                                   {1.00f, 0.98f, 0.90f}}};
  heat = std::clamp(heat, 0.0f, 1.0f);
  std::size_t k = 1;
  while (k + 1 < STOPS.size() && heat > STOPS[k])
    ++k;
  const float f = (heat - STOPS[k - 1]) / (STOPS[k] - STOPS[k - 1]);
  const auto mix = [&](int ch) { return COLOURS[k - 1][ch] + (COLOURS[k][ch] - COLOURS[k - 1][ch]) * f; };
  return ImVec4(mix(0), mix(1), mix(2), std::clamp(alpha, 0.0f, 1.0f));
}

// The outline of one flame, pointing up: a round foot `width` across whose
// centre is `foot`, narrowing to its tip `height` above. Tongues climb its
// sides with `time` (each side out of step with the other, `seed` making
// one flame unlike another); `sway` bends the tip sideways, in widths.
inline void FlameOutline(std::vector<ImVec2>* points, ImVec2 foot, float width, float height,
                         double time, float seed, float sway)
{
  points->clear();
  if (width <= 0.5f || height <= 0.5f)
    return;
  const float r = width * 0.5f;
  const float t = static_cast<float>(time);
  // The foot: half a circle, from the right round the bottom to the left.
  constexpr int FOOT = 12;
  for (int i = 0; i <= FOOT; ++i)
  {
    const float a = PI * static_cast<float>(i) / FOOT;
    points->emplace_back(foot.x + std::cos(a) * r, foot.y + std::sin(a) * r * 0.85f);
  }
  // A side, from the foot (u 0) to the tip (u 1): narrowing, waving, and
  // with sharp tongues that climb it.
  constexpr int SIDE = 26;
  const auto side = [&](float u, float hand) {
    // Two trains of hooked tongues, out of step on each side.
    const float offset = hand > 0 ? 1.7f : 0.0f;
    const float big = std::pow(std::max(0.0f, std::sin(u * 13.0f - t * 10.0f + seed + offset)), 5.0f);
    const float small =
        std::pow(std::max(0.0f, std::sin(u * 29.0f - t * 15.0f + seed * 1.7f + offset)), 7.0f);
    const float tongue = (0.95f * big + 0.35f * small) * u * (1.0f - u) * 4.0f;
    const float wave = 1.0f + 0.1f * std::sin(u * 7.0f - t * 8.0f + seed * 1.3f + hand);
    const float half = r * std::pow(1.0f - u, 0.8f) * wave * (1.0f + tongue);
    const float bend = sway * width * 0.55f * u * u;
    // A tongue hooks upwards as it reaches out.
    const float lift = tongue * height * 0.07f;
    return ImVec2(foot.x + hand * half + bend, foot.y - u * height - lift);
  };
  for (int k = 1; k < SIDE; ++k)
    points->push_back(side(static_cast<float>(k) / SIDE, -1.0f));
  points->emplace_back(foot.x + sway * width * 0.55f, foot.y - height);
  for (int k = SIDE - 1; k >= 1; --k)
    points->push_back(side(static_cast<float>(k) / SIDE, 1.0f));
}

// Draws a flame (FlameOutline) filled in `fill`, with a darker edge.
inline void Flame(ImDrawList* list, ImVec2 foot, float width, float height, double time,
                  float seed, float sway, ImVec4 fill, ImVec4 edge)
{
  static thread_local std::vector<ImVec2> points;
  FlameOutline(&points, foot, width, height, time, seed, sway);
  if (points.size() < 3 || fill.w <= 0.002f)
    return;
  list->AddConcavePolyFilled(points.data(), static_cast<int>(points.size()),
                             ImGui::ColorConvertFloat4ToU32(fill));
  if (edge.w > 0.002f)
    list->AddPolyline(points.data(), static_cast<int>(points.size()),
                      ImGui::ColorConvertFloat4ToU32(edge), ImDrawFlags_Closed,
                      std::max(1.0f, width * 0.035f));
}

// A soft glow: `colour` in the middle fading to nothing at `radius` (a fan
// of triangles whose corners carry the colours, so there are no bands).
inline void Glow(ImDrawList* list, ImVec2 centre, float radius, ImVec4 colour)
{
  if (radius <= 0.5f || colour.w <= 0.002f)
    return;
  constexpr int SIDES = 40;
  const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
  ImVec4 rim = colour;
  rim.w = 0.0f;
  const ImU32 inner = ImGui::ColorConvertFloat4ToU32(colour);
  const ImU32 outer = ImGui::ColorConvertFloat4ToU32(rim);
  list->PrimReserve(SIDES * 3, SIDES + 1);
  const auto first = static_cast<ImDrawIdx>(list->_VtxCurrentIdx);
  list->PrimWriteVtx(centre, uv, inner);
  for (int i = 0; i < SIDES; ++i)
  {
    const float a = 2.0f * PI * static_cast<float>(i) / SIDES;
    list->PrimWriteVtx(ImVec2(centre.x + std::cos(a) * radius, centre.y + std::sin(a) * radius), uv,
                       outer);
  }
  for (int i = 0; i < SIDES; ++i)
  {
    list->PrimWriteIdx(first);
    list->PrimWriteIdx(static_cast<ImDrawIdx>(first + 1 + i));
    list->PrimWriteIdx(static_cast<ImDrawIdx>(first + 1 + (i + 1) % SIDES));
  }
}
}  // namespace mod_hud_draw

// The flame (style = flame), as described at the top: its foot where hud.ini
// puts the meter's centre, `c.size` setting how tall it grows.
inline void DrawFlameGauge(ImDrawList* list, const ModHudConfig& c, const GaugeLook& g,
                           ImVec2 origin, ImVec2 size)
{
  using namespace mod_hud_draw;
  const float unit = static_cast<float>(c.size) * size.y;  // the meter's radius
  const ImVec2 foot(origin.x + static_cast<float>(c.x) * size.x,
                    origin.y + static_cast<float>(c.y) * size.y + unit * 0.55f);
  const double time = g.time;
  const float t = static_cast<float>(time);
  const bool full = g.level >= g.levels;
  // How charged, all levels together, 0 to 1.
  const float charge =
      full ? 1.0f
           : std::clamp((static_cast<float>(g.level) + g.progress) / static_cast<float>(g.levels),
                        0.0f, 1.0f);
  const float a = g.alpha;
  // Hotter at each level; the last flickers faster.
  const float level_heat = static_cast<float>(g.level) / static_cast<float>(std::max(g.levels, 1));
  const float flicker = 0.5f + 0.5f * std::sin(t * (full ? 31.0f : 17.0f)) *
                                   std::sin(t * 7.3f + 1.1f);
  const float flare = 1.0f + 0.22f * g.flash;  // a new level: it flares up

  if (a > 0.002f)
  {
    // From a spark to a full flame: its size follows the charge.
    const float grow = std::sqrt(charge);
    const float height = unit * (0.45f + 2.15f * grow) * flare * (0.96f + 0.06f * flicker);
    const float width = unit * (0.42f + 0.78f * grow) * flare;
    const float sway = 0.18f * std::sin(t * 2.7f) + 0.08f * std::sin(t * 6.1f + 0.4f);

    Glow(list, ImVec2(foot.x, foot.y - height * 0.35f), width * (1.5f + 0.3f * flicker),
         Heat(0.4f + 0.35f * level_heat, a * (0.4f + 0.3f * g.flash)));
    // Three flames, one inside another: the outer one cooler.
    Flame(list, foot, width, height, time, 0.0f, sway, Heat(0.30f + 0.25f * level_heat, a),
          ImVec4(0.18f, 0.0f, 0.02f, 0.85f * a));
    Flame(list, ImVec2(foot.x, foot.y + width * 0.04f), width * 0.72f, height * 0.72f, time * 1.2,
          2.1f, sway * 1.2f, Heat(0.52f + 0.20f * level_heat + 0.2f * g.flash, a), ImVec4());
    Flame(list, ImVec2(foot.x, foot.y + width * 0.08f), width * 0.44f, height * 0.42f, time * 1.4,
          4.3f, sway * 1.4f, Heat(0.74f + 0.16f * level_heat + 0.2f * g.flash, a), ImVec4());
    // Dark pockets inside it, rising, as a drawn flame has.
    for (int i = 0; i < 2; ++i)
    {
      const float ph = std::fmod(t * 0.9f + static_cast<float>(i) * 0.5f, 1.0f);
      const float side = i == 0 ? -0.16f : 0.14f;
      const ImVec2 at(foot.x + side * width + sway * width * 0.3f * ph,
                      foot.y - height * (0.18f + 0.45f * ph));
      const float s = width * 0.2f * std::sin(ph * PI);
      Flame(list, at, s, s * 1.9f, time * 1.3, 7.0f + static_cast<float>(i), side,
            Heat(0.25f + 0.2f * level_heat, a * 0.85f), ImVec4());
    }
    if (full)
    {
      // The last level: a blue-white heart.
      Flame(list, ImVec2(foot.x, foot.y + width * 0.1f), width * 0.22f, height * 0.2f, time * 1.7,
            6.0f, sway, ImVec4(0.78f, 0.9f, 1.0f, a * (0.7f + 0.3f * flicker)), ImVec4());
    }

    // Bits flying off the tip, more of them the more it burns.
    const int bits = 1 + static_cast<int>(charge * 4.0f);
    for (int i = 0; i < bits; ++i)
    {
      const float ph = std::fmod(t * (1.1f + 0.15f * static_cast<float>(i)) + static_cast<float>(i) * 0.37f, 1.0f);
      const float side = (i % 2 == 0 ? 1.0f : -1.0f) * (0.15f + 0.1f * static_cast<float>(i % 3));
      const ImVec2 at(foot.x + sway * width * 0.55f + side * width * (0.4f + ph),
                      foot.y - height * (0.82f + 0.55f * ph));
      const float s = width * 0.2f * (1.0f - ph);
      Flame(list, at, s, s * 2.2f, time * 2.0, static_cast<float>(i) * 1.9f, side,
            Heat(0.55f + 0.3f * level_heat, a * (1.0f - ph)), ImVec4(0.18f, 0.0f, 0.02f, 0.6f * a * (1.0f - ph)));
    }

    // The spark it starts from: a bright point with four rays turning, until
    // the flame has caught.
    const float spark = std::clamp(1.0f - charge * 3.0f, 0.0f, 1.0f);
    if (spark > 0.0f)
    {
      const ImVec2 at(foot.x, foot.y - width * 0.2f);
      const float ray = unit * 0.5f * (0.8f + 0.4f * flicker);
      for (int r = 0; r < 4; ++r)
      {
        const float ang = t * 4.0f + static_cast<float>(r) * PI * 0.5f;
        list->AddLine(ImVec2(at.x - std::cos(ang) * ray, at.y - std::sin(ang) * ray),
                      ImVec2(at.x + std::cos(ang) * ray, at.y + std::sin(ang) * ray),
                      ImGui::ColorConvertFloat4ToU32(Heat(0.9f, spark * a)),
                      std::max(1.0f, unit * 0.04f));
      }
      list->AddCircleFilled(at, unit * 0.12f, ImGui::ColorConvertFloat4ToU32(Heat(1.0f, spark * a)), 16);
    }

    // The levels reached: a small diamond for each, under the flame, lit in
    // its colour.
    const float pip = unit * 0.11f;
    const float gap = pip * 3.2f;
    for (int k = 0; k < g.levels; ++k)
    {
      const ImVec2 at(foot.x + (static_cast<float>(k) - (g.levels - 1) * 0.5f) * gap,
                      foot.y + width * 0.42f + pip * 2.0f);
      const bool lit = k < g.level;
      const ImVec2 quad[4] = {ImVec2(at.x, at.y - pip), ImVec2(at.x + pip, at.y),
                              ImVec2(at.x, at.y + pip), ImVec2(at.x - pip, at.y)};
      list->AddConvexPolyFilled(quad, 4,
                                lit ? Color(c.colors[static_cast<std::size_t>(k)], a, 1.0f, 0.2f * g.flash)
                                    : IM_COL32(30, 18, 20, static_cast<int>(170 * a)));
      list->AddPolyline(quad, 4, Color(0xFFFFFF, (lit ? 0.6f : 0.2f) * a), ImDrawFlags_Closed,
                        std::max(1.0f, pip * 0.18f));
    }
  }

  // The release: the flame shoots up and spreads out as it goes, with bits
  // thrown all round and a ring of fire.
  if (g.burst > 0.0f && g.burst_level >= 1)
  {
    const float out = 1.0f - g.burst;
    const float heat = static_cast<float>(g.burst_level) / static_cast<float>(std::max(g.levels, 1));
    const float width = unit * (1.2f + 1.6f * out);
    const float height = unit * (2.6f + 2.4f * out);
    Glow(list, ImVec2(foot.x, foot.y - height * 0.3f), width * 1.6f, Heat(0.5f + 0.4f * heat, g.burst));
    Flame(list, foot, width, height, time * 2.0, 1.0f, 0.0f, Heat(0.45f + 0.35f * heat, g.burst * 0.9f),
          ImVec4(0.18f, 0.0f, 0.02f, 0.6f * g.burst));
    Flame(list, foot, width * 0.6f, height * 0.6f, time * 2.4, 3.0f, 0.0f,
          Heat(0.8f + 0.2f * heat, g.burst), ImVec4());
    list->AddCircle(ImVec2(foot.x, foot.y - unit * 0.6f), unit * (0.8f + 2.4f * out),
                    ImGui::ColorConvertFloat4ToU32(Heat(0.7f, g.burst)), 48,
                    std::max(1.5f, unit * 0.18f * g.burst));
    constexpr int THROWN = 10;
    for (int i = 0; i < THROWN; ++i)
    {
      const float ang = (static_cast<float>(i) + 0.5f) / THROWN * 2.0f * PI - PI * 0.5f;
      const float dist = unit * (0.6f + 2.8f * out);
      const ImVec2 at(foot.x + std::cos(ang) * dist, foot.y - unit * 0.6f + std::sin(ang) * dist);
      const float s = unit * 0.3f * g.burst;
      Flame(list, at, s, s * 2.0f, time * 3.0, static_cast<float>(i), 0.0f,
            Heat(0.6f + 0.3f * heat, g.burst), ImVec4());
    }
  }
}

// Letters of MAX, as strokes in a box from 0 to 1 (y down), for the bar.
inline void MaxWord(ImDrawList* list, ImVec2 pos, float height, ImU32 color, float thickness)
{
  const float w = height * 0.62f;
  const float lean = height * 0.16f;
  const float step = w + height * 0.22f;
  const auto at = [&](int letter, float x, float y) {
    return ImVec2(pos.x + static_cast<float>(letter) * step + x * w + (1.0f - y) * lean,
                  pos.y + y * height);
  };
  const ImVec2 m[5] = {at(0, 0, 1), at(0, 0, 0), at(0, 0.5f, 0.55f), at(0, 1, 0), at(0, 1, 1)};
  list->AddPolyline(m, 5, color, ImDrawFlags_None, thickness);
  const ImVec2 a[3] = {at(1, 0, 1), at(1, 0.5f, 0), at(1, 1, 1)};
  list->AddPolyline(a, 3, color, ImDrawFlags_None, thickness);
  list->AddLine(at(1, 0.24f, 0.62f), at(1, 0.76f, 0.62f), color, thickness);
  list->AddLine(at(2, 0, 0), at(2, 1, 1), color, thickness);
  list->AddLine(at(2, 1, 0), at(2, 0, 1), color, thickness);
}

// The bar under a sprite meter (bar = yes): one slanted segment per level,
// the one charging filling from the left in the colour of the level it goes
// to, the ones reached full; the level reached as a number on the left, and
// MAX on the right at the last. `middle` is its centre, `width` its length.
inline void DrawLevelBar(ImDrawList* list, const ModHudConfig& c, const GaugeLook& g, ImVec2 middle,
                         float width)
{
  using namespace mod_hud_draw;
  const int levels = std::max(g.levels, 1);
  const float a = std::max(g.alpha, g.burst);
  if (a <= 0.002f)
    return;
  const bool full = g.level >= g.levels;
  const float pulse = full ? 0.5f + 0.5f * std::sin(static_cast<float>(g.time) * 2.0f * PI * 3.0f) : 0.0f;
  const float h = width * 0.11f;               // the bar's height
  const float skew = h * 0.6f;                 // slant of each segment
  const float gap = h * 0.45f;
  const float digit_h = h * 2.3f;
  const float digit_w = digit_h * 0.52f + digit_h * 0.16f;
  const float digit_space = c.number ? digit_w + gap * 2.0f : 0.0f;  // number = no: none
  const float left = middle.x - (width + digit_space) * 0.5f + digit_space;
  const float top = middle.y - h * 0.5f;
  const float seg = (width - gap * static_cast<float>(levels - 1)) / static_cast<float>(levels);
  const auto color_of = [&](int k) {  // the colour of segment k (towards level k + 1)
    return c.colors.empty() ? 0xFFFFFFu : c.colors[static_cast<std::size_t>(std::clamp(k, 0, levels - 1)) % c.colors.size()];
  };
  // A parallelogram from x0 to x1 along the bar (its bottom edge), slanted forward.
  const auto quad = [&](float x0, float x1, ImU32 color) {
    if (x1 - x0 < 0.5f)
      return;
    const ImVec2 p[4] = {ImVec2(x0 + skew, top), ImVec2(x1 + skew, top), ImVec2(x1, top + h),
                         ImVec2(x0, top + h)};
    list->AddConvexPolyFilled(p, 4, color);
  };
  const float outline = std::max(1.0f, h * 0.12f);
  for (int k = 0; k < levels; ++k)
  {
    const float x0 = left + static_cast<float>(k) * (seg + gap);
    const float x1 = x0 + seg;
    // Backplate, a little bigger, and the empty segment.
    const ImVec2 back[4] = {ImVec2(x0 + skew - outline, top - outline), ImVec2(x1 + skew + outline, top - outline),
                            ImVec2(x1 + outline, top + h + outline), ImVec2(x0 - outline, top + h + outline)};
    list->AddConvexPolyFilled(back, 4, IM_COL32(4, 8, 6, static_cast<int>(190 * a)));
    quad(x0, x1, IM_COL32(40, 52, 46, static_cast<int>(200 * a)));
    // The fill: full for the levels reached, up to the charge for the next.
    float fill = 0.0f;
    if (k < g.level)
      fill = 1.0f;
    else if (k == g.level && !full)
      fill = std::clamp(g.progress, 0.0f, 1.0f);
    const std::uint32_t rgb = color_of(k);
    const bool just = g.flash > 0.0f && k == g.level - 1;   // the segment just completed
    const float white = (just ? 0.7f * g.flash : 0.0f) + 0.3f * pulse + (g.burst > 0.0f ? 0.6f * g.burst : 0.0f);
    if (fill > 0.0f)
    {
      quad(x0, x0 + seg * fill, Color(rgb, a, 1.0f, std::min(white, 1.0f)));
      // A soft glow around a full one.
      if (fill >= 1.0f)
      {
        const ImVec2 glow[4] = {ImVec2(x0 + skew - outline * 3, top - outline * 3),
                                ImVec2(x1 + skew + outline * 3, top - outline * 3),
                                ImVec2(x1 + outline * 3, top + h + outline * 3),
                                ImVec2(x0 - outline * 3, top + h + outline * 3)};
        list->AddPolyline(glow, 4, Color(rgb, 0.25f * a * (0.6f + 0.4f * pulse)), ImDrawFlags_Closed,
                          outline * 2.0f);
      }
    }
    // Its edge.
    const ImVec2 edge[4] = {ImVec2(x0 + skew, top), ImVec2(x1 + skew, top), ImVec2(x1, top + h),
                            ImVec2(x0, top + h)};
    list->AddPolyline(edge, 4, Color(fill >= 1.0f ? rgb : 0xFFFFFF, (fill >= 1.0f ? 0.9f : 0.35f) * a, 1.0f, 0.4f),
                      ImDrawFlags_Closed, outline);
  }
  // The level reached, on the left.
  if (c.number)
  {
    const ImVec2 digit_at(left - gap * 2.0f - digit_w, middle.y - digit_h * 0.5f);
    const std::uint32_t digit_rgb =
        c.number_color.value_or(g.level >= 1 ? color_of(g.level - 1) : 0xFFFFFFu);
    const float digit_a = (g.level >= 1 ? 1.0f : 0.45f) * a;
    const float pop = 1.0f + 0.25f * g.flash;
    const float dh = digit_h * pop;
    const ImVec2 dpos(digit_at.x - (dh - digit_h) * 0.3f, digit_at.y - (dh - digit_h) * 0.5f);
    Digit(list, g.level, dpos, dh, IM_COL32(0, 0, 0, static_cast<int>(200 * digit_a)), dh * 0.26f);
    Digit(list, g.level, dpos, dh, Color(digit_rgb, digit_a, 1.0f, 0.2f * g.flash + 0.3f * pulse), dh * 0.14f);
  }
  // MAX at the last level, on the right.
  if (full)
  {
    const float mh = h * 1.5f;
    const ImVec2 mpos(left + width + skew + gap * 1.5f, middle.y - mh * 0.5f);
    const std::uint32_t rgb = c.max_color.value_or(color_of(levels - 1));
    MaxWord(list, mpos, mh, IM_COL32(0, 0, 0, static_cast<int>(200 * a)), mh * 0.24f);
    MaxWord(list, mpos, mh, Color(rgb, a * (0.75f + 0.25f * pulse), 1.0f, 0.3f * pulse), mh * 0.12f);
  }
}

// The picture darkening towards its edges while the meter charges (vignette
// =): an ellipse, clear in the middle, darker outwards, more at each level and
// a little more at a new one; it fades with the meter.
inline void DrawVignette(ImDrawList* list, const ModHudConfig& c, const GaugeLook& g, ImVec2 origin,
                         ImVec2 size)
{
  using namespace mod_hud_draw;
  if (c.vignette <= 0.0 || size.x <= 0.0f || size.y <= 0.0f)
    return;
  const bool full = g.level >= g.levels;
  const float charge =
      full ? 1.0f
           : std::clamp((static_cast<float>(g.level) + g.progress) /
                            static_cast<float>(std::max(g.levels, 1)),
                        0.0f, 1.0f);
  const float dark = std::clamp(static_cast<float>(c.vignette) * g.alpha *
                                    (0.3f + 0.7f * charge + 0.25f * g.flash),
                                0.0f, 1.0f);
  if (dark <= 0.003f)
    return;
  constexpr int SIDES = 48;
  constexpr float RADII[3] = {0.55f, 0.9f, 1.5f};  // of the picture's half width and height
  const float shade[3] = {0.0f, 0.6f * dark, dark};
  const ImVec2 centre(origin.x + size.x * 0.5f, origin.y + size.y * 0.5f);
  const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
  list->PushClipRect(origin, ImVec2(origin.x + size.x, origin.y + size.y), true);
  list->PrimReserve(SIDES * 12, SIDES * 3);
  const auto first = static_cast<ImDrawIdx>(list->_VtxCurrentIdx);
  for (int ring = 0; ring < 3; ++ring)
  {
    const ImU32 colour = IM_COL32(0, 0, 0, static_cast<int>(255.0f * shade[ring] + 0.5f));
    for (int i = 0; i < SIDES; ++i)
    {
      const float a = 2.0f * PI * static_cast<float>(i) / SIDES;
      list->PrimWriteVtx(ImVec2(centre.x + std::cos(a) * size.x * 0.5f * RADII[ring],
                                centre.y + std::sin(a) * size.y * 0.5f * RADII[ring]),
                         uv, colour);
    }
  }
  for (int band = 0; band < 2; ++band)
  {
    for (int i = 0; i < SIDES; ++i)
    {
      const auto a = static_cast<ImDrawIdx>(first + band * SIDES + i);
      const auto b = static_cast<ImDrawIdx>(first + band * SIDES + (i + 1) % SIDES);
      const auto outer_a = static_cast<ImDrawIdx>(a + SIDES);
      const auto outer_b = static_cast<ImDrawIdx>(b + SIDES);
      list->PrimWriteIdx(a);
      list->PrimWriteIdx(b);
      list->PrimWriteIdx(outer_b);
      list->PrimWriteIdx(a);
      list->PrimWriteIdx(outer_b);
      list->PrimWriteIdx(outer_a);
    }
  }
  list->PopClipRect();
}

// A sprite's sheet, ready to draw: its texture and its cells.
struct GaugeSprite
{
  ImTextureRef texture;
  SpriteGrid grid;
};

inline void DrawSpriteGauge(ImDrawList* list, const ModHudConfig& c, const GaugeLook& g,
                            ImVec2 origin, ImVec2 size, const GaugeSprite& sprite)
{
  const SpriteGrid& grid = sprite.grid;
  // A cell at full size, its middle at x, y.
  const float height = static_cast<float>(c.size) * size.y;
  const float width = height * static_cast<float>(grid.cell_width) /
                      static_cast<float>(std::max<std::uint32_t>(grid.cell_height, 1));
  const ImVec2 foot(origin.x + static_cast<float>(c.x) * size.x,
                    origin.y + static_cast<float>(c.y) * size.y + height * 0.5f);
  const int frame = SpriteFrame(grid, c.fps, g.time);
  // A stage's frame, `scale` times its size, its bottom middle at `at`.
  const auto draw = [&](int stage, ImVec2 at, float scale, float alpha) {
    alpha = std::clamp(alpha, 0.0f, 1.0f);
    if (alpha <= 0.002f || scale <= 0.0f)
      return;
    const SpriteCell cell = SpriteCellAt(grid, stage, frame);
    const float w = width * scale;
    const float h = height * scale;
    list->AddImage(sprite.texture, ImVec2(at.x - w * 0.5f, at.y - h), ImVec2(at.x + w * 0.5f, at.y),
                   ImVec2(cell.u0, cell.v0), ImVec2(cell.u1, cell.v1),
                   IM_COL32(255, 255, 255, static_cast<int>(255.0f * alpha + 0.5f)));
  };
  if (g.alpha > 0.002f)
  {
    const bool full = g.level >= g.levels;
    const float charge =
        full ? 1.0f
             : std::clamp((static_cast<float>(g.level) + g.progress) /
                              static_cast<float>(std::max(g.levels, 1)),
                          0.0f, 1.0f);
    // From under half its size to all of it; a new level makes it pop.
    const float scale = (0.45f + 0.55f * std::sqrt(charge)) * (1.0f + 0.15f * g.flash);
    const int stage = SpriteStage(grid, g.level);
    draw(stage, foot, scale, g.alpha);
    // The last level's pictures over the new ones, fading.
    if (g.flash > 0.0f && g.level >= 1)
    {
      const int before = SpriteStage(grid, g.level - 1);
      if (before != stage)
        draw(before, foot, scale, g.alpha * g.flash);
    }
  }
  // The release: the level's pictures grow, rise and fade.
  if (g.burst > 0.0f && g.burst_level >= 1)
  {
    const float out = 1.0f - g.burst;
    draw(SpriteStage(grid, g.burst_level), ImVec2(foot.x, foot.y - height * 0.25f * out),
         1.0f + 1.1f * out, g.burst * std::sqrt(g.burst));
  }
  // The bar, just under the flame's foot, always at its full size.
  if (c.bar)
    DrawLevelBar(list, c, g, ImVec2(foot.x, foot.y - height * 0.02f), width * 0.95f);
}

// Draws `look` for the meter `c`; the game's picture is the rectangle at
// `origin`, `size` pixels. A sprite meter needs its sheet (`sprite`): without
// it, it is drawn as a flame.
inline void DrawGauge(ImDrawList* list, const ModHudConfig& c, const GaugeLook& g, ImVec2 origin,
                      ImVec2 size, const GaugeSprite* sprite = nullptr)
{
  using namespace mod_hud_draw;
  // Under the meter, the picture darkening, with any look.
  DrawVignette(list, c, g, origin, size);
  if (c.style == GaugeStyle::Bar)
  {
    // Only the bar: its centre at x, y, its length `size` of the picture's height.
    if (std::max(g.alpha, g.burst) > 0.002f && g.levels > 0 && size.y > 0.0f)
      DrawLevelBar(list, c, g,
                   ImVec2(origin.x + static_cast<float>(c.x) * size.x,
                          origin.y + static_cast<float>(c.y) * size.y),
                   static_cast<float>(c.size) * size.y);
    return;
  }
  if (c.style == GaugeStyle::Sprite && sprite)
  {
    if (std::max(g.alpha, g.burst) > 0.002f && g.levels > 0 && size.y > 0.0f)
      DrawSpriteGauge(list, c, g, origin, size, *sprite);
    return;
  }
  if (c.style == GaugeStyle::Flame || c.style == GaugeStyle::Sprite)
  {
    if (std::max(g.alpha, g.burst) > 0.002f && g.levels > 0 && !c.colors.empty() && size.y > 0.0f)
      DrawFlameGauge(list, c, g, origin, size);
    return;
  }
  const float shown = std::max(g.alpha, g.burst);
  if (shown <= 0.002f || g.levels <= 0 || c.colors.empty() || size.y <= 0.0f)
    return;
  const float radius = static_cast<float>(c.size) * size.y;
  const ImVec2 center(origin.x + static_cast<float>(c.x) * size.x,
                      origin.y + static_cast<float>(c.y) * size.y);
  const float thick = 0.17f * radius;
  // From the bottom (118°) round the left (180°) to the top (242°): screen
  // angles, y down, so it opens to the right, towards the middle.
  const float start = 118.0f * PI / 180.0f;
  const float end = 242.0f * PI / 180.0f;
  const float span = end - start;
  constexpr int SEGMENTS = 12;
  const float step = span / SEGMENTS;
  const float gap = 2.6f * PI / 180.0f;
  const float a = g.alpha;
  const bool full = g.level >= g.levels;
  const auto color_of = [&](int level) {  // the colour filling towards `level` (1 up)
    return c.colors[static_cast<std::size_t>(std::clamp(level, 1, g.levels) - 1)];
  };
  // At the last level it pulses.
  const float pulse = full ? 0.5f + 0.5f * static_cast<float>(std::sin(g.time * 2 * PI * 4.0)) : 0.0f;

  const auto segments = [&](float from_fraction, float to_fraction, ImU32 color, float width,
                            float r) {
    for (int i = 0; i < SEGMENTS; ++i)
    {
      const float s0 = static_cast<float>(i) / SEGMENTS;
      const float s1 = static_cast<float>(i + 1) / SEGMENTS;
      const float lo = std::max(s0, from_fraction);
      const float hi = std::min(s1, to_fraction);
      if (hi <= lo)
        continue;
      const float a0 = start + i * step + gap * 0.5f;
      const float a1 = start + (i + 1) * step - gap * 0.5f;
      const float f0 = start + lo * span;
      const float f1 = start + hi * span;
      Arc(list, center, r, std::max(a0, f0), std::min(a1, f1), color, width);
    }
  };

  if (a > 0.002f)
  {
    // Backplate and empty segments.
    Arc(list, center, radius, start - 0.03f, end + 0.03f, IM_COL32(6, 8, 16, static_cast<int>(150 * a)),
        thick * 1.55f);
    segments(0.0f, 1.0f, IM_COL32(44, 52, 70, static_cast<int>(215 * a)), thick, radius);

    // The level already reached: its colour, dimmer, all round.
    if (g.level >= 1 && !full)
      segments(0.0f, 1.0f, Color(color_of(g.level), 0.85f * a, 0.55f), thick, radius);

    // The fill towards the next level (or all of it, at the last one).
    const std::uint32_t fill = full ? color_of(g.levels) : color_of(g.level + 1);
    const float upto = full ? 1.0f : g.progress;
    if (upto > 0.0f)
    {
      Arc(list, center, radius, start, start + upto * span, Color(fill, (0.16f + 0.12f * pulse) * a),
          thick * 2.6f);
      segments(0.0f, upto, Color(fill, a, 1.0f, 0.15f * pulse), thick, radius);
      if (!full)
      {
        // The tip: a bright line across the bar.
        const float tip = start + upto * span;
        const ImVec2 dir(std::cos(tip), std::sin(tip));
        list->AddLine(ImVec2(center.x + dir.x * (radius - thick * 0.75f), center.y + dir.y * (radius - thick * 0.75f)),
                      ImVec2(center.x + dir.x * (radius + thick * 0.75f), center.y + dir.y * (radius + thick * 0.75f)),
                      Color(fill, a, 1.0f, 0.7f), std::max(1.5f, thick * 0.22f));
      }
    }
    // Thin edges, as a frame.
    Arc(list, center, radius + thick * 0.78f, start, end, Color(0xFFFFFF, 0.22f * a), std::max(1.0f, thick * 0.08f));
    Arc(list, center, radius - thick * 0.78f, start, end, Color(0xFFFFFF, 0.12f * a), std::max(1.0f, thick * 0.06f));

    // The level reached, beside the arc.
    if (g.level >= 1)
    {
      const float height = radius * 0.56f;
      const ImVec2 pos(center.x - radius * 0.68f, center.y - height * 0.5f);
      const std::uint32_t rgb = color_of(g.level);
      Digit(list, g.level, pos, height, IM_COL32(4, 6, 12, static_cast<int>(170 * a)), height * 0.26f);
      Digit(list, g.level, pos, height, Color(rgb, 0.35f * a), height * 0.24f);
      Digit(list, g.level, pos, height, Color(rgb, a, 1.0f, 0.25f + 0.35f * pulse), height * 0.13f);
    }

    // A new level: the arc lights up, and a ring goes out.
    if (g.flash > 0.0f)
    {
      const std::uint32_t rgb = color_of(g.level);
      segments(0.0f, 1.0f, Color(rgb, g.flash * 0.9f * a, 1.0f, 0.6f), thick * (1.0f + 0.4f * g.flash), radius);
      Arc(list, center, radius * (1.0f + 0.45f * (1.0f - g.flash)), start - 0.15f, end + 0.15f,
          Color(rgb, g.flash * a), thick * 0.45f * g.flash + 1.0f);
    }
  }
  // The release: the arc in the colour it reached flies out and fades.
  if (g.burst > 0.0f && g.burst_level >= 1)
  {
    const std::uint32_t rgb = color_of(g.burst_level);
    const float out = 1.0f - g.burst;
    Arc(list, center, radius * (1.0f + 0.7f * out), start - 0.25f * out, end + 0.25f * out,
        Color(rgb, 0.35f * g.burst), thick * (2.4f - out));
    Arc(list, center, radius * (1.0f + 0.7f * out), start - 0.25f * out, end + 0.25f * out,
        Color(rgb, g.burst, 1.0f, 0.5f * g.burst), thick * (0.9f - 0.5f * out));
  }
}

// A letter from A to Z as strokes in a box from 0 to 1 (y down), leaning
// forward as the digits do: `pos` its top left, `height` its height.
inline void Letter(ImDrawList* list, char letter, ImVec2 pos, float height, ImU32 color,
                   float thickness)
{
  const float w = height * 0.62f;
  const float lean = height * 0.16f;
  const auto at = [&](float x, float y) {
    return ImVec2(pos.x + x * w + (1.0f - y) * lean, pos.y + y * height);
  };
  // Each stroke: its points, x and y in turn.
  const auto line = [&](std::initializer_list<float> xy) {
    std::vector<ImVec2> points;
    const float* v = xy.begin();
    for (std::size_t k = 0; k + 1 < xy.size(); k += 2)
      points.push_back(at(v[k], v[k + 1]));
    list->AddPolyline(points.data(), static_cast<int>(points.size()), color, ImDrawFlags_None,
                      thickness);
  };
  switch (letter)
  {
  case 'A': line({0, 1, 0.5f, 0, 1, 1}); line({0.24f, 0.62f, 0.76f, 0.62f}); break;
  case 'B': line({0, 1, 0, 0, 0.75f, 0, 0.9f, 0.22f, 0.75f, 0.48f, 0, 0.48f});
            line({0.75f, 0.48f, 1, 0.74f, 0.8f, 1, 0, 1}); break;
  case 'C': line({1, 0, 0, 0, 0, 1, 1, 1}); break;
  case 'D': line({0, 0, 0.7f, 0, 1, 0.3f, 1, 0.7f, 0.7f, 1, 0, 1}); line({0, 0, 0, 1}); break;
  case 'E': line({1, 0, 0, 0, 0, 1, 1, 1}); line({0, 0.5f, 0.75f, 0.5f}); break;
  case 'F': line({1, 0, 0, 0, 0, 1}); line({0, 0.5f, 0.75f, 0.5f}); break;
  case 'G': line({1, 0, 0, 0, 0, 1, 1, 1, 1, 0.55f, 0.55f, 0.55f}); break;
  case 'H': line({0, 0, 0, 1}); line({1, 0, 1, 1}); line({0, 0.5f, 1, 0.5f}); break;
  case 'I': line({0.5f, 0, 0.5f, 1}); line({0.15f, 0, 0.85f, 0}); line({0.15f, 1, 0.85f, 1}); break;
  case 'J': line({1, 0, 1, 1, 0, 1, 0, 0.7f}); break;
  case 'K': line({0, 0, 0, 1}); line({1, 0, 0, 0.55f, 1, 1}); break;
  case 'L': line({0, 0, 0, 1, 1, 1}); break;
  case 'M': line({0, 1, 0, 0, 0.5f, 0.55f, 1, 0, 1, 1}); break;
  case 'N': line({0, 1, 0, 0, 1, 1, 1, 0}); break;
  case 'O': line({0, 0, 1, 0, 1, 1, 0, 1, 0, 0}); break;
  case 'P': line({0, 1, 0, 0, 1, 0, 1, 0.52f, 0, 0.52f}); break;
  case 'Q': line({0, 0, 1, 0, 1, 1, 0, 1, 0, 0}); line({0.6f, 0.65f, 1.05f, 1.1f}); break;
  case 'R': line({0, 1, 0, 0, 1, 0, 1, 0.5f, 0, 0.5f, 1, 1}); break;
  case 'S': line({1, 0, 0, 0, 0, 0.5f, 1, 0.5f, 1, 1, 0, 1}); break;
  case 'T': line({0, 0, 1, 0}); line({0.5f, 0, 0.5f, 1}); break;
  case 'U': line({0, 0, 0, 1, 1, 1, 1, 0}); break;
  case 'V': line({0, 0, 0.5f, 1, 1, 0}); break;
  case 'W': line({0, 0, 0.22f, 1, 0.5f, 0.45f, 0.78f, 1, 1, 0}); break;
  case 'X': line({0, 0, 1, 1}); line({1, 0, 0, 1}); break;
  case 'Y': line({0, 0, 0.5f, 0.5f, 1, 0}); line({0.5f, 0.5f, 0.5f, 1}); break;
  case 'Z': line({0, 0, 1, 0, 0, 1, 1, 1}); break;
  default: break;
  }
}

// A word of letters (A to Z) from `pos` (its top left), `height` high; its
// width is LetterWordWidth.
inline float LetterWordWidth(std::size_t letters, float height)
{
  return letters == 0 ? 0.0f :
                        static_cast<float>(letters) * height * 0.62f +
                            static_cast<float>(letters - 1) * height * 0.24f + height * 0.16f;
}

inline void LetterWord(ImDrawList* list, std::string_view word, ImVec2 pos, float height,
                       ImU32 color, float thickness)
{
  const float step = height * 0.62f + height * 0.24f;
  for (std::size_t k = 0; k < word.size(); ++k)
    Letter(list, word[k], ImVec2(pos.x + static_cast<float>(k) * step, pos.y), height, color,
           thickness);
}

// Text of letters as written (a to z, A to Z) and spaces: capitals as
// LetterWord's, small letters at the foot of the line, about two thirds as
// tall (an l as tall as a capital). TextWidth is its width.
namespace mod_hud_draw
{
inline constexpr float SMALL = 0.66f;  // a small letter's height, of a capital's

inline float CharAdvance(char ch, float height)
{
  if (ch == ' ')
    return height * 0.45f;
  if (ch == 'l' || ch == '!')
    return height * 0.38f;
  if (ch >= 'a' && ch <= 'z')
    return height * SMALL * (0.62f + 0.26f);
  return height * (0.62f + 0.24f);
}

inline float TextWidth(std::string_view text, float height)
{
  float w = 0.0f;
  for (const char ch : text)
    w += CharAdvance(ch, height);
  return text.empty() ? 0.0f : w - height * 0.24f + height * 0.16f;
}

inline void Text(ImDrawList* list, std::string_view text, ImVec2 pos, float height, ImU32 color,
                 float thickness)
{
  float x = pos.x;
  for (const char ch : text)
  {
    if (ch == 'l')
    {
      // A tall stroke with a little foot, leaning as the rest.
      const float lean = height * 0.16f;
      const ImVec2 p[3] = {ImVec2(x + height * 0.08f + lean, pos.y),
                           ImVec2(x + height * 0.08f, pos.y + height),
                           ImVec2(x + height * 0.24f, pos.y + height)};
      list->AddPolyline(p, 3, color, ImDrawFlags_None, thickness);
    }
    else if (ch >= 'a' && ch <= 'z')
    {
      const float h = height * SMALL;
      Letter(list, static_cast<char>(ch - 'a' + 'A'), ImVec2(x, pos.y + height - h), h, color,
             thickness);
    }
    else if (ch == '!')
    {
      // A stroke and its dot, leaning as the rest.
      const float lean = height * 0.16f;
      const float mx = x + height * 0.12f;
      list->AddLine(ImVec2(mx + lean, pos.y), ImVec2(mx + lean * 0.3f, pos.y + height * 0.70f), color,
                    thickness);
      list->AddCircleFilled(ImVec2(mx + lean * 0.05f, pos.y + height * 0.95f), thickness * 0.75f, color, 8);
    }
    else if (ch != ' ')
    {
      Letter(list, ch, ImVec2(x, pos.y), height, color, thickness);
    }
    x += CharAdvance(ch, height);
  }
}

// A level's number: a one as a stroke with its flag (a calculator's one
// reads as a colon this small), the others as Digit's.
inline void LevelNumber(ImDrawList* list, int number, ImVec2 pos, float height, ImU32 color,
                        float thickness)
{
  if (number != 1)
  {
    Digit(list, number, pos, height, color, thickness);
    return;
  }
  const float w = height * 0.52f;
  const float lean = height * 0.16f;
  const auto at = [&](float x, float y) {
    return ImVec2(pos.x + x * w + (1.0f - y) * lean, pos.y + y * height);
  };
  const ImVec2 p[3] = {at(0.3f, 0.25f), at(0.85f, 0.0f), at(0.85f, 1.0f)};
  list->AddPolyline(p, 3, color, ImDrawFlags_None, thickness);
}

// A number from 0 to 1 for `n`, always the same for the same n.
inline float Hash01(std::uint32_t n)
{
  n = (n << 13) ^ n;
  n = n * (n * n * 15731u + 789221u) + 1376312589u;
  return static_cast<float>(n & 0x7FFFFFFFu) / 2147483647.0f;
}

inline ImVec4 Rgba(std::uint32_t rgb, float alpha, float white = 0.0f)
{
  return ImGui::ColorConvertU32ToFloat4(Color(rgb, alpha, 1.0f, white));
}
}  // namespace mod_hud_draw

// The banner of a new level ([bar...] in hud.ini, level_up_text): `since`
// seconds after it. A slanted dark plate with edges of its colour wipes in
// from the left; the text shoots in after it with afterimages, lands with a
// flash, a shine runs across it, and then the text shoots out to the right as
// the plate wipes away the same way. Speed lines run through it all along.
inline void DrawLevelUpBanner(ImDrawList* list, std::string_view text, std::uint32_t rgb, double since,
                              float alpha, ImVec2 center, ImVec2 size, float letters = 0.06f)
{
  using namespace mod_hud_draw;
  constexpr float IN = 0.22f, LAND = 0.38f, HOLD_END = 1.2f, OUT = 0.32f;
  const float t = static_cast<float>(since);
  if (text.empty() || t < 0.0f || t > HOLD_END + OUT || alpha <= 0.002f)
    return;
  const auto ease_out = [](float x) {
    x = std::clamp(x, 0.0f, 1.0f);
    return 1.0f - (1.0f - x) * (1.0f - x) * (1.0f - x);
  };
  const auto ease_in = [](float x) {
    x = std::clamp(x, 0.0f, 1.0f);
    return x * x * x;
  };
  const float h = std::max(10.0f, size.y * letters);  // the letters
  const float tw = TextWidth(text, h);
  const float bw = tw + h * 3.0f;                   // the plate
  const float bh = h * 1.9f;
  const float slant = bh * 0.35f;
  const float left = center.x - (bw + slant) * 0.5f;
  const float top = center.y - bh * 0.5f, bottom = center.y + bh * 0.5f;
  // The plate's ends: its right end comes in, then its left end leaves.
  float x0 = left, x1 = left + bw;
  if (t < IN)
    x1 = left + bw * ease_out(t / IN);
  if (t > HOLD_END)
    x0 = left + bw * ease_in((t - HOLD_END) / OUT);
  if (x1 - x0 < 1.0f)
    return;
  const ImVec2 plate[4] = {ImVec2(x0 + slant, top), ImVec2(x1 + slant, top), ImVec2(x1, bottom), ImVec2(x0, bottom)};
  list->AddConvexPolyFilled(plate, 4, IM_COL32(6, 10, 8, static_cast<int>(205 * alpha)));
  // Its edges: a bright line of its colour on top and under it, and a thin
  // one further out.
  const float line = std::max(1.5f, h * 0.08f);
  list->AddLine(plate[0], plate[1], Color(rgb, alpha, 1.0f, 0.25f), line);
  list->AddLine(plate[3], plate[2], Color(rgb, alpha, 1.0f, 0.25f), line);
  const float out = h * 0.2f;
  list->AddLine(ImVec2(x0 + slant + out * 0.35f, top - out), ImVec2(x1 + slant + out * 0.35f, top - out),
                Color(rgb, 0.55f * alpha), std::max(1.0f, line * 0.5f));
  list->AddLine(ImVec2(x0 - out * 0.35f, bottom + out), ImVec2(x1 - out * 0.35f, bottom + out),
                Color(rgb, 0.55f * alpha), std::max(1.0f, line * 0.5f));
  // The wipe's edge, white, while it moves.
  if (t < IN)
    list->AddLine(plate[1], plate[2], Color(0xFFFFFF, alpha), line * 1.4f);
  else if (t > HOLD_END)
    list->AddLine(plate[0], plate[3], Color(0xFFFFFF, alpha), line * 1.4f);
  // Inside the plate from here.
  list->PushClipRect(ImVec2(x0, top), ImVec2(x1 + slant, bottom), true);
  // Speed lines running right.
  for (int i = 0; i < 12; ++i)
  {
    const float y = top + bh * (0.1f + 0.8f * Hash01(900u + static_cast<std::uint32_t>(i)));
    const float len = h * (1.2f + 3.0f * Hash01(950u + static_cast<std::uint32_t>(i)));
    const float speed = bw * (1.6f + 1.4f * Hash01(1000u + static_cast<std::uint32_t>(i)));
    const float x = left + std::fmod(t * speed + bw * Hash01(1050u + static_cast<std::uint32_t>(i)), bw + len) - len;
    list->AddLine(ImVec2(x, y), ImVec2(x + len, y), Color(rgb, 0.30f * alpha, 1.0f, 0.4f), std::max(1.0f, h * 0.035f));
  }
  // The text: shoots in from the left (a little past, and back), and out
  // to the right.
  float shift = 0.0f, moving = 0.0f;
  if (t < LAND)
  {
    const float x = std::clamp((t - 0.06f) / (LAND - 0.06f), 0.0f, 1.0f);
    const float back = 1.0f + 2.2f * (x - 1.0f) * (x - 1.0f) * (x - 1.0f) + 1.2f * (x - 1.0f) * (x - 1.0f);
    shift = -bw * 0.75f * (1.0f - back);
    moving = 1.0f - x;
  }
  else if (t > HOLD_END)
  {
    const float x = (t - HOLD_END) / OUT;
    shift = bw * 0.9f * ease_in(x);
    moving = -std::clamp(x * 2.0f, 0.0f, 1.0f);
  }
  const ImVec2 pos(center.x - tw * 0.5f + shift, center.y - h * 0.5f);
  // When it lands, the plate flashes in its colour.
  if (t >= LAND && t < LAND + 0.25f)
  {
    const float f = 1.0f - (t - LAND) / 0.25f;
    list->AddConvexPolyFilled(plate, 4, Color(rgb, 0.35f * f * alpha, 1.0f, 0.3f));
  }
  // Afterimages behind it while it moves, and its colours split a little.
  if (moving != 0.0f)
  {
    const float dir = moving > 0.0f ? -1.0f : 1.0f;  // they trail behind
    const float m = std::abs(moving);
    for (int j = 3; j >= 1; --j)
    {
      const ImVec2 ghost(pos.x + dir * h * 0.7f * static_cast<float>(j) * m, pos.y);
      Text(list, text, ghost, h, Color(rgb, alpha * m * 0.35f / static_cast<float>(j)), h * 0.13f);
    }
    Text(list, text, ImVec2(pos.x - h * 0.07f, pos.y), h, Color(0x00E5FF, 0.5f * alpha * m), h * 0.13f);
    Text(list, text, ImVec2(pos.x + h * 0.07f, pos.y), h, Color(0xFF2BD6, 0.5f * alpha * m), h * 0.13f);
  }
  Text(list, text, pos, h, IM_COL32(0, 0, 0, static_cast<int>(220 * alpha)), h * 0.28f);
  Text(list, text, pos, h, Color(rgb, alpha, 1.0f, 0.7f), h * 0.14f);
  // A shine runs across it once it has landed.
  const float sweep = (t - (LAND + 0.12f)) / 0.4f;
  if (sweep > 0.0f && sweep < 1.0f)
  {
    const float sx = pos.x - h + (tw + h * 2.0f) * sweep;
    const ImVec2 shine[4] = {ImVec2(sx + h * 0.5f, top), ImVec2(sx + h * 0.9f, top), ImVec2(sx + h * 0.1f, bottom),
                             ImVec2(sx - h * 0.3f, bottom)};
    list->AddConvexPolyFilled(shine, 4, Color(0xFFFFFF, 0.28f * alpha));
  }
  list->PopClipRect();
}

// A bar ([bar...] in hud.ini) over the game's picture (`origin`, `size`):
// along its length (u, from where it fills) and across it (v, from its outer
// edge), lying (leaning forward) or upright (leaning right towards its top).
// `language` is the launcher's ("en", "es", "ja"), for its warning.
inline void DrawBar(ImDrawList* list, const ModBarConfig& c, const BarLook& b, ImVec2 origin,
                    ImVec2 size, std::string_view language = "en")
{
  using namespace mod_hud_draw;
  const float a = b.alpha;
  if (a <= 0.002f)
    return;
  const float t = static_cast<float>(b.time);
  const bool up = c.vertical;
  // Its length (all of it, and what it has now: max_row / full) and thickness.
  const float whole = up ? static_cast<float>(c.height) * size.y : static_cast<float>(c.width) * size.x;
  const float length = whole * std::clamp(b.length, 0.05f, 1.0f);
  const float thick = std::max(2.0f, up ? static_cast<float>(c.width) * size.x
                                         : static_cast<float>(c.height) * size.y);
  const float skew = thick * 0.6f;
  const float outline = std::max(1.0f, thick * 0.10f);
  const float label_h = up ? std::max(thick * 1.6f, size.y * 0.02f) : thick * 1.05f;
  const float label_w = LetterWordWidth(c.label.size(), label_h);
  const float label_gap = c.label.empty() ? 0.0f : (up ? thick * 0.8f : thick * 0.6f);
  const float cx = origin.x + static_cast<float>(c.x) * size.x;
  const float cy = origin.y + static_cast<float>(c.y) * size.y;
  // The bar's own corner: where it starts filling, on its outer edge.
  // (It grows from there: placed as if it had all its length.)
  float left = cx, bottom = cy;
  if (up)
  {
    bottom = cy + whole * 0.5f;
    left = cx - (thick + skew) * 0.5f;
  }
  else
  {
    left = cx - (whole + skew + label_w + label_gap) * 0.5f + label_w + label_gap;
    bottom = cy - thick * 0.5f;  // here: its top
  }
  // A point at u along it and v across it.
  const auto at = [&](float u, float v) {
    if (up)
      return ImVec2(left + v + skew * (u / length), bottom - u);
    return ImVec2(left + u + skew * (1.0f - v / thick), bottom + v);
  };
  const auto quad = [&](float u0, float u1, float v0, float v1, ImU32 color) {
    if (u1 - u0 < 0.5f)
      return;
    const ImVec2 p[4] = {at(u0, v0), at(u1, v0), at(u1, v1), at(u0, v1)};
    list->AddConvexPolyFilled(p, 4, color);
  };
  const auto outline_of = [&](float grow, ImU32 color, float width) {
    const ImVec2 p[4] = {at(-grow, -grow), at(length + grow, -grow), at(length + grow, thick + grow),
                         at(-grow, thick + grow)};
    list->AddPolyline(p, 4, color, ImDrawFlags_Closed, width);
  };
  // A new level: a halo of light runs up it from its foot (`k` goes from 1
  // to 0: in the first part it climbs, then it opens at its end and fades).
  const float k = b.level_up;
  const float rise = k > 0.0f ? std::clamp((1.0f - k) / 0.45f, 0.0f, 1.0f) : 0.0f;
  const float climb = 1.0f - (1.0f - rise) * (1.0f - rise);  // fast, slowing at its end
  const float lit = k > 0.0f ? std::clamp(k / 0.55f, 0.0f, 1.0f) : 0.0f;  // how lit the bar is
  // How it looks now: low glows (slowly), empty blinks (faster).
  const float low = static_cast<float>(c.low);
  const float lowness = (!b.empty && low > 0.0f && b.fill < low) ? 1.0f - b.fill / low : 0.0f;
  const float glow = lowness > 0.0f ? 0.5f + 0.5f * std::sin(t * 2.0f * PI * 2.0f) : 0.0f;
  const float blink = b.empty ? (std::sin(t * 2.0f * PI * 4.0f) > 0.0f ? 1.0f : 0.35f) : 0.0f;
  const auto mix = [](std::uint32_t x, std::uint32_t y, float f) {
    const auto ch = [&](int shift) {
      const float p = static_cast<float>((x >> shift) & 0xFF);
      const float q = static_cast<float>((y >> shift) & 0xFF);
      return static_cast<std::uint32_t>(std::lround(p + (q - p) * std::clamp(f, 0.0f, 1.0f)));
    };
    return (ch(16) << 16) | (ch(8) << 8) | ch(0);
  };
  const std::uint32_t fill_rgb = b.empty ? c.empty_color : mix(c.color, c.low_color, lowness);
  // Backplate, the empty track, the fill.
  {
    const float g = outline * 2.0f;
    const ImVec2 p[4] = {at(-g, -g), at(length + g, -g), at(length + g, thick + g), at(-g, thick + g)};
    list->AddConvexPolyFilled(p, 4, IM_COL32(4, 8, 6, static_cast<int>(185 * a)));
  }
  quad(0, length, 0, thick, IM_COL32(36, 46, 42, static_cast<int>(200 * a)));
  if (b.empty)
    quad(0, length, 0, thick, Color(c.empty_color, 0.30f * a * blink));
  const float edge = length * b.fill;
  quad(0, edge, 0, thick, Color(fill_rgb, a, 1.0f, 0.15f * glow + 0.5f * b.gain));
  // A brighter band along its outer edge.
  quad(0, edge, 0, thick * 0.28f, Color(0xFFFFFF, 0.22f * a));
  // Where it fills, when it goes up: a white flash.
  if (b.gain > 0.0f && edge > 1.0f)
  {
    const float w = std::min(edge, thick * 2.5f);
    quad(edge - w, edge, 0, thick, Color(0xFFFFFF, 0.55f * a * b.gain));
  }
  // Marks every tenth.
  for (int m = 1; m < 10; ++m)
  {
    const float u = length * static_cast<float>(m) / 10.0f;
    const float k5 = (m == 5) ? 1.0f : 0.55f;
    list->AddLine(at(u, 0), at(u, thick * 0.35f * k5),
                  IM_COL32(0, 0, 0, static_cast<int>(150 * a)), std::max(1.0f, outline * 0.8f));
  }
  // Its edge: its colour, the low colour glowing while low, the empty one blinking.
  std::uint32_t edge_rgb = c.color;
  float edge_a = 0.85f;
  if (b.empty)
  {
    edge_rgb = c.empty_color;
    edge_a = 0.5f + 0.5f * blink;
  }
  else if (lowness > 0.0f)
  {
    edge_rgb = c.low_color;
    edge_a = 0.6f + 0.4f * glow;
  }
  outline_of(0.0f, Color(edge_rgb, edge_a * a, 1.0f, 0.2f), outline);
  if (lowness > 0.0f || b.empty)
    outline_of(outline * 3.0f, Color(edge_rgb, 0.3f * a * (b.empty ? blink : glow)), outline * 2.0f);
  // A new level, over it: the halo, a ring of light round the bar with its
  // glow and a trail under it; what it has passed shines, and at the end it
  // opens out from the bar's end and fades.
  if (k > 0.0f)
  {
    // Across and along the bar, as directions on the screen.
    const ImVec2 across = up ? ImVec2(1.0f, 0.0f) : ImVec2(0.0f, 1.0f);
    const ImVec2 along = up ? ImVec2(0.0f, -1.0f) : ImVec2(1.0f, 0.0f);
    const auto ring = [&](float u, float grow, ImU32 color, float width) {
      const ImVec2 mid = at(u, thick * 0.5f);
      const float rx = thick * (1.3f + grow), ry = thick * (0.45f + 0.3f * grow);
      constexpr int N = 24;
      std::array<ImVec2, N> p;
      for (int i = 0; i < N; ++i)
      {
        const float t2 = 2.0f * PI * static_cast<float>(i) / N;
        const float cx2 = std::cos(t2) * rx, cy2 = std::sin(t2) * ry;
        p[i] = ImVec2(mid.x + across.x * cx2 + along.x * cy2, mid.y + across.y * cx2 + along.y * cy2);
      }
      list->AddPolyline(p.data(), N, color, ImDrawFlags_Closed, width);
    };
    const float head = length * climb;
    // What it has passed shines, more just under it.
    quad(0, std::min(head, edge), 0, thick, Color(0xFFFFFF, 0.30f * a * lit));
    quad(std::max(0.0f, head - thick * 2.5f), std::min(head, edge), 0, thick, Color(0xFFFFFF, 0.45f * a * lit));
    if (rise < 1.0f)
    {
      // Climbing: its trail (fainter rings under it) and the ring itself.
      for (int t3 = 3; t3 >= 1; --t3)
      {
        const float back = head - thick * 1.6f * static_cast<float>(t3);
        if (back > 0.0f)
          ring(back, 0.0f, Color(c.color, a * 0.22f * (1.0f - 0.25f * t3), 1.0f, 0.4f), outline * 2.0f);
      }
      Glow(list, at(head, thick * 0.5f), thick * 3.2f, Rgba(c.color, 0.55f * a, 0.5f));
      ring(head, 0.0f, Color(c.color, 0.45f * a, 1.0f, 0.3f), outline * 3.5f);
      ring(head, 0.0f, Color(c.color, a, 1.0f, 0.85f), std::max(1.0f, outline * 1.2f));
    }
    else
    {
      // At its end: it opens out and fades.
      const float open = std::clamp((1.0f - k - 0.45f) / 0.55f, 0.0f, 1.0f);
      const float fade = 1.0f - open;
      Glow(list, at(length, thick * 0.5f), thick * (3.2f + 4.0f * open), Rgba(c.color, 0.5f * a * fade, 0.5f));
      ring(length, 2.5f * open, Color(c.color, a * fade, 1.0f, 0.7f), std::max(1.0f, outline * (1.2f + open)));
      ring(length, 1.2f * open, Color(c.color, 0.5f * a * fade, 1.0f, 0.4f), outline * 2.5f);
    }
  }
  // The label: on its left, or over it when upright.
  const std::uint32_t ink_rgb = b.empty ? c.empty_color : (lowness > 0.0f ? c.low_color : c.color);
  const ImU32 ink = Color(ink_rgb, a * (b.empty ? 0.5f + 0.5f * blink : 1.0f), 1.0f, 0.15f + 0.6f * k);
  const ImU32 shadow = IM_COL32(0, 0, 0, static_cast<int>(200 * a));
  if (!c.label.empty())
  {
    ImVec2 pos;
    if (up)
    {
      const ImVec2 top = at(length, thick * 0.5f);
      pos = ImVec2(top.x - label_w * 0.5f, top.y - label_gap - label_h);
    }
    else
    {
      pos = ImVec2(left - label_gap - label_w, cy - label_h * 0.5f);
    }
    LetterWord(list, c.label, pos, label_h, shadow, label_h * 0.26f);
    LetterWord(list, c.label, pos, label_h, ink, label_h * 0.13f);
  }
  // The level: its text and number beside its foot, on its right (upright)
  // or after its end (lying); the number pops when it goes up.
  if (b.level > 0)
  {
    const float lh = label_h * 0.82f;
    const float text_w = TextWidth(c.level_text, lh);
    const float space = c.level_text.empty() ? 0.0f : lh * 0.45f;
    ImVec2 pos;
    if (up)
    {
      const ImVec2 foot = at(0.0f, thick);
      pos = ImVec2(foot.x + thick * 0.9f, foot.y - lh);
    }
    else
    {
      const ImVec2 end = at(whole, 0.0f);
      pos = ImVec2(end.x + thick * 0.8f, cy - lh * 0.5f);
    }
    Text(list, c.level_text, pos, lh, shadow, lh * 0.26f);
    Text(list, c.level_text, pos, lh, ink, lh * 0.13f);
    const float pop = 1.0f + 0.6f * k;
    const float dh = lh * pop;
    const ImVec2 dpos(pos.x + text_w + space, pos.y - (dh - lh));
    LevelNumber(list, b.level, dpos, dh, shadow, dh * 0.26f);
    LevelNumber(list, b.level, dpos, dh, ink, dh * 0.13f);
  }
  // The warning: while critical, blinking (shown first), on its right
  // halfway up (upright) or over it (lying).
  const std::string_view warning = b.warning >= 0 ? BarWarningText(c, language) : std::string_view();
  if (!warning.empty() && std::fmod(b.warning, 0.5) < 0.32)
  {
    const float wh = label_h * 1.05f;
    const float ww = LetterWordWidth(warning.size(), wh);
    ImVec2 pos;
    if (up)
    {
      const ImVec2 mid = at(length * 0.55f, thick);
      pos = ImVec2(mid.x + thick * 1.6f, mid.y - wh * 0.5f);
    }
    else
    {
      const ImVec2 mid = at(length * 0.5f, 0.0f);
      pos = ImVec2(mid.x - ww * 0.5f, mid.y - thick * 0.9f - wh);
    }
    // On a dark plate with a red edge, as a sign.
    const float pad = wh * 0.35f;
    const float lean = (wh + 2.0f * pad) * 0.16f;
    const ImVec2 plate[4] = {ImVec2(pos.x - pad + lean, pos.y - pad), ImVec2(pos.x + ww + pad + lean, pos.y - pad),
                             ImVec2(pos.x + ww + pad, pos.y + wh + pad), ImVec2(pos.x - pad, pos.y + wh + pad)};
    list->AddConvexPolyFilled(plate, 4, IM_COL32(20, 2, 2, static_cast<int>(170 * a)));
    list->AddPolyline(plate, 4, Color(c.empty_color, 0.9f * a), ImDrawFlags_Closed, std::max(1.0f, wh * 0.08f));
    LetterWord(list, warning, pos, wh, shadow, wh * 0.26f);
    LetterWord(list, warning, pos, wh, Color(c.empty_color, a, 1.0f, 0.2f), wh * 0.13f);
  }
  // A new level: its banner.
  if (b.level_up_since >= 0)
  {
    DrawLevelUpBanner(list, BarLevelUpText(c, language), c.color, b.level_up_since, a,
                      ImVec2(origin.x + static_cast<float>(c.level_up_x) * size.x,
                             origin.y + static_cast<float>(c.level_up_y) * size.y),
                      size, static_cast<float>(c.level_up_size));
  }
}
// A [vignette...] section: the picture tinted towards its edges in its
// colour, as an ellipse clear in the middle, `strength` at its corners when
// the value is 1; and with `lines`, thin streaks of speed rushing out from
// around the middle to past the edges, new ones about 24 times a second.
inline void DrawScreenVignette(ImDrawList* list, const ModVignetteConfig& c, const VignetteLook& v,
                               ImVec2 origin, ImVec2 size)
{
  using namespace mod_hud_draw;
  const float amount = std::clamp(v.amount, 0.0f, 1.0f);
  if (amount <= 0.003f || size.x <= 0.0f || size.y <= 0.0f)
    return;
  const ImVec2 centre(origin.x + size.x * 0.5f, origin.y + size.y * 0.5f);
  list->PushClipRect(origin, ImVec2(origin.x + size.x, origin.y + size.y), true);
  // The tint: three rings from clear to all of it.
  const float tint = std::clamp(static_cast<float>(c.strength) * amount, 0.0f, 1.0f);
  if (tint > 0.003f)
  {
    constexpr int SIDES = 48;
    constexpr float RADII[3] = {0.6f, 0.95f, 1.5f};  // of the picture's half width and height
    const float shade[3] = {0.0f, 0.55f * tint, tint};
    const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
    list->PrimReserve(SIDES * 12, SIDES * 3);
    const auto first = static_cast<ImDrawIdx>(list->_VtxCurrentIdx);
    for (int ring = 0; ring < 3; ++ring)
    {
      const ImU32 colour = Color(c.color, shade[ring]);
      for (int i = 0; i < SIDES; ++i)
      {
        const float a = 2.0f * PI * static_cast<float>(i) / SIDES;
        list->PrimWriteVtx(ImVec2(centre.x + std::cos(a) * size.x * 0.5f * RADII[ring],
                                  centre.y + std::sin(a) * size.y * 0.5f * RADII[ring]),
                           uv, colour);
      }
    }
    for (int band = 0; band < 2; ++band)
    {
      for (int i = 0; i < SIDES; ++i)
      {
        const auto a = static_cast<ImDrawIdx>(first + band * SIDES + i);
        const auto b = static_cast<ImDrawIdx>(first + band * SIDES + (i + 1) % SIDES);
        list->PrimWriteIdx(a);
        list->PrimWriteIdx(b);
        list->PrimWriteIdx(static_cast<ImDrawIdx>(b + SIDES));
        list->PrimWriteIdx(a);
        list->PrimWriteIdx(static_cast<ImDrawIdx>(b + SIDES));
        list->PrimWriteIdx(static_cast<ImDrawIdx>(a + SIDES));
      }
    }
  }
  // The streaks: more, longer and brighter with the value.
  const int count = static_cast<int>(std::lround(48.0 * c.lines * amount));
  if (count > 0)
  {
    const auto tick = static_cast<std::uint32_t>(std::max(0.0, v.time * 24.0));
    const float half_x = size.x * 0.5f;
    const float half_y = size.y * 0.5f;
    for (int i = 0; i < count; ++i)
    {
      const std::uint32_t seed = tick * 2654435761u + static_cast<std::uint32_t>(i) * 40503u;
      const float angle = 2.0f * PI * Hash01(seed);
      const float inner = 0.62f + 0.3f * Hash01(seed ^ 0x9E37u) + 0.15f * (1.0f - amount);
      const float width = size.y * (0.002f + 0.006f * Hash01(seed ^ 0x51EDu)) * (0.5f + 0.5f * amount);
      const float alpha = std::clamp((0.25f + 0.55f * Hash01(seed ^ 0xA5A5u)) * amount, 0.0f, 1.0f);
      const ImVec2 dir(std::cos(angle), std::sin(angle));
      const ImVec2 tip(centre.x + dir.x * half_x * inner, centre.y + dir.y * half_y * inner);
      const ImVec2 out(centre.x + dir.x * half_x * 1.6f, centre.y + dir.y * half_y * 1.6f);
      // Thin at the tip, its width at the outer end, across the streak.
      float nx = -(out.y - tip.y);
      float ny = out.x - tip.x;
      const float len = std::sqrt(nx * nx + ny * ny);
      if (len <= 0.0f)
        continue;
      nx *= 0.5f * width / len;
      ny *= 0.5f * width / len;
      list->AddTriangleFilled(tip, ImVec2(out.x + nx, out.y + ny), ImVec2(out.x - nx, out.y - ny),
                              Color(c.lines_color, alpha));
    }
  }
  list->PopClipRect();
}
}  // namespace moderngekko::detail
