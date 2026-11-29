#pragma once

// How the in-game menu looks: the launcher's family laid out as a racing
// game's pause (see DrawGameMenu), drawn with an ImGui draw list so it needs
// nothing from Dolphin's on-screen interface (game_menu.cpp draws it on the
// game's frames).
// The texts are the launcher's translations (tools/launcher_text.hpp).

#include "button_glyphs.hpp"
#include "game_menu_controls.hpp"
#include "game_menu_state.hpp"
#include "launcher_arcade.hpp"
#include "launcher_look.hpp"
#include "launcher_text.hpp"
#include "moderngekko/runtime.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace moderngekko::detail
{
struct GameMenuFonts
{
  ImFont* regular = nullptr;  // ImGui's current font when null
  ImFont* bold = nullptr;     // the regular font when null
  // The big word behind the menu and the FPS counter's number: the game
  // selection screen's font (Teko), Latin only, so a text it can't draw
  // whole is drawn in bold. Bold when null.
  ImFont* display = nullptr;
};

// What moves on its own while the menu is open, kept by the caller from one
// frame to the next: the lime band sliding to the chosen row, the panel
// widening or narrowing for a page, a page's rows coming in.
struct GameMenuMotion
{
  double opened = -1.0;  // the opening it follows: another one starts over
  double last = 0.0;     // the last frame drawn
  float band_y = 0.0f;   // the band's top and its width, as they are now
  float band_width = 0.0f;
  float panel_width = 0.0f;
  MenuPage page = MenuPage::Main;
  double page_since = 0.0;  // when the page shown came in
};

// The buttons the hints at the bottom of the menu show for accepting and
// going back: the profile's, as the controller prints them or as keyboard
// keys, whichever of the two was used last.
struct GameMenuHints
{
  bool keys = false;  // the keyboard was used last
  frontend::ui::PadStyle style = frontend::ui::PadStyle::Xbox;
  // Nothing when the profile gives the pad (or the keyboard) none; the
  // other's is drawn then, or the controller's usual A and B.
  std::optional<PadHint> accept_pad;
  std::optional<PadHint> back_pad;
  std::string accept_key;  // English, as KeyName names it: "S", "Enter"
  std::string back_key;
};

// What the pages show besides their rows.
struct GameMenuContent
{
  // The Quick settings' rows, in the state's order.
  std::span<const QuickSetting> settings;
  // The Controls page: the emulated controller's name (its first column's
  // title), its rows, and the pad's own name (empty for a keyboard).
  std::string_view controls_title;
  std::span<const ControlsRow> controls;
  std::string_view controller_name;
  // In Netplay the game keeps running behind the menu, and leaving goes back
  // to the lobby instead of the launcher.
  bool netplay = false;
  GameMenuHints hints;
};

// A line at the bottom of the screen saying how a screenshot went, shown
// whether the menu is open or not.
struct GameMenuNotice
{
  enum class Kind
  {
    Working,
    Done,
    Failed,
  };
  std::string text;
  Kind kind = Kind::Working;
};

namespace game_menu_draw
{
inline ImU32 Colour(float r, float g, float b, float a)
{
  return ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, std::clamp(a, 0.0f, 1.0f)));
}

inline const char* ItemText(MenuItem item, bool netplay)
{
  using moderngekko::frontend::Tr;
  switch (item)
  {
  case MenuItem::Continue:
    return Tr("Continue");
  case MenuItem::QuickSettings:
    return Tr("Quick settings");
  case MenuItem::Controls:
    return Tr("See controls");
  case MenuItem::Screenshot:
    return Tr("Take screenshot");
  case MenuItem::Leave:
    return netplay ? Tr("Back to the lobby") : Tr("Back to the launcher");
  case MenuItem::Quit:
    return Tr("Quit game");
  case MenuItem::No:
    return Tr("No");
  case MenuItem::Yes:
    return Tr("Yes");
  case MenuItem::Setting:
    break;
  }
  return "";
}

// The name of a quick setting's row.
inline const char* SettingText(QuickSetting::Kind kind)
{
  using moderngekko::frontend::Tr;
  switch (kind)
  {
  case QuickSetting::Kind::Effect:
    return Tr("Visual effect");
  case QuickSetting::Kind::InternalResolution:
    return Tr("Internal resolution");
  case QuickSetting::Kind::GameVolume:
    return Tr("Game volume");
  case QuickSetting::Kind::Border:
    return Tr("4:3 borders");
  case QuickSetting::Kind::FpsCounter:
    return Tr("FPS counter");
  }
  return "";
}

// The line under the Quick settings rows for the chosen row: what its choice
// does, or what the row is about.
inline const char* SettingHint(const QuickSetting& setting, std::size_t chosen)
{
  using moderngekko::frontend::Tr;
  if (chosen < setting.choices.size() && !setting.choices[chosen].description.empty())
    return Tr(setting.choices[chosen].description.c_str());
  switch (setting.kind)
  {
  case QuickSetting::Kind::InternalResolution:
    return Tr("Higher looks sharper and needs a faster graphics card.");
  case QuickSetting::Kind::Border:
    return Tr("With a border, the 4:3 picture keeps its shape and the moving border fills the "
              "sides. In Netplay too, only you see your choice.");
  case QuickSetting::Kind::FpsCounter:
    return Tr("Frames per second and milliseconds per frame, small in a corner. It costs the "
              "game next to nothing.");
  case QuickSetting::Kind::Effect:
  case QuickSetting::Kind::GameVolume:
    break;
  }
  return nullptr;
}

// Draws a hint's button with its top left corner at min: the key when the
// keyboard was used last (or the pad has none), else the pad's button as the
// controller prints it, else fallback. Returns its width.
inline float DrawHintButton(ImDrawList* list, ImFont* font, ImVec2 min, float height,
                            const GameMenuHints& hints, const std::optional<PadHint>& pad,
                            const std::string& key, frontend::ui::PadButton fallback, float alpha)
{
  using moderngekko::frontend::Tr;
  namespace ui = frontend::ui;
  if (!key.empty() && (hints.keys || !pad))
    return ui::DrawKeyCap(list, font, min, height, Tr(key), alpha);
  if (pad && pad->kind == PadHint::Kind::Name)
    return ui::DrawPadLabel(list, font, min, height, Tr(pad->name.c_str()), alpha);
  ui::PadButton button = fallback;
  if (pad && pad->kind == PadHint::Kind::Face)
  {
    constexpr std::array<ui::PadButton, 4> faces = {ui::PadButton::South, ui::PadButton::East,
                                                    ui::PadButton::West, ui::PadButton::North};
    button = faces[static_cast<std::size_t>(std::clamp(pad->place, 0, 3))];
  }
  else if (pad)
  {
    button = pad->place == 0 ? ui::PadButton::LeftShoulder : ui::PadButton::RightShoulder;
  }
  return ui::DrawPadButton(list, font, min, height, hints.style, button, alpha);
}

// The names of a Controls row's inputs, translated and joined; what the page
// says instead when there are none or the profile was edited by hand.
inline std::string ControlNames(const std::vector<std::string>& names, bool custom, bool* none)
{
  using moderngekko::frontend::Tr;
  *none = false;
  if (custom)
    return Tr("edited by hand");
  std::string joined;
  for (const std::string& name : names)
  {
    if (!joined.empty())
      joined += ", ";
    joined += Tr(name.c_str());
  }
  if (joined.empty())
  {
    *none = true;
    return Tr("not set");
  }
  return joined;
}

// text cut to fit width, ending in "..." when it doesn't.
inline std::string FitText(ImFont* font, float size, std::string text, float width)
{
  if (font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str()).x <= width)
    return text;
  while (!text.empty())
  {
    // Back by one UTF-8 character.
    std::size_t end = text.size() - 1;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
      --end;
    text.resize(end);
    if (font->CalcTextSizeA(size, FLT_MAX, 0.0f, (text + "...").c_str()).x <= width)
      return text + "...";
  }
  return text;
}

// A small arrow pointing left or right, centred on a point.
inline void DrawArrow(ImDrawList* list, ImVec2 centre, float size, bool right, ImU32 colour)
{
  const float direction = right ? 1.0f : -1.0f;
  list->AddTriangleFilled(ImVec2(centre.x + direction * size * 0.5f, centre.y),
                          ImVec2(centre.x - direction * size * 0.5f, centre.y - size * 0.6f),
                          ImVec2(centre.x - direction * size * 0.5f, centre.y + size * 0.6f),
                          colour);
}
}  // namespace game_menu_draw

// How the menu looks, in the launcher's family (its nearly black glass, the
// logo's green-yellow, leaning capitals, the pad's own buttons) and laid out
// like a racing game's pause: a dark panel comes in from the left with a
// slanted, lit edge; the rows are big leaning capitals and the chosen one
// sits on a lime band that slides to it; behind, the game stays in sight on
// the right, under a big faint word (PAUSED) and the title screen's floor
// grid running toward the back; at the bottom, the launcher's bar with the
// buttons that work.
namespace game_menu_draw
{
namespace arcade = frontend::ui::arcade;

inline float EaseOut(float t)
{
  t = std::clamp(t, 0.0f, 1.0f);
  return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
}

// Whether font has a glyph for every character of text (UTF-8) past ASCII:
// the display font (Teko) has no Japanese, and the menu uses the bold one
// for a text it can't draw whole.
inline bool FontDrawsAll(ImFont* font, std::string_view text)
{
  if (!font)
    return false;
  const char* at = text.data();
  const char* const end = at + text.size();
  while (at < end)
  {
    unsigned int character = 0;
    const int length = ImTextCharFromUtf8(&character, at, end);
    if (length <= 0)
      return false;
    at += length;
    if (character >= 0x80 && (character > IM_UNICODE_CODEPOINT_MAX ||
                              !font->IsGlyphInFont(static_cast<ImWchar>(character))))
      return false;
  }
  return true;
}

// The x of the panel's slanted edge at y: it leans right as it goes down.
struct PanelEdge
{
  float middle = 0.0f;  // the x at half the panel's height
  float height = 0.0f;
  float lean = 0.16f;
  float At(float y) const { return middle + (y - height * 0.5f) * lean; }
};

// Lines toward the back, like the title screen's floor: from a vanishing
// point above `horizon`, fading out toward it, crossed by lines that run
// toward the back once every `period` seconds.
inline void DrawFloorGrid(ImDrawList* list, ImVec2 display, float horizon, float bottom,
                          float vanish_x, double now, float s, float alpha)
{
  if (alpha <= 0.0f || bottom <= horizon)
    return;
  const int first = list->VtxBuffer.Size;
  const ImU32 line = arcade::Colour(arcade::CHART);
  const float vanish_y = horizon - 60.0f * s;
  const float spacing = 96.0f * s;
  const float span = std::max(display.x, 1.0f) * 1.6f;
  for (float bx = vanish_x - span; bx <= vanish_x + span; bx += spacing)
  {
    const float t = (horizon - vanish_y) / (bottom - vanish_y);
    const ImVec2 top(vanish_x + (bx - vanish_x) * t, horizon);
    list->AddLine(top, ImVec2(bx, bottom), line, std::max(1.0f, 1.4f * s));
  }
  constexpr int ROWS = 9;
  constexpr double PERIOD = 1.6;
  const float phase = static_cast<float>(std::fmod(now / PERIOD, 1.0));
  for (int k = 0; k <= ROWS; ++k)
  {
    // From the front (1) to the back (0), each one a little nearer the back
    // as time goes; bunched toward the back, as in perspective.
    const float d = (static_cast<float>(k) + 1.0f - phase) / static_cast<float>(ROWS);
    if (d <= 0.0f || d > 1.0f)
      continue;
    const float y = horizon + (bottom - horizon) * d * d;
    list->AddLine(ImVec2(0.0f, y), ImVec2(display.x, y), line, std::max(1.0f, 1.2f * s));
  }
  const ImVec4 lime = arcade::CHART;
  arcade::ShadeY(list, first, horizon, bottom, ImVec4(lime.x, lime.y, lime.z, 0.0f),
                 ImVec4(lime.x, lime.y, lime.z, 0.20f * alpha));
}

// A few thin streaks racing right to left across the game, as speed lines.
inline void DrawStreaks(ImDrawList* list, float left, float right, float top, float bottom,
                        double now, float s, float alpha)
{
  if (alpha <= 0.0f || right <= left)
    return;
  constexpr int COUNT = 6;
  for (int i = 0; i < COUNT; ++i)
  {
    // Each its own height, length, speed and moment, the same every time.
    const float seed = static_cast<float>(i) * 0.6180339f;
    const float row = std::fmod(seed * 7.13f, 1.0f);
    const float length = (140.0f + 160.0f * std::fmod(seed * 3.7f, 1.0f)) * s;
    const double period = 1.7 + 0.9 * std::fmod(seed * 5.3f, 1.0f);
    const float t = static_cast<float>(std::fmod(now / period + seed, 1.0));
    const float travel = right - left + length * 2.0f;
    const float x = right + length - t * travel;
    const float y = top + (bottom - top) * row;
    const float fade = std::sin(t * 3.14159265f);
    const ImVec4 lime = arcade::CHART;
    list->AddRectFilledMultiColor(
        ImVec2(x, y), ImVec2(x + length, y + 2.0f * s),
        arcade::Colour(ImVec4(lime.x, lime.y, lime.z, 0.30f * fade * alpha)),
        arcade::Colour(ImVec4(lime.x, lime.y, lime.z, 0.0f)),
        arcade::Colour(ImVec4(lime.x, lime.y, lime.z, 0.0f)),
        arcade::Colour(ImVec4(lime.x, lime.y, lime.z, 0.30f * fade * alpha)));
  }
}

// A triangle pointing right, the band's arrowhead.
inline void DrawChevron(ImDrawList* list, ImVec2 centre, float size, ImU32 colour)
{
  list->AddTriangleFilled(ImVec2(centre.x - size * 0.35f, centre.y - size * 0.5f),
                          ImVec2(centre.x + size * 0.45f, centre.y),
                          ImVec2(centre.x - size * 0.35f, centre.y + size * 0.5f), colour);
}

inline ImU32 Mix(ImVec4 a, ImVec4 b, float t, float alpha)
{
  t = std::clamp(t, 0.0f, 1.0f);
  return arcade::Colour(ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t,
                               a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t),
                        alpha);
}
}  // namespace game_menu_draw

// Draws the open menu over a window of display pixels. now and opened are
// seconds on one clock: now, and when the menu opened. motion keeps what
// moves on its own from one frame to the next (the band, the panel's width,
// a page coming in).
inline void DrawGameMenu(ImDrawList* list, ImVec2 display, const GameMenuFonts& fonts,
                         const MenuState& state, const GameMenuContent& content, double now,
                         double opened, GameMenuMotion& motion)
{
  using moderngekko::frontend::Format;
  using moderngekko::frontend::Tr;
  using namespace game_menu_draw;
  if (!state.IsOpen() || display.x <= 0.0f || display.y <= 0.0f)
    return;
  ImFont* regular = fonts.regular ? fonts.regular : ImGui::GetFont();
  ImFont* bold = fonts.bold ? fonts.bold : regular;
  const std::span<const QuickSetting> settings = content.settings;
  const bool netplay = content.netplay;
  const MenuPage page = state.Page();
  const bool settings_page = page == MenuPage::QuickSettings;
  const bool controls_page = page == MenuPage::Controls;

  // Another opening starts everything over; a page change brings the new
  // page's rows in.
  const bool fresh = motion.opened != opened;
  if (fresh)
  {
    motion = {};
    motion.opened = opened;
    motion.last = now;
    motion.page = page;
    motion.page_since = opened;
  }
  if (motion.page != page)
  {
    motion.page = page;
    motion.page_since = now;
  }
  const float dt = static_cast<float>(std::clamp(now - motion.last, 0.0, 0.1));
  motion.last = now;
  const float follow = 1.0f - std::exp(-dt * 16.0f);
  const float opening = static_cast<float>(std::max(0.0, now - opened));
  const float fade = EaseOut(opening / 0.18f);
  const float enter = EaseOut(opening / 0.32f);
  const float page_in = EaseOut(static_cast<float>(now - motion.page_since) / 0.2f);

  // Sized for 1280x720 and scaled to the window, never so small it can't be read.
  const float s = std::max(0.7f, std::min(display.x / 1280.0f, display.y / 720.0f));
  const ImVec4 lime = arcade::CHART;
  const ImVec4 ink = arcade::INK;
  const ImVec4 white = arcade::WHITE;
  const ImU32 lime_colour = arcade::Colour(lime, fade);
  const ImU32 text_colour = arcade::Colour(white, 0.94f * fade);

  // What the page says: its title, a line under it.
  const char* title = "";
  const char* body = nullptr;
  std::string controller_line;
  switch (page)
  {
  case MenuPage::Main:
    title = netplay ? Tr("Menu") : Tr("Paused");
    if (netplay)
      body = Tr("The match keeps going while this menu is open.");
    break;
  case MenuPage::QuickSettings:
    title = Tr("Quick settings");
    body = Tr("Changes apply at once and are kept for next time.");
    break;
  case MenuPage::Controls:
    title = Tr("Controls");
    if (content.controller_name.empty())
    {
      body = Tr("Keyboard only");
    }
    else
    {
      controller_line = Format(Tr("Controller: %s"), std::string(content.controller_name).c_str());
      body = controller_line.c_str();
    }
    break;
  case MenuPage::ConfirmLeave:
    title = netplay ? Tr("Back to the lobby?") : Tr("Back to the launcher?");
    body = netplay ? Tr("The match ends for every player.") :
                     Tr("Progress the game hasn't saved will be lost.");
    break;
  case MenuPage::ConfirmQuit:
    title = Tr("Quit the game?");
    body = netplay ? Tr("The match ends for every player.") :
                     Tr("Progress the game hasn't saved will be lost.");
    break;
  }

  // The bar at the bottom, as the launcher's, rising in as the menu opens.
  const float bar_height = 52.0f * s;
  const float bar_top = display.y - bar_height + (1.0f - enter) * bar_height;

  // ---- Behind the panel: the game, darker toward the left, the grid, the
  // streaks and the big word.
  list->AddRectFilledMultiColor(ImVec2(0.0f, 0.0f), display, arcade::Colour(ink, 0.72f * fade),
                                arcade::Colour(ink, 0.34f * fade),
                                arcade::Colour(ink, 0.46f * fade),
                                arcade::Colour(ink, 0.80f * fade));

  // The panel's width: what the page needs, and the rows' room.
  const float pad_left = 56.0f * s;
  const float row_size = 30.0f * s;
  const auto items = state.Items();
  float wanted = 0.0f;
  if (settings_page)
    wanted = std::max(display.x * 0.46f, 640.0f * s);
  else if (controls_page)
    wanted = std::max(display.x * 0.6f, 780.0f * s);
  else
  {
    float widest = arcade::TextSize(bold, 40.0f * s, arcade::Capitals(title).c_str()).x;
    for (const MenuItem item : items)
      widest = std::max(widest,
                        arcade::TextSize(bold, row_size,
                                         arcade::Capitals(ItemText(item, netplay)).c_str())
                                .x +
                            70.0f * s);
    wanted = std::max(display.x * 0.34f, pad_left + widest + 90.0f * s);
  }
  wanted = std::min(wanted, display.x - 60.0f * s);
  if (fresh || motion.panel_width <= 0.0f)
    motion.panel_width = wanted;
  else
    motion.panel_width += (wanted - motion.panel_width) * follow;

  PanelEdge edge;
  edge.height = bar_top;
  edge.middle = motion.panel_width;
  // The panel slides in from the left as the menu opens.
  const float slide = -(1.0f - enter) * (motion.panel_width + 80.0f * s);

  // The grid and the streaks over the game, right of the panel.
  DrawFloorGrid(list, display, bar_top * 0.62f, bar_top, (edge.middle + display.x) * 0.5f, now, s,
                fade);
  DrawStreaks(list, edge.middle, display.x, bar_top * 0.18f, bar_top * 0.9f, now, s, fade);

  // The big word, faint, filling the space right of the panel.
  {
    const std::string word = arcade::Capitals(netplay ? Tr("Menu") : Tr("Paused"));
    ImFont* font = FontDrawsAll(fonts.display, word) ? fonts.display : bold;
    const float room = display.x - edge.At(bar_top * 0.3f) - 90.0f * s;
    float size = bar_top * 0.42f;
    const float width = arcade::TextSize(font, size, word.c_str()).x;
    if (width > room && width > 0.0f)
      size *= std::max(0.3f, room / width);
    const ImVec2 extent = arcade::TextSize(font, size, word.c_str());
    const ImVec2 at(display.x - 48.0f * s - extent.x - size * 0.16f + (1.0f - enter) * 70.0f * s,
                    bar_top * 0.04f);
    const int first = list->VtxBuffer.Size;
    arcade::AddLeaningText(list, font, size, at, arcade::Colour(lime), word.c_str());
    arcade::ShadeY(list, first, at.y, at.y + extent.y,
                   ImVec4(lime.x, lime.y, lime.z, 0.30f * fade),
                   ImVec4(lime.x, lime.y, lime.z, 0.04f * fade));
  }

  // ---- The panel, its slanted edge lit.
  {
    const ImVec2 a(slide, 0.0f);
    const ImVec2 b(slide + edge.At(0.0f), 0.0f);
    const ImVec2 c(slide + edge.At(bar_top), bar_top);
    const ImVec2 d(slide, bar_top);
    const int first = list->VtxBuffer.Size;
    list->AddQuadFilled(a, b, c, d, arcade::Colour(ink));
    arcade::ShadeY(list, first, 0.0f, bar_top,
                   ImVec4(ink.x * 2.4f, ink.y * 2.4f, ink.z * 2.4f, 0.95f * fade),
                   ImVec4(ink.x, ink.y, ink.z, 0.97f * fade));
    const float stripe = 4.0f * s;
    list->AddQuadFilled(b, ImVec2(b.x + stripe, b.y), ImVec2(c.x + stripe, c.y), c, lime_colour);
    const float gap = 12.0f * s;
    const float thin = 1.5f * s;
    list->AddQuadFilled(ImVec2(b.x + gap, b.y), ImVec2(b.x + gap + thin, b.y),
                        ImVec2(c.x + gap + thin, c.y), ImVec2(c.x + gap, c.y),
                        arcade::Colour(lime, 0.35f * fade));
  }

  // ---- The page: the title and its band, the line under it, the rows.
  const float content_alpha = fade * page_in;
  const float content_shift = slide - (1.0f - page_in) * 24.0f * s;
  const float title_size = 40.0f * s;
  const float body_size = 17.0f * s;
  const float row_height = settings_page ? 50.0f * s : 52.0f * s;
  const float row_gap = 6.0f * s;
  const float hint_size = 15.0f * s;
  // The rows reach the edge as it is at the top of the page.
  const float top_guess = std::max(48.0f * s, bar_top * 0.16f);
  const float inner = std::max(120.0f * s, edge.At(top_guess) - pad_left - 44.0f * s);
  const float x = pad_left;

  const std::string title_text = arcade::Capitals(title);
  float title_draw_size = title_size;
  {
    const float width = arcade::TextSize(bold, title_size, title_text.c_str()).x;
    if (width > inner && width > 0.0f)
      title_draw_size = title_size * std::max(0.5f, inner / width);
  }
  const ImVec2 body_extent =
      body ? regular->CalcTextSizeA(body_size, FLT_MAX, inner, body) : ImVec2(0.0f, 0.0f);

  // Under the settings' rows, room for two lines saying what the chosen one
  // does, so the page keeps its size from row to row.
  const char* setting_hint = nullptr;
  if (settings_page && state.Selected() < settings.size())
    setting_hint = SettingHint(settings[state.Selected()], state.Chosen(state.Selected()));
  const float setting_hint_height =
      settings_page ? 16.0f * s + regular->CalcTextSizeA(body_size, FLT_MAX, 0.0f, "A").y * 2.0f :
                      0.0f;

  // The Controls page: a line of column titles, then a row per button, as
  // tall as the page has room for. A column with nothing in any row is left
  // out.
  bool any_pad = false;
  bool any_keys = false;
  for (const ControlsRow& row : content.controls)
  {
    any_pad = any_pad || !row.pad.empty() || row.custom;
    any_keys = any_keys || !row.keys.empty();
  }
  if (!any_pad && !any_keys)
    any_pad = true;

  const float head_height = title_draw_size + 18.0f * s + (body ? 12.0f * s + body_extent.y : 0.0f) +
                            26.0f * s;
  float table_row_height = 30.0f * s;
  if (controls_page)
  {
    const float room = bar_top - 40.0f * s - head_height - 48.0f * s;
    const float rows = static_cast<float>(content.controls.size() + 1);
    table_row_height = std::clamp(room / std::max(rows, 1.0f), 20.0f * s, 30.0f * s);
  }
  const float table_size = std::min(18.0f * s, table_row_height * 0.62f);
  const float rows_height =
      controls_page ?
          table_row_height * static_cast<float>(content.controls.size() + 1) :
          static_cast<float>(items.size()) * (row_height + row_gap) - row_gap + setting_hint_height;
  // The page sits a little above the middle of the panel.
  float y = std::max(40.0f * s, (bar_top - head_height - rows_height) * 0.42f);

  // The title, in from the left with the panel, and its band.
  {
    const float in = EaseOut((opening - 0.04f) / 0.25f);
    const float tx = x + content_shift - (1.0f - in) * 40.0f * s;
    arcade::AddLeaningText(list, bold, title_draw_size, ImVec2(tx, y),
                           arcade::Colour(white, 0.97f * content_alpha * in), title_text.c_str());
    y += title_draw_size + 8.0f * s;
    arcade::AddLeaningBand(list, ImVec2(tx + 3.0f * s, y), ImVec2(tx + 64.0f * s, y + 5.0f * s),
                           arcade::Colour(lime, content_alpha * in), 0.4f);
    y += 10.0f * s;
    if (body)
    {
      y += 12.0f * s;
      list->AddText(regular, body_size, ImVec2(tx, y),
                    arcade::Colour(arcade::DIM, 0.70f * content_alpha * in), body, nullptr, inner);
      y += body_extent.y;
    }
    y += 26.0f * s;
  }

  if (controls_page)
  {
    const float in = EaseOut((opening - 0.08f) / 0.25f);
    const float cx = x + content_shift - (1.0f - in) * 40.0f * s;
    const float alpha = content_alpha * in;
    float label_width = bold->CalcTextSizeA(hint_size, FLT_MAX, 0.0f,
                                            std::string(content.controls_title).c_str())
                            .x;
    for (const ControlsRow& row : content.controls)
      label_width = std::max(
          label_width, bold->CalcTextSizeA(table_size, FLT_MAX, 0.0f, Tr(row.label.c_str())).x);
    label_width += 24.0f * s;
    const int columns = (any_pad ? 1 : 0) + (any_keys ? 1 : 0);
    const float column_gap = 16.0f * s;
    const float column_width =
        (inner - label_width - column_gap * static_cast<float>(columns - 1)) /
        static_cast<float>(columns);
    const float pad_x = cx + label_width;
    const float keys_x = any_pad ? pad_x + column_width + column_gap : pad_x;
    const auto middle = [&](ImFont* font, float size, const char* text, float row_y) {
      return row_y + (table_row_height - font->CalcTextSizeA(size, FLT_MAX, 0.0f, text).y) * 0.5f;
    };
    // The column titles, quieter than the rows.
    const std::string first_title = arcade::Capitals(content.controls_title);
    const ImU32 head = arcade::Colour(arcade::DIM, 0.62f * alpha);
    list->AddText(bold, hint_size, ImVec2(cx, middle(bold, hint_size, first_title.c_str(), y)),
                  head, first_title.c_str());
    if (any_pad)
    {
      const std::string text = arcade::Capitals(Tr("Controller"));
      list->AddText(bold, hint_size, ImVec2(pad_x, middle(bold, hint_size, text.c_str(), y)), head,
                    text.c_str());
    }
    if (any_keys)
    {
      const std::string text = arcade::Capitals(Tr("Keyboard"));
      list->AddText(bold, hint_size, ImVec2(keys_x, middle(bold, hint_size, text.c_str(), y)),
                    head, text.c_str());
    }
    y += table_row_height;
    for (std::size_t i = 0; i < content.controls.size(); ++i)
    {
      const ControlsRow& row = content.controls[i];
      // Every other row a little lighter, to follow a line across.
      if (i % 2 == 0)
        list->AddRectFilled(ImVec2(cx - 12.0f * s, y),
                            ImVec2(cx + inner + 12.0f * s, y + table_row_height),
                            arcade::Colour(white, 0.035f * alpha), 4.0f * s);
      const char* label = Tr(row.label.c_str());
      list->AddText(bold, table_size, ImVec2(cx, middle(bold, table_size, label, y)),
                    arcade::Colour(lime, alpha), label);
      const auto cell = [&](float cell_x, const std::vector<std::string>& names, bool custom) {
        bool none = false;
        const std::string text = FitText(regular, table_size,
                                         ControlNames(names, custom, &none), column_width);
        list->AddText(regular, table_size,
                      ImVec2(cell_x, middle(regular, table_size, text.c_str(), y)),
                      none ? arcade::Colour(arcade::DIM, 0.5f * alpha) :
                             arcade::Colour(white, 0.94f * alpha),
                      text.c_str());
      };
      if (any_pad)
        cell(pad_x, row.pad, row.custom);
      if (any_keys)
        cell(keys_x, row.keys, row.custom);
      y += table_row_height;
    }
  }

  // The rows: leaning capitals, the chosen one dark on the lime band that
  // slides to it. Each row comes in from the left, one after another, as
  // the menu opens.
  if (!items.empty())
  {
    const std::size_t chosen_row = std::min(state.Selected(), items.size() - 1);
    const float band_top_target = y + static_cast<float>(chosen_row) * (row_height + row_gap) +
                                  4.0f * s;
    const bool setting_chosen = items[chosen_row] == MenuItem::Setting;
    const float band_width_target =
        setting_chosen ?
            x + inner + 16.0f * s :
            arcade::TextSize(bold, row_size,
                             arcade::Capitals(ItemText(items[chosen_row], netplay)).c_str())
                    .x +
                x + 42.0f * s;
    if (fresh || motion.band_width <= 0.0f || page_in < 1.0f)
    {
      motion.band_y = band_top_target;
      motion.band_width = band_width_target;
    }
    else
    {
      motion.band_y += (band_top_target - motion.band_y) * follow;
      motion.band_width += (band_width_target - motion.band_width) * follow;
    }
    const float band_height = row_height - 8.0f * s;
    {
      const float in = EaseOut((opening - 0.08f) / 0.25f);
      const float left = content_shift - 20.0f * s - (1.0f - in) * 60.0f * s;
      const float right = content_shift + motion.band_width;
      arcade::AddLeaningBand(list, ImVec2(left, motion.band_y),
                             ImVec2(right, motion.band_y + band_height),
                             arcade::Colour(lime, content_alpha * in), 0.3f);
      if (!setting_chosen)
        DrawChevron(list,
                    ImVec2(right + band_height * 0.15f + 14.0f * s, motion.band_y + band_height * 0.5f),
                    14.0f * s, arcade::Colour(lime, content_alpha * in));
    }

    for (std::size_t i = 0; i < items.size(); ++i)
    {
      const float in = EaseOut((opening - 0.08f - 0.035f * static_cast<float>(i)) / 0.24f);
      const float rx = x + content_shift - (1.0f - in) * 50.0f * s;
      const float alpha = content_alpha * in;
      // How much of the band is on this row: its text turns dark as the band
      // arrives and light as it leaves.
      const float band_here =
          1.0f - std::clamp(std::abs(motion.band_y - (y + 4.0f * s)) / (row_height * 0.6f), 0.0f,
                            1.0f);
      const ImU32 colour = Mix(ImVec4(white.x, white.y, white.z, 0.78f), ink, band_here, alpha);
      const bool setting = items[i] == MenuItem::Setting && i < settings.size();
      const float size = setting ? 22.0f * s : row_size;
      const std::string text =
          arcade::Capitals(setting ? SettingText(settings[i].kind) : ItemText(items[i], netplay));
      const ImVec2 extent = arcade::TextSize(bold, size, text.c_str());
      const float text_y = y + (row_height - extent.y) * 0.5f;
      arcade::AddLeaningText(list, bold, size, ImVec2(rx + 6.0f * s, text_y), colour, text.c_str());
      if (setting)
      {
        // The choice at the right end of the row, between arrows on the
        // chosen row; an arrow fades where the choices end.
        const QuickSetting& row = settings[i];
        const std::size_t chosen = state.Chosen(i);
        const char* value =
            chosen < row.choices.size() ? Tr(row.choices[chosen].label.c_str()) : "";
        const float value_size = 20.0f * s;
        const ImVec2 value_extent = bold->CalcTextSizeA(value_size, FLT_MAX, 0.0f, value);
        const float arrow = 9.0f * s;
        const bool lit = i == state.Selected();
        const float right_edge = rx + inner - 4.0f * s;
        const float value_x = right_edge - (lit ? arrow + 12.0f * s : 0.0f) - value_extent.x;
        const float value_y = y + (row_height - value_extent.y) * 0.5f;
        list->AddText(bold, value_size, ImVec2(value_x, value_y),
                      Mix(lime, ink, band_here, alpha), value);
        if (lit)
        {
          const float middle = y + row_height * 0.5f;
          const ImU32 on = arcade::Colour(ink, alpha);
          const ImU32 off = arcade::Colour(ink, 0.25f * alpha);
          DrawArrow(list, ImVec2(value_x - 12.0f * s - arrow * 0.5f, middle), arrow, false,
                    chosen > 0 ? on : off);
          DrawArrow(list, ImVec2(right_edge - arrow * 0.5f, middle), arrow, true,
                    chosen + 1 < row.choices.size() ? on : off);
        }
      }
      y += row_height + row_gap;
    }
    y -= row_gap;
    if (settings_page)
    {
      y += 16.0f * s;
      if (setting_hint)
        list->AddText(regular, body_size, ImVec2(x + content_shift, y),
                      arcade::Colour(arcade::DIM, 0.66f * content_alpha), setting_hint, nullptr,
                      inner);
    }
  }

  // ---- The bar at the bottom: the launcher's, nearly black with its lime
  // line, and the buttons that work here: accepting and going back with the
  // profile's buttons, as the controller prints them (Xbox's green A,
  // PlayStation's cross...) or as keyboard keys, whichever was used last;
  // the D-pad's left and right on the settings.
  list->AddRectFilled(ImVec2(0.0f, bar_top), ImVec2(display.x, display.y + bar_height),
                      arcade::Colour(ink, 0.94f * fade));
  list->AddRectFilled(ImVec2(0.0f, bar_top), ImVec2(display.x, bar_top + 3.0f * s), lime_colour);
  const float badge_radius = 11.0f * s;
  const float hint_y = bar_top + 3.0f * s + (bar_height - 3.0f * s) * 0.5f - badge_radius;
  float hint_x = pad_left;
  const auto hint_text = [&](const char* text) {
    const std::string upper = arcade::Capitals(text);
    const ImVec2 extent = bold->CalcTextSizeA(hint_size, FLT_MAX, 0.0f, upper.c_str());
    list->AddText(bold, hint_size, ImVec2(hint_x, hint_y + badge_radius - extent.y * 0.5f),
                  text_colour, upper.c_str());
    hint_x += extent.x + 26.0f * s;
  };
  const auto hint = [&](const std::optional<PadHint>& pad, const std::string& key,
                        frontend::ui::PadButton fallback, const char* text) {
    hint_x += DrawHintButton(list, bold, ImVec2(hint_x, hint_y), badge_radius * 2.0f,
                             content.hints, pad, key, fallback, fade) +
              8.0f * s;
    hint_text(text);
  };
  if (settings_page)
  {
    const ImU32 grey = arcade::Colour(white, 0.82f * fade);
    const float arrow = badge_radius * 0.9f;
    DrawArrow(list, ImVec2(hint_x + arrow * 0.5f, hint_y + badge_radius), arrow, false, grey);
    DrawArrow(list, ImVec2(hint_x + arrow * 2.0f, hint_y + badge_radius), arrow, true, grey);
    hint_x += arrow * 2.5f + 8.0f * s;
    hint_text(Tr("Change"));
  }
  else if (!controls_page)
  {
    hint(content.hints.accept_pad, content.hints.accept_key, frontend::ui::PadButton::South,
         Tr("Accept"));
  }
  hint(content.hints.back_pad, content.hints.back_key, frontend::ui::PadButton::East,
       Tr("Go back"));
}
}  // namespace moderngekko::detail

namespace moderngekko::detail
{
// The notice line at the bottom of the screen, over the game or the menu
// (above the menu's bar), in the launcher's nearly black glass. alpha fades
// it out.
inline void DrawGameMenuNotice(ImDrawList* list, ImVec2 display, const GameMenuFonts& fonts,
                               const GameMenuNotice& notice, float alpha)
{
  using namespace game_menu_draw;
  if (notice.text.empty() || display.x <= 0.0f || display.y <= 0.0f)
    return;
  alpha = std::clamp(alpha, 0.0f, 1.0f);
  ImFont* font = fonts.regular ? fonts.regular : ImGui::GetFont();
  const float s = std::max(0.7f, std::min(display.x / 1280.0f, display.y / 720.0f));
  const float size = 17.0f * s;
  const float dot = 5.0f * s;
  const float padding_x = 18.0f * s;
  const float height = 40.0f * s;
  const std::string text = FitText(font, size, notice.text,
                                   display.x - 32.0f * s - padding_x * 2.0f - dot * 4.0f);
  const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str());
  const float width = padding_x * 2.0f + dot * 2.0f + 12.0f * s + extent.x;
  const ImVec2 min(std::floor((display.x - width) * 0.5f),
                   std::floor(display.y - 72.0f * s - height));
  const ImVec2 max(min.x + width, min.y + height);
  namespace arcade = frontend::ui::arcade;
  list->AddRectFilled(min, max, arcade::Colour(arcade::INK, 0.94f * alpha), height * 0.5f);
  list->AddRect(min, max, arcade::Colour(arcade::CHART, 0.35f * alpha), height * 0.5f, 0,
                std::max(1.0f, s));
  ImVec4 colour = arcade::CHART;
  if (notice.kind == GameMenuNotice::Kind::Done)
    colour = ImVec4(0.16f, 0.72f, 0.45f, 1.0f);
  else if (notice.kind == GameMenuNotice::Kind::Failed)
    colour = ImVec4(0.86f, 0.25f, 0.24f, 1.0f);
  list->AddCircleFilled(ImVec2(min.x + padding_x + dot, min.y + height * 0.5f), dot,
                        Colour(colour.x, colour.y, colour.z, alpha), 16);
  list->AddText(font, size,
                ImVec2(min.x + padding_x + dot * 2.0f + 12.0f * s,
                       min.y + (height - extent.y) * 0.5f),
                Colour(0.94f, 0.94f, 0.94f, alpha), text.c_str());
}
}  // namespace moderngekko::detail
