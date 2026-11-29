// The way from the PLAY page into the loading screen when LAUNCH is pressed
// over the title scene, as amounts in time (launcher_title.hpp draws the
// scene with them, launcher_transition.hpp times the rest after them): the
// page's buttons fade; the scene's sides (layout.txt's "launch split"
// layers: the green walls, the racers) open toward the window's edges like
// doors, leaving the white room, whose grids speed up; the logo ("launch
// logo") goes down to the middle; the camera rushes at it, blurred; a flash,
// and black, where the loading screen comes in. Apart from SDL and Dear
// ImGui, so tests/launcher_transition_test.cpp can check it.
#pragma once

#include <algorithm>

namespace moderngekko::frontend::ui::launch_motion
{
// From the press to the black under the flash's end.
constexpr float LENGTH = 1.7f;

struct Frame
{
  float pages = 1.0f;         // the page's interface, 1 to 0
  float open = 0.0f;          // the sides apart, 0 to 1 (out of the window)
  float logo = 0.0f;          // the logo's way to the middle, 0 to 1
  float zoom = 1.0f;          // how close the camera is, from 1
  float blur = 0.0f;          // the rush's blur, 0 to 1
  float flash = 0.0f;         // white over everything, 0 to 1
  float black = 0.0f;         // black under the flash, 0 to 1
  float grid_seconds = 0.0f;  // how far ahead the grids are (they speed up)
};

inline float Span(float t, float from, float to)
{
  return std::clamp((t - from) / (to - from), 0.0f, 1.0f);
}

inline float Smooth(float t)
{
  return t * t * (3.0f - 2.0f * t);
}

// `seconds` after the press.
inline Frame At(float seconds)
{
  const float t = std::max(seconds, 0.0f);
  Frame frame;
  frame.pages = 1.0f - Smooth(Span(t, 0.0f, 0.2f));
  // Slow, then fast, like doors pushed open.
  const float open = Span(t, 0.08f, 0.72f);
  frame.open = open * open;
  frame.logo = Smooth(Span(t, 0.15f, 0.85f));
  // The rush: faster and faster.
  const float rush = Span(t, 0.75f, 1.45f);
  frame.zoom = 1.0f + 2.4f * rush * rush;
  frame.blur = Smooth(Span(t, 0.8f, 1.4f));
  // The flash peaks at 1.42 s; under it the window has gone black.
  frame.flash = t < 1.42f ? Smooth(Span(t, 1.28f, 1.42f)) : 1.0f - Smooth(Span(t, 1.42f, LENGTH));
  frame.black = Smooth(Span(t, 1.36f, 1.48f));
  // The grids: from their own speed to five times it over the first 0.9 s,
  // then at five times; how far ahead that puts them.
  constexpr float RAMP = 0.9f;
  constexpr float FAST = 5.0f;
  frame.grid_seconds = t < RAMP ? (FAST - 1.0f) * t * t / (2.0f * RAMP)
                                : (FAST - 1.0f) * (RAMP * 0.5f + (t - RAMP));
  return frame;
}
}  // namespace moderngekko::frontend::ui::launch_motion
