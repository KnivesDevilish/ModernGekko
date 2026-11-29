#pragma once

// The FPS counter: how many frames the game shows each second and how long
// each one takes, small in a corner of the picture, with a line of the last
// two seconds or so of frame times under a mark at 60 FPS. It replaces the
// FPS in the window's title, which a fullscreen game never showed.
//
// It costs the game next to nothing: a clock read per frame, and a few
// letters and one line added to the on-screen interface Dolphin draws over
// every frame anyway. The numbers change twice a second, so they can be
// read; the line moves with every frame.
//
// It hides while the in-game menu is open, and starts over when it closes,
// so the pause doesn't count as a slow frame.

#include "game_menu_draw.hpp"
#include "moderngekko/runtime.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdio>

namespace moderngekko::detail
{
class FpsCounter
{
public:
  using Clock = std::chrono::steady_clock;

  // From any thread: the launcher's choice when the game starts, and the
  // in-game menu's Quick settings while it runs.
  void SetCorner(FpsCounterCorner corner) { m_corner.store(corner); }
  FpsCounterCorner Corner() const { return m_corner.load(); }

  // On the video thread, before each frame is presented. hidden: the
  // in-game menu is open.
  void AddToFrame(const GameMenuFonts& fonts, bool hidden)
  {
    const FpsCounterCorner corner = m_corner.load();
    if (corner == FpsCounterCorner::Hidden || hidden)
    {
      StartOver();
      return;
    }
    Sample(Clock::now());
    Draw(ImGui::GetForegroundDrawList(), ImGui::GetIO().DisplaySize, fonts, corner);
  }

  // A frame shown at `now`.
  void Sample(Clock::time_point now)
  {
    if (m_has_last)
    {
      const double interval = std::chrono::duration<double>(now - m_last).count();
      // A long gap (a pause, a loading the game held the picture for) isn't
      // a frame time: the counting starts over after it.
      if (interval > GAP)
      {
        m_window_frames = 0;
        m_window_time = 0.0;
      }
      else
      {
        m_intervals[m_next] = static_cast<float>(interval);
        m_next = (m_next + 1) % m_intervals.size();
        m_count = std::min(m_count + 1, m_intervals.size());
        ++m_window_frames;
        m_window_time += interval;
        if (m_window_time >= WINDOW)
        {
          m_fps = static_cast<double>(m_window_frames) / m_window_time;
          m_ms = m_window_time * 1000.0 / static_cast<double>(m_window_frames);
          m_window_frames = 0;
          m_window_time = 0.0;
        }
      }
    }
    m_last = now;
    m_has_last = true;
  }

  void StartOver()
  {
    m_has_last = false;
    m_count = 0;
    m_next = 0;
    m_window_frames = 0;
    m_window_time = 0.0;
    m_fps = 0.0;
    m_ms = 0.0;
  }

  // The counter in its corner of a window of display pixels.
  void Draw(ImDrawList* list, ImVec2 display, const GameMenuFonts& fonts,
            FpsCounterCorner corner) const
  {
    namespace arcade = frontend::ui::arcade;
    if (display.x <= 0.0f || display.y <= 0.0f)
      return;
    ImFont* regular = fonts.regular ? fonts.regular : ImGui::GetFont();
    ImFont* bold = fonts.bold ? fonts.bold : regular;
    ImFont* number_font = fonts.display ? fonts.display : bold;
    const float s = std::max(0.7f, std::min(display.x / 1280.0f, display.y / 720.0f)) * 0.9f;

    // The numbers: "--" until the first half second is counted.
    char number[16];
    char ms[24];
    if (m_fps > 0.0)
    {
      std::snprintf(number, sizeof(number), "%d", static_cast<int>(std::lround(m_fps)));
      std::snprintf(ms, sizeof(ms), "%.1f ms", m_ms);
    }
    else
    {
      std::snprintf(number, sizeof(number), "--");
      std::snprintf(ms, sizeof(ms), "-- ms");
    }
    // Green-yellow at 60, amber when it drops, red when it falls far.
    const ImVec4 colour = m_fps <= 0.0 || m_fps >= 57.0 ? arcade::CHART :
                          m_fps >= 45.0                 ? ImVec4(1.0f, 0.76f, 0.23f, 1.0f) :
                                                          ImVec4(1.0f, 0.35f, 0.29f, 1.0f);

    const float number_size = 30.0f * s;
    const float small_size = 12.5f * s;
    const float height = 42.0f * s;
    const float pad = 11.0f * s;
    const float bar = 3.0f * s;
    // The number's room is that of "000", so the counter keeps its size.
    const float number_width = number_font->CalcTextSizeA(number_size, FLT_MAX, 0.0f, "000").x;
    const float label_width =
        std::max(bold->CalcTextSizeA(small_size, FLT_MAX, 0.0f, "FPS").x,
                 regular->CalcTextSizeA(small_size, FLT_MAX, 0.0f, "00.0 ms").x);
    const float graph_width = 66.0f * s;
    const float graph_height = height - pad * 1.6f;
    const float width =
        bar + pad + number_width + 8.0f * s + label_width + pad + graph_width + pad;

    const float margin = 14.0f * s;
    const bool left = corner == FpsCounterCorner::TopLeft || corner == FpsCounterCorner::BottomLeft;
    const bool top = corner == FpsCounterCorner::TopLeft || corner == FpsCounterCorner::TopRight;
    const ImVec2 min(left ? margin : display.x - margin - width,
                     top ? margin : display.y - margin - height);
    const ImVec2 max(min.x + width, min.y + height);

    list->AddRectFilled(min, max, arcade::Colour(arcade::INK, 0.82f), 6.0f * s);
    list->AddRectFilled(min, ImVec2(min.x + bar, max.y), arcade::Colour(colour), 6.0f * s,
                        ImDrawFlags_RoundCornersLeft);

    // The number, right-aligned in its room, and FPS and the milliseconds
    // beside it.
    float x = min.x + bar + pad;
    const ImVec2 number_extent = number_font->CalcTextSizeA(number_size, FLT_MAX, 0.0f, number);
    list->AddText(number_font, number_size,
                  ImVec2(x + number_width - number_extent.x,
                         min.y + (height - number_extent.y) * 0.5f),
                  arcade::Colour(colour), number);
    x += number_width + 8.0f * s;
    const float small_height = bold->CalcTextSizeA(small_size, FLT_MAX, 0.0f, "FPS").y;
    const float lines_top = min.y + (height - small_height * 2.0f - 2.0f * s) * 0.5f;
    list->AddText(bold, small_size, ImVec2(x, lines_top), arcade::Colour(arcade::WHITE, 0.92f),
                  "FPS");
    list->AddText(regular, small_size, ImVec2(x, lines_top + small_height + 2.0f * s),
                  arcade::Colour(arcade::DIM, 0.72f), ms);
    x += label_width + pad;

    // The frame times, oldest on the left: the mark is 60 FPS (16.7 ms),
    // halfway up; a frame twice as long reaches the top.
    const ImVec2 graph_min(x, min.y + (height - graph_height) * 0.5f);
    const ImVec2 graph_max(x + graph_width, graph_min.y + graph_height);
    const float mark_y = graph_max.y - graph_height * 0.5f;
    list->AddLine(ImVec2(graph_min.x, mark_y), ImVec2(graph_max.x, mark_y),
                  arcade::Colour(arcade::WHITE, 0.18f), std::max(1.0f, s));
    if (m_count >= 2)
    {
      std::array<ImVec2, HISTORY> points{};
      const std::size_t first = (m_next + m_intervals.size() - m_count) % m_intervals.size();
      for (std::size_t i = 0; i < m_count; ++i)
      {
        const float interval = m_intervals[(first + i) % m_intervals.size()];
        const float height_part = std::clamp(interval / (2.0f / 60.0f), 0.0f, 1.0f);
        points[i] = ImVec2(graph_max.x - graph_width * static_cast<float>(m_count - 1 - i) /
                                             static_cast<float>(HISTORY - 1),
                           graph_max.y - graph_height * height_part);
      }
      list->AddPolyline(points.data(), static_cast<int>(m_count), arcade::Colour(colour, 0.9f),
                        ImDrawFlags_None, std::max(1.0f, 1.3f * s));
    }
  }

private:
  static constexpr std::size_t HISTORY = 120;
  static constexpr double WINDOW = 0.5;  // seconds the numbers count over
  static constexpr double GAP = 0.25;    // longer than this isn't a frame

  std::atomic<FpsCounterCorner> m_corner{FpsCounterCorner::Hidden};
  bool m_has_last = false;
  Clock::time_point m_last{};
  std::array<float, HISTORY> m_intervals{};
  std::size_t m_next = 0;
  std::size_t m_count = 0;
  std::size_t m_window_frames = 0;
  double m_window_time = 0.0;
  double m_fps = 0.0;
  double m_ms = 0.0;
};
}  // namespace moderngekko::detail
