#pragma once

// The parts of the mods' charge meters (mod_hud.hpp) that don't need Dolphin,
// so tests/mod_hud_test.cpp can check them: a mod's hud.ini, and what the
// meter shows from the words its code writes in the game's memory.
//
// hud.ini (in the mod's folder, next to patches.ini):
//
//   # Rows of four 32-bit words, one for each controller port (0 to 3):
//   heartbeat = 0x80B7FB00   # goes up each frame the mod's code runs
//   value = 0x80B7FB50       # how much is charged; 0 = not charging
//   # Words with the value each level starts at, from the first level up:
//   step = 0x80B7F010
//   step = 0x80B7F014
//   step = 0x80B7F018
//   # Optional: events (as in sounds.ini) that make the meter burst, as a
//   # release with the charge does.
//   event_count = 0x80B7FB20
//   event_id = 0x80B7FB30
//   burst_events = 5, 6, 7
//   # A word that only holds this value while the mod's code is in memory.
//   magic_address = 0x80B7FB40
//   magic_value = 0x534F4E44
//   # Which controller's meter (in Netplay, this computer's player of that
//   # number: 0 its first), where and how big: the centre as fractions of
//   # the game's picture (0 to 1), the radius as a fraction of its height.
//   port = 0
//   x = 0.48
//   y = 0.60
//   size = 0.10
//   # The colour filling towards each level (as many as steps; #RRGGBB).
//   color = #19E6FF
//   color = #FF2BD6
//   color = #FFE23B
//   # Optional, with any look: the picture darkens towards its edges while
//   # it charges, more at each level (0: never; 1: as dark as it gets).
//   vignette = 0.45
//   # Its look: arc (segments that fill, with the level as a digit), flame
//   # (a spark that grows into a flame, hotter at each level, and bursts) or
//   # sprite (the mod's own pictures, below).
//   style = arc
//
// style = sprite draws the mod's own pictures: a PNG in its folder, a sheet of
// cells of one size read along its rows, in `columns` columns: `stages` sets
// of `frames` cells, one set after another, each played over and over at
// `fps`. The meter shows the set of the level reached (the first while it
// charges towards level 1; the last past the sets), and grows with the
// charge from its bottom middle. Then x and y are the middle of a cell at
// full size, and size is its height, as a fraction of the picture's:
//
//   style = sprite
//   sprite = flame.png
//   frames = 18
//   columns = 9
//   stages = 4
//   fps = 12
//   # Optional: under it, a bar of one segment per level that fills as it
//   # charges (each in its level's colour), the level reached as a number
//   # beside it, and MAX at the last; the number's and MAX's colours (without
//   # them, the level's).
//   bar = yes
//   number_color = #FFFFFF
//   max_color = #FF2B2B
//   # Optional: without the level's number (only the bar and MAX).
//   number = no
//
// The meter shows while its port charges (value > 0, the heartbeat going),
// filling up to each step; it flashes at each new level, and fades out when
// the charge ends.
//
// A section whose name starts with "bar" adds a bar (each section, one more)
// that shows how full something is, such as the air of a mod's air gauge: a
// slanted bar that fills from the left, for as long as its heartbeat goes.
// Its keys are its own (the meter's are the lines outside those sections):
//
//   [bar aire]
//   heartbeat = 0x80B8B55C   # a row of four words, as the meter's
//   value = 0x80B8B56C       # a row of four floats: how full
//   max = 0x80B8B5AC         # one float: the value when it is full
//   # Or, when how much fits changes (levels): a row of four floats, one per
//   # port, and one float with the most it can ever be; the bar is as long as
//   # max_row / full of its length, and grows when it goes up.
//   max_row = 0x80B8B4A8
//   full = 0x80B8B4C8
//   # Optional: a row of four words with a level (1 to 9), written beside
//   # the bar's foot (on its right when upright, after its end when lying)
//   # after level_text (up to 6 letters, a to z or A to Z; empty: the number
//   # alone); when it goes up, a halo of light runs up the bar.
//   level = 0x80B8B498
//   level_text = Lvl
//   # Optional: when the level goes up, a banner sweeps across the picture
//   # from left to right with this text, in the launcher's language as the
//   # warning's (up to 16 letters from A to Z, spaces and "!"), centred at
//   # level_up_x and level_up_y (fractions of the picture; 0.5 and 0.3 if
//   # not said), its letters level_up_size tall (of the picture's height,
//   # 0.02 to 0.2; 0.06 if not said). None without a text.
//   level_up_text = LEVEL UP!
//   level_up_text_es = SUBES DE NIVEL!
//   level_up_size = 0.045
//   empty = 0x80B8B58C       # optional, a row of four words: not 0 = empty
//   magic_address = 0x80B8B558
//   magic_value = 0x41495245
//   port = 0
//   # Its centre as fractions of the picture, its length as a fraction of
//   # the picture's width and its height as a fraction of its height.
//   x = 0.50
//   y = 0.92
//   width = 0.30
//   height = 0.035
//   color = #2EE6FF          # full
//   low_color = #FFB31A      # what it turns towards below `low`
//   low = 0.25
//   empty_color = #FF2B2B    # it blinks in it while empty
//   label = AIR              # up to 6 letters (A to Z) on its left; none: no label
//   # Optional: upright, filling from the bottom; then width is how thick it
//   # is (of the picture's width), height how long (of its height), and the
//   # label goes over it.
//   vertical = yes
//   # Optional: a warning that blinks beside it while it is below `warning`
//   # (a fraction of what fits, as `low`) or empty, in the launcher's
//   # language: warning_text_<code> for that language ("en", "es", "ja"),
//   # warning_text otherwise (up to 10 letters from A to Z). None without
//   # a text.
//   warning = 0.2
//   warning_text = WARNING
//   warning_text_es = PELIGRO
//
// It flashes where it fills when it goes up, glows while low, and blinks
// while empty.
//
// A section whose name is "meter" and something more ([meter salto]) adds
// one more meter, with the same keys as the one outside the sections (a
// section named just [meter] is still that one). Any meter can also be
// style = bar: only the bar of bar = yes (one segment per level, the level
// as a number and MAX), its centre at x and y and its length `size` of the
// picture's height:
//
//   [meter salto]
//   heartbeat = 0x809300B8
//   value = 0x809300C8
//   step = 0x80930128
//   style = bar
//   x = 0.5
//   y = 0.74
//   size = 0.16
//
// A section whose name starts with "vignette" tints the picture towards its
// edges, as much as a row of floats from 0 to 1 says (a mod's nitro, say),
// with streaks of speed rushing out of the middle:
//
//   [vignette nitro]
//   heartbeat = 0x80B8B55C   # a row of four words, as the meter's
//   value = 0x80A62530       # a row of four floats, 0 to 1
//   magic_address = 0x808EECD8
//   magic_value = 0x809D0A9C
//   port = 0
//   strength = 0.5           # how strong at 1 (0 to 1)
//   color = #001A33          # its colour (#000000, black, if not said)
//   lines = 0.6              # optional: how many speed streaks at 1 (0: none)
//   lines_color = #FFFFFF
//
// It follows the value smoothly, and fades out when the heartbeat stops.
//
// A section whose name starts with "screen" changes the whole picture with a
// post-processing shader of the mod's (a .glsl file in its folder, in
// Dolphin's format), giving the shader's option `option` the value of a row
// of floats from 0 to 1, followed as a vignette's: shaking, colour fringes,
// a speed blur, whatever the shader does with it. SR-Source copies the
// shader to its Shaders folder and uses it when the launcher has no
// post-processing filter chosen (there can only be one); only the first
// such section of all the mods works.
//
//   [screen nitro]
//   heartbeat = 0x80B8B55C
//   value = 0x80A62530
//   magic_address = 0x808EECD8
//   magic_value = 0x809D0A9C
//   port = 0
//   shader = nitro.glsl
//   option = AMOUNT          # AMOUNT if not said

#include "mod_sounds_core.hpp"  // mod_sounds_text: Trim, ParseWord, ParseNumber, GoodAddress

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace moderngekko::detail
{
inline constexpr std::size_t MOD_HUD_MAX_STEPS = 8;

enum class GaugeStyle
{
  Arc,
  Flame,
  Sprite,
  Bar,  // only the bar of bar = yes
};

struct ModHudConfig
{
  std::uint32_t heartbeat = 0;
  std::uint32_t value = 0;
  std::vector<std::uint32_t> steps;  // addresses of the words with each level's value
  std::uint32_t event_count = 0;     // 0: no bursts
  std::uint32_t event_id = 0;
  std::vector<std::uint32_t> burst_events;
  std::uint32_t magic_address = 0;   // 0: none
  std::uint32_t magic_value = 0;
  int port = 0;
  double x = 0.48;
  double y = 0.60;
  double size = 0.10;
  std::vector<std::uint32_t> colors;  // 0xRRGGBB, one per step
  GaugeStyle style = GaugeStyle::Arc;
  // style = sprite: the sheet (a path in the mod's folder) and its cells.
  std::string sprite;
  int frames = 1;     // in each stage
  int columns = 0;    // 0: as many as frames
  int stages = 1;
  double fps = 12.0;
  bool bar = false;   // the bar and the level's number under a sprite
  bool number = true; // the level's number beside the bar (number = no: none)
  std::optional<std::uint32_t> number_color;  // the level's number (none: the level's colour)
  std::optional<std::uint32_t> max_color;     // MAX (none: the last level's colour)
  double vignette = 0.0;  // how dark the picture's edges get at the last level
};

// A sprite's file: a path inside the mod's folder, so not absolute and with
// no "..".
inline bool GoodSpritePath(std::string_view path)
{
  if (path.empty() || path[0] == '/' || path[0] == '\\' || path.find(':') != std::string_view::npos)
    return false;
  std::size_t from = 0;
  while (from <= path.size())
  {
    std::size_t end = path.find_first_of("/\\", from);
    if (end == std::string_view::npos)
      end = path.size();
    if (path.substr(from, end - from) == "..")
      return false;
    from = end + 1;
  }
  return true;
}

// The game's controller port a meter follows: in a game on one computer,
// hud.ini's port; in Netplay, this computer's player of that number (its
// ports in order, `local_ports`), or none (-1) when it has no such player,
// as a spectator: another computer's charge isn't this one's to show.
inline int MeterPort(int configured, bool netplay, const std::vector<int>& local_ports)
{
  if (!netplay)
    return configured;
  if (configured < 0 || static_cast<std::size_t>(configured) >= local_ports.size())
    return -1;
  return local_ports[static_cast<std::size_t>(configured)];
}

inline std::optional<std::uint32_t> ParseColor(std::string_view text)
{
  std::string t = mod_sounds_text::Trim(text);
  if (!t.empty() && t[0] == '#')
    t = t.substr(1);
  if (t.size() != 6)
    return std::nullopt;
  return mod_sounds_text::ParseWord("0x" + t);
}

// hud.ini split into the meter's lines and each bar's section ([bar...]),
// each as the whole text with the other lines left empty, so that a
// problem's line number is still hud.ini's.
struct HudIniParts
{
  std::string meter;
  bool meter_has_keys = false;  // a line with '=' outside the bars
  struct Bar
  {
    std::string name;
    std::string text;
  };
  std::vector<Bar> bars;
  std::vector<Bar> meters;     // [meter ...] sections: more meters
  std::vector<Bar> vignettes;  // [vignette ...] sections
  std::vector<Bar> screens;    // [screen ...] sections
};

inline HudIniParts SplitHudIni(std::string_view text)
{
  using namespace mod_sounds_text;
  HudIniParts parts;
  // The section the lines go to: none (the meter), or one of a list.
  std::vector<HudIniParts::Bar>* in_list = nullptr;
  std::size_t in_index = 0;
  std::size_t start = 0;
  std::size_t lines = 0;
  const auto all = [&parts](const auto& each) {
    for (auto* list : {&parts.bars, &parts.meters, &parts.vignettes, &parts.screens})
      for (std::size_t k = 0; k < list->size(); ++k)
        each(list, k, (*list)[k]);
  };
  while (start <= text.size())
  {
    std::size_t end = text.find('\n', start);
    if (end == std::string_view::npos)
      end = text.size();
    const std::string_view raw = text.substr(start, end - start);
    const std::string line = Trim(raw);
    if (!line.empty() && line[0] == '[')
    {
      std::string name = Trim(std::string_view(line).substr(1, line.find(']') == std::string::npos
                                                                     ? std::string::npos
                                                                     : line.find(']') - 1));
      std::string lower = name;
      std::transform(lower.begin(), lower.end(), lower.begin(),
                     [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
      in_list = nullptr;
      if (lower.rfind("bar", 0) == 0)
        in_list = &parts.bars;
      else if (lower.rfind("vignette", 0) == 0)
        in_list = &parts.vignettes;
      else if (lower.rfind("screen", 0) == 0)
        in_list = &parts.screens;
      else if (lower.rfind("meter", 0) == 0 && lower.size() > 5)
        in_list = &parts.meters;
      if (in_list)
      {
        in_list->push_back({name, std::string(lines, '\n')});
        in_index = in_list->size() - 1;
      }
    }
    else
    {
      if (!in_list && !line.empty() && line[0] != '#' && line[0] != ';' &&
          line.find('=') != std::string::npos)
        parts.meter_has_keys = true;
      all([&](const std::vector<HudIniParts::Bar>* list, std::size_t k, HudIniParts::Bar& part) {
        part.text += (list == in_list && k == in_index ? std::string(raw) : std::string());
      });
      parts.meter += (!in_list ? std::string(raw) : std::string());
    }
    all([](const std::vector<HudIniParts::Bar>*, std::size_t, HudIniParts::Bar& part) {
      part.text += '\n';
    });
    parts.meter += '\n';
    ++lines;
    start = end + 1;
  }
  return parts;
}

// Reads hud.ini's meter (its lines outside the bars' sections: SplitHudIni).
// Lines it doesn't understand go to `problems`; nullopt when what is left
// can't work.
inline std::optional<ModHudConfig> ParseHudIni(std::string_view text,
                                               std::vector<std::string>* problems)
{
  using namespace mod_sounds_text;
  ModHudConfig config;
  bool have_magic_value = false;
  std::size_t start = 0;
  int line_number = 0;
  while (start < text.size())
  {
    std::size_t end = text.find('\n', start);
    if (end == std::string_view::npos)
      end = text.size();
    std::string line = Trim(text.substr(start, end - start));
    start = end + 1;
    ++line_number;
    if (line.empty() || line[0] == '#' || line[0] == ';' || line[0] == '[')
      continue;
    const auto problem = [&](const std::string& why) {
      problems->push_back("line " + std::to_string(line_number) + ": " + why);
    };
    const std::size_t equals = line.find('=');
    if (equals == std::string::npos)
    {
      problem("no '=' in \"" + line + "\"");
      continue;
    }
    std::string key = Trim(std::string_view(line).substr(0, equals));
    std::string value(std::string_view(line).substr(equals + 1));
    for (std::size_t i = 1; i < value.size(); ++i)
    {
      // A comment after a space; a colour's '#' comes right after '=' or a space too,
      // so only " #" followed by a space or the end starts one.
      if ((value[i] == ';' || (value[i] == '#' && (i + 1 == value.size() || value[i + 1] == ' '))) &&
          std::isspace(static_cast<unsigned char>(value[i - 1])))
      {
        value.resize(i);
        break;
      }
    }
    value = Trim(value);
    std::transform(key.begin(), key.end(), key.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const auto address = [&](std::uint32_t* out) {
      const auto word = ParseWord(value);
      if (!word || !GoodAddress(*word))
        problem(key + ": \"" + value + "\" is not a 4-byte aligned address from 0x80000000 to 0x817FFFFC");
      else
        *out = *word;
    };
    const auto whole = [&](int* out, int low, int high) {
      const auto number = ParseNumber(value);
      if (!number || *number != std::floor(*number) || *number < low || *number > high)
        problem(key + ": \"" + value + "\" is not a whole number from " + std::to_string(low) +
                " to " + std::to_string(high));
      else
        *out = static_cast<int>(*number);
    };
    const auto fraction = [&](double* out, double low, double high) {
      const auto number = ParseNumber(value);
      if (!number || *number < low || *number > high)
        problem(key + ": \"" + value + "\" is not a number from " + std::to_string(low) + " to " +
                std::to_string(high));
      else
        *out = *number;
    };
    if (key == "heartbeat")
      address(&config.heartbeat);
    else if (key == "value")
      address(&config.value);
    else if (key == "step")
    {
      std::uint32_t step = 0;
      address(&step);
      if (step != 0 && config.steps.size() < MOD_HUD_MAX_STEPS)
        config.steps.push_back(step);
      else if (step != 0)
        problem("more than " + std::to_string(MOD_HUD_MAX_STEPS) + " steps");
    }
    else if (key == "event_count")
      address(&config.event_count);
    else if (key == "event_id")
      address(&config.event_id);
    else if (key == "burst_events")
    {
      std::size_t from = 0;
      while (from <= value.size())
      {
        std::size_t comma = value.find(',', from);
        if (comma == std::string::npos)
          comma = value.size();
        const auto number = ParseWord(std::string_view(value).substr(from, comma - from));
        if (number)
          config.burst_events.push_back(*number);
        else
          problem("burst_events: \"" + value + "\" is not a list of numbers");
        from = comma + 1;
      }
    }
    else if (key == "magic_address")
      address(&config.magic_address);
    else if (key == "magic_value")
    {
      if (const auto word = ParseWord(value))
      {
        config.magic_value = *word;
        have_magic_value = true;
      }
      else
      {
        problem("magic_value: \"" + value + "\" is not a 32-bit number");
      }
    }
    else if (key == "port")
    {
      double port = 0;
      fraction(&port, 0, 3);
      config.port = static_cast<int>(port);
    }
    else if (key == "vignette")
      fraction(&config.vignette, 0.0, 1.0);
    else if (key == "x")
      fraction(&config.x, 0.0, 1.0);
    else if (key == "y")
      fraction(&config.y, 0.0, 1.0);
    else if (key == "size")
      fraction(&config.size, 0.01, 0.5);
    else if (key == "color")
    {
      if (const auto color = ParseColor(value))
        config.colors.push_back(*color);
      else
        problem("color: \"" + value + "\" is not a colour as #RRGGBB");
    }
    else if (key == "style")
    {
      std::string style = value;
      std::transform(style.begin(), style.end(), style.begin(),
                     [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
      if (style == "arc")
        config.style = GaugeStyle::Arc;
      else if (style == "flame")
        config.style = GaugeStyle::Flame;
      else if (style == "sprite")
        config.style = GaugeStyle::Sprite;
      else if (style == "bar")
        config.style = GaugeStyle::Bar;
      else
        problem("style: \"" + value + "\" is not arc, flame, sprite or bar");
    }
    else if (key == "sprite")
    {
      if (GoodSpritePath(value))
        config.sprite = value;
      else
        problem("sprite: \"" + value + "\" is not a file in the mod's folder");
    }
    else if (key == "frames")
      whole(&config.frames, 1, 256);
    else if (key == "columns")
      whole(&config.columns, 1, 256);
    else if (key == "stages")
      whole(&config.stages, 1, 16);
    else if (key == "fps")
      fraction(&config.fps, 1.0, 60.0);
    else if (key == "number_color" || key == "max_color")
    {
      if (const auto color = ParseColor(value))
        (key == "max_color" ? config.max_color : config.number_color) = *color;
      else
        problem(key + ": \"" + value + "\" is not a colour as #RRGGBB");
    }
    else if (key == "bar" || key == "number")
    {
      std::string yes = value;
      std::transform(yes.begin(), yes.end(), yes.begin(),
                     [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
      bool* out = key == "bar" ? &config.bar : &config.number;
      if (yes == "yes" || yes == "true" || yes == "1" || yes == "on")
        *out = true;
      else if (yes == "no" || yes == "false" || yes == "0" || yes == "off")
        *out = false;
      else
        problem(key + ": \"" + value + "\" is not yes or no");
    }
    else
      problem("unknown key \"" + key + "\"");
  }
  bool ok = true;
  if (config.heartbeat == 0 || config.value == 0)
  {
    problems->push_back("heartbeat and value are needed");
    ok = false;
  }
  if (config.steps.empty())
  {
    problems->push_back("no steps");
    ok = false;
  }
  if (config.magic_address != 0 && !have_magic_value)
  {
    problems->push_back("magic_address without magic_value");
    ok = false;
  }
  if ((config.event_count == 0) != (config.event_id == 0))
  {
    problems->push_back("event_count and event_id go together");
    ok = false;
  }
  if (!ok)
    return std::nullopt;
  if (config.style == GaugeStyle::Sprite && config.sprite.empty())
  {
    problems->push_back("style = sprite without a sprite file: a flame instead");
    config.style = GaugeStyle::Flame;
  }
  // Colours: the ones missing, from a cyan-magenta-yellow set.
  static constexpr std::uint32_t DEFAULTS[] = {0x19E6FF, 0xFF2BD6, 0xFFE23B, 0x7CFF4F,
                                               0xFF7A1A, 0x8F6BFF, 0xFFFFFF, 0x19E6FF};
  while (config.colors.size() < config.steps.size())
    config.colors.push_back(DEFAULTS[config.colors.size() % std::size(DEFAULTS)]);
  config.colors.resize(config.steps.size());
  return config;
}

// A bar's section of hud.ini ([bar...]).
struct ModBarConfig
{
  std::string name;               // its section's, for messages
  std::uint32_t heartbeat = 0;    // a row of four words, one per port
  std::uint32_t value = 0;        // a row of four floats: how full
  std::uint32_t max = 0;          // one float: the value when it is full
  std::uint32_t max_row = 0;      // or a row of four floats (then full: the most it can be)
  std::uint32_t full = 0;         // one float: the length's whole; 0: always whole
  std::uint32_t level = 0;        // a row of four words with a level; 0: none
  std::uint32_t empty = 0;        // a row of four words, not 0 = empty; 0: none
  std::uint32_t magic_address = 0;
  std::uint32_t magic_value = 0;
  int port = 0;
  double x = 0.50;
  double y = 0.92;
  double width = 0.30;
  double height = 0.035;
  std::uint32_t color = 0x2EE6FF;
  std::uint32_t low_color = 0xFFB31A;
  std::uint32_t empty_color = 0xFF2B2B;
  double low = 0.25;
  std::string label;              // A to Z, up to 6; empty: none
  bool vertical = false;          // upright, filling from the bottom
  std::string level_text = "Lvl";  // before the level's number: a to z, A to Z, up to 6
  double warning = 0.2;           // the warning shows below this fraction (0: only empty)
  // The warning's texts (A to Z, up to 10): by language code ("en", "es",
  // "ja"); "" is the one for any other. None: no warning.
  std::vector<std::pair<std::string, std::string>> warning_texts;
  // The level-up banner's texts (A to Z, spaces and "!", up to 16), as the
  // warning's, and where its centre goes.
  std::vector<std::pair<std::string, std::string>> level_up_texts;
  double level_up_x = 0.5;
  double level_up_y = 0.3;
  double level_up_size = 0.06;  // its letters' height, of the picture's
};

inline constexpr std::size_t MOD_BAR_MAX_LABEL = 6;
inline constexpr std::size_t MOD_BAR_MAX_WARNING = 10;
inline constexpr std::size_t MOD_BAR_MAX_LEVEL_UP = 16;

// From texts by language code ("" for any other): the one for `language`
// (such as "es"), or the one for any other; empty: none.
inline std::string_view BarTextFor(const std::vector<std::pair<std::string, std::string>>& texts,
                                   std::string_view language)
{
  std::string_view any;
  for (const auto& [code, text] : texts)
  {
    if (code == language)
      return text;
    if (code.empty())
      any = text;
  }
  return any;
}

// The warning's text for the launcher's language: empty, no warning.
inline std::string_view BarWarningText(const ModBarConfig& c, std::string_view language)
{
  return BarTextFor(c.warning_texts, language);
}

// The level-up banner's text for the launcher's language: empty, no banner.
inline std::string_view BarLevelUpText(const ModBarConfig& c, std::string_view language)
{
  return BarTextFor(c.level_up_texts, language);
}

// Reads a bar's section (SplitHudIni); nullopt when it can't work.
inline std::optional<ModBarConfig> ParseBarIni(std::string_view text, std::string_view name,
                                               std::vector<std::string>* problems)
{
  using namespace mod_sounds_text;
  ModBarConfig config;
  config.name = std::string(name);
  bool have_magic_value = false;
  std::size_t start = 0;
  int line_number = 0;
  while (start < text.size())
  {
    std::size_t end = text.find('\n', start);
    if (end == std::string_view::npos)
      end = text.size();
    std::string line = Trim(text.substr(start, end - start));
    start = end + 1;
    ++line_number;
    if (line.empty() || line[0] == '#' || line[0] == ';')
      continue;
    const auto problem = [&](const std::string& why) {
      problems->push_back("[" + config.name + "] line " + std::to_string(line_number) + ": " + why);
    };
    const std::size_t equals = line.find('=');
    if (equals == std::string::npos)
    {
      problem("no '=' in \"" + line + "\"");
      continue;
    }
    std::string key = Trim(std::string_view(line).substr(0, equals));
    std::string value(std::string_view(line).substr(equals + 1));
    for (std::size_t i = 1; i < value.size(); ++i)
    {
      if ((value[i] == ';' || (value[i] == '#' && (i + 1 == value.size() || value[i + 1] == ' '))) &&
          std::isspace(static_cast<unsigned char>(value[i - 1])))
      {
        value.resize(i);
        break;
      }
    }
    value = Trim(value);
    std::transform(key.begin(), key.end(), key.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const auto address = [&](std::uint32_t* out) {
      const auto word = ParseWord(value);
      if (!word || !GoodAddress(*word))
        problem(key + ": \"" + value + "\" is not a 4-byte aligned address from 0x80000000 to 0x817FFFFC");
      else
        *out = *word;
    };
    const auto fraction = [&](double* out, double low, double high) {
      const auto number = ParseNumber(value);
      if (!number || *number < low || *number > high)
        problem(key + ": \"" + value + "\" is not a number from " + std::to_string(low) + " to " +
                std::to_string(high));
      else
        *out = *number;
    };
    const auto colour = [&](std::uint32_t* out) {
      if (const auto c = ParseColor(value))
        *out = *c;
      else
        problem(key + ": \"" + value + "\" is not a colour as #RRGGBB");
    };
    if (key == "heartbeat")
      address(&config.heartbeat);
    else if (key == "value")
      address(&config.value);
    else if (key == "max")
      address(&config.max);
    else if (key == "max_row")
      address(&config.max_row);
    else if (key == "full")
      address(&config.full);
    else if (key == "level")
      address(&config.level);
    else if (key == "empty")
      address(&config.empty);
    else if (key == "magic_address")
      address(&config.magic_address);
    else if (key == "magic_value")
    {
      if (const auto word = ParseWord(value))
      {
        config.magic_value = *word;
        have_magic_value = true;
      }
      else
      {
        problem("magic_value: \"" + value + "\" is not a 32-bit number");
      }
    }
    else if (key == "port")
    {
      double port = 0;
      fraction(&port, 0, 3);
      config.port = static_cast<int>(port);
    }
    else if (key == "x")
      fraction(&config.x, 0.0, 1.0);
    else if (key == "y")
      fraction(&config.y, 0.0, 1.0);
    else if (key == "width")
      fraction(&config.width, 0.003, 1.0);
    else if (key == "height")
      fraction(&config.height, 0.003, 1.0);
    else if (key == "vertical")
    {
      std::string yes = value;
      std::transform(yes.begin(), yes.end(), yes.begin(),
                     [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
      if (yes == "yes" || yes == "true" || yes == "1" || yes == "on")
        config.vertical = true;
      else if (yes == "no" || yes == "false" || yes == "0" || yes == "off")
        config.vertical = false;
      else
        problem("vertical: \"" + value + "\" is not yes or no");
    }
    else if (key == "low")
      fraction(&config.low, 0.0, 1.0);
    else if (key == "color")
      colour(&config.color);
    else if (key == "low_color")
      colour(&config.low_color);
    else if (key == "empty_color")
      colour(&config.empty_color);
    else if (key == "label")
    {
      std::string label;
      bool good = value.size() <= MOD_BAR_MAX_LABEL;
      for (const char ch : value)
      {
        const char up = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        if (up < 'A' || up > 'Z')
          good = false;
        label += up;
      }
      if (good)
        config.label = label;
      else
        problem("label: \"" + value + "\" is not up to " + std::to_string(MOD_BAR_MAX_LABEL) +
                " letters from A to Z");
    }
    else if (key == "level_text")
    {
      // As written: small letters are drawn small.
      bool good = value.size() <= MOD_BAR_MAX_LABEL;
      for (const char ch : value)
      {
        if (!std::isalpha(static_cast<unsigned char>(ch)))
          good = false;
      }
      if (good)
        config.level_text = value;
      else
        problem("level_text: \"" + value + "\" is not up to " + std::to_string(MOD_BAR_MAX_LABEL) +
                " letters from a to z or A to Z");
    }
    else if (key == "warning")
      fraction(&config.warning, 0.0, 1.0);
    else if (key == "warning_text" || key.starts_with("warning_text_") || key == "level_up_text" ||
             key.starts_with("level_up_text_"))
    {
      // A text by language: warning_text_es, level_up_text_ja...
      const bool warning = key.starts_with("warning_text");
      const std::size_t base = warning ? 12 : 13;  // "warning_text", "level_up_text"
      const std::string code = key.size() == base ? std::string() : key.substr(base + 1);
      const std::size_t most = warning ? MOD_BAR_MAX_WARNING : MOD_BAR_MAX_LEVEL_UP;
      std::string text;
      bool good = !value.empty() && value.size() <= most;
      for (const char ch : value)
      {
        const char up = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        if (!(up >= 'A' && up <= 'Z') && (warning || (up != ' ' && up != '!')))
          good = false;
        text += up;
      }
      if (!good)
      {
        problem(key + ": \"" + value + "\" is not 1 to " + std::to_string(most) +
                (warning ? " letters from A to Z" : " letters from A to Z, spaces and \"!\""));
      }
      else
      {
        auto& texts = warning ? config.warning_texts : config.level_up_texts;
        const auto same = std::find_if(texts.begin(), texts.end(),
                                       [&](const auto& one) { return one.first == code; });
        if (same != texts.end())
          same->second = text;
        else
          texts.emplace_back(code, text);
      }
    }
    else if (key == "level_up_x")
      fraction(&config.level_up_x, 0.0, 1.0);
    else if (key == "level_up_y")
      fraction(&config.level_up_y, 0.0, 1.0);
    else if (key == "level_up_size")
      fraction(&config.level_up_size, 0.02, 0.2);
    else
      problem("unknown key \"" + key + "\"");
  }
  bool ok = true;
  if (config.heartbeat == 0 || config.value == 0 || (config.max == 0 && config.max_row == 0))
  {
    problems->push_back("[" + config.name + "]: heartbeat, value and max (or max_row) are needed");
    ok = false;
  }
  if (config.magic_address != 0 && !have_magic_value)
  {
    problems->push_back("[" + config.name + "]: magic_address without magic_value");
    ok = false;
  }
  if (!ok)
    return std::nullopt;
  return config;
}

// What a bar shows in one frame.
struct BarLook
{
  float alpha = 0;   // 0: hidden; 1: fully shown
  float fill = 0;    // 0 to 1, as drawn (it follows the value quickly)
  float length = 1;  // how much of its length it has (max_row / full), as drawn
  bool empty = false;
  float gain = 0;    // 1 just after it went up, down to 0
  int level = 0;     // its level (0: none)
  float level_up = 0;  // 1 just after the level went up, down to 0
  double level_up_since = -1;  // seconds since the level went up, for its banner; < 0: long ago
  double time = 0;   // seconds, for things that pulse
  double warning = -1;  // seconds since it went below `warning` (or empty); < 0: it isn't
};

// A bar of one mod: follows its words, and says what to draw.
class ModBar
{
public:
  using ReadWord = std::function<std::optional<std::uint32_t>(std::uint32_t address)>;

  static constexpr double ALIVE_SECONDS = 0.15;
  static constexpr double FADE_IN_SECONDS = 0.15;
  static constexpr double FADE_OUT_SECONDS = 0.40;
  static constexpr double GAIN_SECONDS = 0.50;
  static constexpr float GAIN_STEP = 0.02f;   // a rise this big flashes
  static constexpr double FOLLOW_PER_SECOND = 14.0;
  static constexpr double LEVEL_UP_SECONDS = 0.8;
  static constexpr double LEVEL_UP_BANNER_SECONDS = 1.6;
  static constexpr float WARNING_MARGIN = 0.02f;  // it must rise this far over `warning` to stop
  static constexpr double GROW_PER_SECOND = 5.0;

  explicit ModBar(ModBarConfig config) : m_config(std::move(config)), m_port(m_config.port) {}
  const ModBarConfig& Config() const { return m_config; }
  void SetPort(int port) { m_port = port; }
  int Port() const { return m_port; }

  static float AsFloat(std::uint32_t word)
  {
    float f;
    static_assert(sizeof f == sizeof word);
    std::memcpy(&f, &word, sizeof f);
    return f;
  }

  // Reads the words; `now` in seconds, from any start, going up.
  void Update(const ReadWord& read, double now)
  {
    const ModBarConfig& c = m_config;
    const std::uint32_t offset = 4u * static_cast<std::uint32_t>(std::clamp(m_port, 0, 3));
    const double dt = m_last_now < 0 ? 0.0 : std::clamp(now - m_last_now, 0.0, 0.25);
    m_last_now = now;
    m_now = now;
    const bool here = m_port >= 0 &&
                      (c.magic_address == 0 || read(c.magic_address) == std::optional{c.magic_value});
    bool alive = false;
    if (!here)
    {
      m_seen = false;
    }
    else
    {
      if (const auto beat = read(c.heartbeat + offset))
      {
        if (m_seen && *beat != m_last_beat)
          m_alive_at = now;
        m_last_beat = *beat;
        m_seen = true;
      }
      alive = m_seen && m_alive_at >= 0 && now - m_alive_at < ALIVE_SECONDS;
      const auto value = read(c.value + offset);
      const auto max = c.max_row != 0 ? read(c.max_row + offset) : read(c.max);
      const auto full = c.full != 0 ? read(c.full) : max;
      if (alive && value && max && full)
      {
        const float v = AsFloat(*value);
        const float m = AsFloat(*max);
        const float f = AsFloat(*full);
        if (std::isfinite(v) && std::isfinite(m) && std::isfinite(f) && m > 0.0f && f > 0.0f)
        {
          const float target = std::clamp(v / m, 0.0f, 1.0f);
          const float length = std::clamp(m / f, 0.05f, 1.0f);
          const bool appearing = !m_has || m_alpha <= 0.0f;
          if (!appearing && target > m_target + GAIN_STEP)
            m_gain_at = now;
          if (appearing)
          {
            m_fill = target;  // appearing: no sliding in
            m_length = length;
          }
          m_target = target;
          m_length_target = length;
          m_has = true;
        }
        m_empty = c.empty != 0 && read(c.empty + offset).value_or(0) != 0;
        // Critical: empty, or under `warning` (until it is clearly over it again).
        const float limit = static_cast<float>(c.warning) + (m_warning_at >= 0 ? WARNING_MARGIN : 0.0f);
        const bool critical = m_has && (m_empty || (c.warning > 0 && m_target < limit));
        if (!critical)
          m_warning_at = -1.0;
        else if (m_warning_at < 0)
          m_warning_at = now;
        if (c.level != 0)
        {
          const int level = static_cast<int>(std::min<std::uint32_t>(read(c.level + offset).value_or(0), 9));
          if (m_level_seen && level > m_level && m_alpha > 0.0f)
            m_level_up_at = now;
          m_level = level;
          m_level_seen = true;
        }
      }
    }
    if (alive && m_has)
      m_alpha = std::min(1.0f, m_alpha + static_cast<float>(dt / FADE_IN_SECONDS));
    else
      m_alpha = std::max(0.0f, m_alpha - static_cast<float>(dt / FADE_OUT_SECONDS));
    const float follow = static_cast<float>(std::min(1.0, dt * FOLLOW_PER_SECOND));
    m_fill += (m_target - m_fill) * follow;
    const float grow = static_cast<float>(std::min(1.0, dt * GROW_PER_SECOND));
    m_length += (m_length_target - m_length) * grow;
    if (m_alpha <= 0.0f && !alive)
    {
      m_has = false;
      m_level_seen = false;
      m_warning_at = -1.0;
    }
  }

  BarLook Look() const
  {
    BarLook look;
    look.alpha = m_alpha;
    look.fill = std::clamp(m_fill, 0.0f, 1.0f);
    look.length = std::clamp(m_length, 0.05f, 1.0f);
    look.empty = m_empty;
    look.level = m_level;
    if (m_level_up_at >= 0 && m_now - m_level_up_at < LEVEL_UP_SECONDS)
      look.level_up = static_cast<float>(1.0 - (m_now - m_level_up_at) / LEVEL_UP_SECONDS);
    if (m_level_up_at >= 0 && m_now - m_level_up_at < LEVEL_UP_BANNER_SECONDS)
      look.level_up_since = m_now - m_level_up_at;
    if (m_gain_at >= 0 && m_now - m_gain_at < GAIN_SECONDS)
      look.gain = static_cast<float>(1.0 - (m_now - m_gain_at) / GAIN_SECONDS);
    look.time = m_now;
    if (m_warning_at >= 0)
      look.warning = m_now - m_warning_at;
    return look;
  }

private:
  ModBarConfig m_config;
  int m_port = 0;
  double m_last_now = -1.0;
  double m_now = 0.0;
  bool m_seen = false;
  std::uint32_t m_last_beat = 0;
  double m_alive_at = -1.0;
  bool m_has = false;
  float m_target = 0.0f;
  float m_fill = 0.0f;
  float m_length_target = 1.0f;
  float m_length = 1.0f;
  int m_level = 0;
  bool m_level_seen = false;
  double m_level_up_at = -1.0;
  bool m_empty = false;
  float m_alpha = 0.0f;
  double m_gain_at = -1.0;
  double m_warning_at = -1.0;
};

// Where a sprite's cells are in its sheet, a picture `width` by `height`.
struct SpriteGrid
{
  int columns = 1;
  int rows = 1;
  int frames = 1;
  int stages = 1;
  std::uint32_t width = 0;   // the sheet's, in pixels
  std::uint32_t height = 0;
  std::uint32_t cell_width = 0;
  std::uint32_t cell_height = 0;
};

// The grid of `c`'s sheet; nullopt, with why in `problem`, when the picture's
// size can't be cut into its cells.
inline std::optional<SpriteGrid> MakeSpriteGrid(const ModHudConfig& c, std::uint32_t width,
                                                std::uint32_t height, std::string* problem)
{
  SpriteGrid grid;
  grid.frames = std::max(c.frames, 1);
  grid.stages = std::max(c.stages, 1);
  grid.columns = c.columns > 0 ? c.columns : grid.frames;
  const int cells = grid.frames * grid.stages;
  grid.rows = (cells + grid.columns - 1) / grid.columns;
  const auto columns = static_cast<std::uint32_t>(grid.columns);
  const auto rows = static_cast<std::uint32_t>(grid.rows);
  if (width < columns || height < rows || width % columns != 0 || height % rows != 0)
  {
    *problem = std::to_string(width) + "x" + std::to_string(height) +
               " can't be cut into " + std::to_string(grid.columns) + " columns and " +
               std::to_string(grid.rows) + " rows of the same size (" +
               std::to_string(grid.stages) + " stages of " + std::to_string(grid.frames) +
               " frames)";
    return std::nullopt;
  }
  grid.width = width;
  grid.height = height;
  grid.cell_width = width / columns;
  grid.cell_height = height / rows;
  return grid;
}

// A cell as texture coordinates, half a pixel in from its edges so that
// linear sampling doesn't take its neighbours' pixels.
struct SpriteCell
{
  float u0 = 0, v0 = 0, u1 = 1, v1 = 1;
};

inline SpriteCell SpriteCellAt(const SpriteGrid& g, int stage, int frame)
{
  stage = std::clamp(stage, 0, g.stages - 1);
  frame = ((frame % g.frames) + g.frames) % g.frames;
  const int index = stage * g.frames + frame;
  const float x = static_cast<float>((index % g.columns) * static_cast<int>(g.cell_width));
  const float y = static_cast<float>((index / g.columns) * static_cast<int>(g.cell_height));
  const float w = static_cast<float>(g.width);
  const float h = static_cast<float>(g.height);
  return {(x + 0.5f) / w, (y + 0.5f) / h, (x + static_cast<float>(g.cell_width) - 0.5f) / w,
          (y + static_cast<float>(g.cell_height) - 0.5f) / h};
}

// The frame shown `time` seconds in, at `fps`, over and over.
inline int SpriteFrame(const SpriteGrid& g, double fps, double time)
{
  const auto n = static_cast<long long>(std::floor(time * fps));
  return static_cast<int>(((n % g.frames) + g.frames) % g.frames);
}

// The stage shown at a level: its own (0 while it charges towards level 1),
// the last one past them.
inline int SpriteStage(const SpriteGrid& g, int level)
{
  return std::clamp(level, 0, g.stages - 1);
}

// What the meter shows in one frame.
struct GaugeLook
{
  float alpha = 0;       // 0: hidden; 1: fully shown
  int level = 0;         // levels reached (0 to steps)
  int levels = 0;        // how many there are
  float progress = 0;    // towards the next level, 0 to 1 (1 at the last)
  float flash = 0;       // 1 just after a new level, down to 0
  float burst = 0;       // 1 just after a burst event, down to 0
  int burst_level = 0;   // the level the burst came at
  double time = 0;       // seconds, for things that pulse
};

// The meter of one mod: follows its words, and says what to draw.
class ModGauge
{
public:
  using ReadWord = std::function<std::optional<std::uint32_t>(std::uint32_t address)>;

  static constexpr double ALIVE_SECONDS = 0.15;
  static constexpr double FADE_IN_SECONDS = 0.08;
  static constexpr double FADE_OUT_SECONDS = 0.30;
  static constexpr double FLASH_SECONDS = 0.30;
  static constexpr double BURST_SECONDS = 0.40;

  explicit ModGauge(ModHudConfig config) : m_config(std::move(config)), m_port(m_config.port) {}
  const ModHudConfig& Config() const { return m_config; }

  // The port it follows (MeterPort); -1: none, so it never shows.
  void SetPort(int port) { m_port = port; }
  int Port() const { return m_port; }

  // Reads the words; `now` in seconds, from any start, going up.
  void Update(const ReadWord& read, double now)
  {
    const ModHudConfig& c = m_config;
    const std::uint32_t offset = 4u * static_cast<std::uint32_t>(std::clamp(m_port, 0, 3));
    const double dt = m_last_now < 0 ? 0.0 : std::clamp(now - m_last_now, 0.0, 0.25);
    m_last_now = now;
    const bool here = m_port >= 0 &&
                      (c.magic_address == 0 || read(c.magic_address) == std::optional{c.magic_value});
    bool charging = false;
    if (!here)
    {
      m_seen = false;
      m_counted = false;
    }
    else
    {
      if (const auto beat = read(c.heartbeat + offset))
      {
        if (m_seen && *beat != m_last_beat)
          m_alive_at = now;
        m_last_beat = *beat;
        m_seen = true;
      }
      const bool alive = m_seen && m_alive_at >= 0 && now - m_alive_at < ALIVE_SECONDS;
      const auto value = read(c.value + offset);
      charging = alive && value && *value > 0;
      if (charging)
      {
        int level = 0;
        std::uint32_t below = 0;
        std::uint32_t above = 0;
        for (std::size_t k = 0; k < c.steps.size(); ++k)
        {
          const std::uint32_t step = read(c.steps[k]).value_or(0xFFFFFFFFu);
          if (*value >= step)
          {
            level = static_cast<int>(k) + 1;
            below = step;
          }
          else
          {
            above = step;
            break;
          }
        }
        const int levels = static_cast<int>(c.steps.size());
        float progress = 1.0f;
        if (level < levels)
          progress = above > below ? static_cast<float>(*value - below) / (above - below) : 0.0f;
        if (level > m_level && m_alpha > 0.0f)
          m_flash_at = now;
        m_level = level;
        m_progress = std::clamp(progress, 0.0f, 1.0f);
      }
      if (c.event_count != 0)
      {
        if (const auto count = read(c.event_count + offset))
        {
          if (m_counted && *count != m_last_count && alive)
          {
            const auto id = read(c.event_id + offset);
            if (id && std::find(c.burst_events.begin(), c.burst_events.end(), *id) !=
                          c.burst_events.end())
            {
              m_burst_at = now;
              m_burst_level = m_level;
            }
          }
          m_last_count = *count;
          m_counted = true;
        }
      }
    }
    if (charging)
      m_alpha = std::min(1.0f, m_alpha + static_cast<float>(dt / FADE_IN_SECONDS));
    else
      m_alpha = std::max(0.0f, m_alpha - static_cast<float>(dt / FADE_OUT_SECONDS));
    if (m_alpha <= 0.0f && !charging)
    {
      m_level = 0;
      m_progress = 0.0f;
    }
    m_now = now;
  }

  GaugeLook Look() const
  {
    GaugeLook look;
    look.alpha = m_alpha;
    look.level = m_level;
    look.levels = static_cast<int>(m_config.steps.size());
    look.progress = m_progress;
    if (m_flash_at >= 0 && m_now - m_flash_at < FLASH_SECONDS)
      look.flash = static_cast<float>(1.0 - (m_now - m_flash_at) / FLASH_SECONDS);
    if (m_burst_at >= 0 && m_now - m_burst_at < BURST_SECONDS)
    {
      look.burst = static_cast<float>(1.0 - (m_now - m_burst_at) / BURST_SECONDS);
      look.burst_level = m_burst_level;
    }
    look.time = m_now;
    return look;
  }

private:
  ModHudConfig m_config;
  int m_port = 0;
  double m_last_now = -1.0;
  double m_now = 0.0;
  bool m_seen = false;
  std::uint32_t m_last_beat = 0;
  double m_alive_at = -1.0;
  bool m_counted = false;
  std::uint32_t m_last_count = 0;
  int m_level = 0;
  float m_progress = 0.0f;
  float m_alpha = 0.0f;
  double m_flash_at = -1.0;
  double m_burst_at = -1.0;
  int m_burst_level = 0;
};
// A [vignette...] section of hud.ini: the picture tinted towards its edges
// as much as a row of floats says, with speed streaks.
struct ModVignetteConfig
{
  std::string name;
  std::uint32_t heartbeat = 0;
  std::uint32_t value = 0;           // a row of four floats, 0 to 1
  std::uint32_t magic_address = 0;   // 0: none
  std::uint32_t magic_value = 0;
  int port = 0;
  double strength = 0.5;             // how strong at 1
  std::uint32_t color = 0x000000;
  double lines = 0.0;                // how many streaks at 1 (0: none)
  std::uint32_t lines_color = 0xFFFFFF;
};

inline std::optional<ModVignetteConfig> ParseVignetteIni(std::string_view text, std::string_view name,
                                                         std::vector<std::string>* problems)
{
  using namespace mod_sounds_text;
  ModVignetteConfig config;
  config.name = std::string(name);
  bool have_magic_value = false;
  std::size_t start = 0;
  int line_number = 0;
  while (start < text.size())
  {
    std::size_t end = text.find('\n', start);
    if (end == std::string_view::npos)
      end = text.size();
    std::string line = Trim(text.substr(start, end - start));
    start = end + 1;
    ++line_number;
    if (line.empty() || line[0] == '#' || line[0] == ';')
      continue;
    const auto problem = [&](const std::string& why) {
      problems->push_back("[" + config.name + "] line " + std::to_string(line_number) + ": " + why);
    };
    const std::size_t equals = line.find('=');
    if (equals == std::string::npos)
    {
      problem("no '=' in \"" + line + "\"");
      continue;
    }
    std::string key = Trim(std::string_view(line).substr(0, equals));
    std::string value(std::string_view(line).substr(equals + 1));
    for (std::size_t i = 1; i < value.size(); ++i)
    {
      if ((value[i] == ';' || (value[i] == '#' && (i + 1 == value.size() || value[i + 1] == ' '))) &&
          std::isspace(static_cast<unsigned char>(value[i - 1])))
      {
        value.resize(i);
        break;
      }
    }
    value = Trim(value);
    std::transform(key.begin(), key.end(), key.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const auto address = [&](std::uint32_t* out) {
      const auto word = ParseWord(value);
      if (!word || !GoodAddress(*word))
        problem(key + ": \"" + value + "\" is not a 4-byte aligned address from 0x80000000 to 0x817FFFFC");
      else
        *out = *word;
    };
    const auto fraction = [&](double* out, double low, double high) {
      const auto number = ParseNumber(value);
      if (!number || *number < low || *number > high)
        problem(key + ": \"" + value + "\" is not a number from " + std::to_string(low) + " to " +
                std::to_string(high));
      else
        *out = *number;
    };
    const auto colour = [&](std::uint32_t* out) {
      if (const auto c = ParseColor(value))
        *out = *c;
      else
        problem(key + ": \"" + value + "\" is not a colour as #RRGGBB");
    };
    if (key == "heartbeat")
      address(&config.heartbeat);
    else if (key == "value")
      address(&config.value);
    else if (key == "magic_address")
      address(&config.magic_address);
    else if (key == "magic_value")
    {
      if (const auto word = ParseWord(value))
      {
        config.magic_value = *word;
        have_magic_value = true;
      }
      else
      {
        problem("magic_value: \"" + value + "\" is not a 32-bit number");
      }
    }
    else if (key == "port")
    {
      double port = 0;
      fraction(&port, 0, 3);
      config.port = static_cast<int>(port);
    }
    else if (key == "strength")
      fraction(&config.strength, 0.0, 1.0);
    else if (key == "color")
      colour(&config.color);
    else if (key == "lines")
      fraction(&config.lines, 0.0, 1.0);
    else if (key == "lines_color")
      colour(&config.lines_color);
    else
      problem("unknown key \"" + key + "\"");
  }
  bool ok = true;
  if (config.heartbeat == 0 || config.value == 0)
  {
    problems->push_back("[" + config.name + "] heartbeat and value are needed");
    ok = false;
  }
  if (config.magic_address != 0 && !have_magic_value)
  {
    problems->push_back("[" + config.name + "] magic_address without magic_value");
    ok = false;
  }
  if (!ok)
    return std::nullopt;
  return config;
}

struct VignetteLook
{
  float amount = 0;   // 0: nothing; 1: all of strength
  double time = 0;    // seconds, for the streaks
};

// A vignette: follows its port's float, and says how much to draw.
class ModVignette
{
public:
  using ReadWord = std::function<std::optional<std::uint32_t>(std::uint32_t address)>;

  static constexpr double ALIVE_SECONDS = 0.15;
  static constexpr double RISE_PER_SECOND = 12.0;   // follows the value up this fast
  static constexpr double FALL_PER_SECOND = 5.0;    // and down
  static constexpr double FADE_OUT_SECONDS = 0.30;  // without a heartbeat

  explicit ModVignette(ModVignetteConfig config) : m_config(std::move(config)), m_port(m_config.port) {}
  const ModVignetteConfig& Config() const { return m_config; }
  void SetPort(int port) { m_port = port; }
  int Port() const { return m_port; }

  void Update(const ReadWord& read, double now)
  {
    const ModVignetteConfig& c = m_config;
    const std::uint32_t offset = 4u * static_cast<std::uint32_t>(std::clamp(m_port, 0, 3));
    const double dt = m_last_now < 0 ? 0.0 : std::clamp(now - m_last_now, 0.0, 0.25);
    m_last_now = now;
    m_now = now;
    const bool here = m_port >= 0 &&
                      (c.magic_address == 0 || read(c.magic_address) == std::optional{c.magic_value});
    float target = 0.0f;
    bool alive = false;
    if (!here)
    {
      m_seen = false;
    }
    else
    {
      if (const auto beat = read(c.heartbeat + offset))
      {
        if (m_seen && *beat != m_last_beat)
          m_alive_at = now;
        m_last_beat = *beat;
        m_seen = true;
      }
      alive = m_seen && m_alive_at >= 0 && now - m_alive_at < ALIVE_SECONDS;
      if (alive)
      {
        if (const auto word = read(c.value + offset))
        {
          float f;
          std::memcpy(&f, &*word, sizeof f);
          if (std::isfinite(f))
            target = std::clamp(f, 0.0f, 1.0f);
        }
      }
    }
    const double fall = alive ? FALL_PER_SECOND : 1.0 / FADE_OUT_SECONDS;
    if (target > m_amount)
      m_amount = std::min(target, m_amount + static_cast<float>(dt * RISE_PER_SECOND));
    else
      m_amount = std::max(target, m_amount - static_cast<float>(dt * fall));
  }

  VignetteLook Look() const { return VignetteLook{m_amount, m_now}; }

private:
  ModVignetteConfig m_config;
  int m_port = 0;
  double m_last_now = -1.0;
  double m_now = 0.0;
  bool m_seen = false;
  std::uint32_t m_last_beat = 0;
  double m_alive_at = -1.0;
  float m_amount = 0.0f;
};
// A [screen...] section of hud.ini: a post-processing shader of the mod's, and
// the option of it that gets a row of floats (followed as a vignette's).
struct ModScreenConfig
{
  ModVignetteConfig follow;   // heartbeat, value, magic_address, magic_value, port
  std::string shader;         // a .glsl file in the mod's folder
  std::string option = "AMOUNT";
};

inline bool GoodOptionName(std::string_view name)
{
  if (name.empty() || name.size() > 32 || std::isdigit(static_cast<unsigned char>(name[0])))
    return false;
  return std::all_of(name.begin(), name.end(), [](char ch) {
    return std::isalnum(static_cast<unsigned char>(ch)) || ch == '_';
  });
}

inline std::optional<ModScreenConfig> ParseScreenIni(std::string_view text, std::string_view name,
                                                     std::vector<std::string>* problems)
{
  using namespace mod_sounds_text;
  ModScreenConfig config;
  // Its own keys here; the rest, as a vignette's (with the same line numbers).
  std::string rest;
  std::size_t start = 0;
  int line_number = 0;
  while (start < text.size())
  {
    std::size_t end = text.find('\n', start);
    if (end == std::string_view::npos)
      end = text.size();
    const std::string_view raw = text.substr(start, end - start);
    start = end + 1;
    ++line_number;
    std::string line = Trim(raw);
    const std::size_t equals = line.find('=');
    std::string key = equals == std::string::npos ? std::string() : Trim(std::string_view(line).substr(0, equals));
    std::transform(key.begin(), key.end(), key.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (line.empty() || line[0] == '#' || line[0] == ';' ||
        (key != "shader" && key != "option" && key != "strength" && key != "color" &&
         key != "lines" && key != "lines_color"))
    {
      rest += std::string(raw) + '\n';
      continue;
    }
    rest += '\n';
    std::string value(std::string_view(line).substr(equals + 1));
    for (std::size_t i = 1; i < value.size(); ++i)
    {
      if ((value[i] == ';' || (value[i] == '#' && (i + 1 == value.size() || value[i + 1] == ' '))) &&
          std::isspace(static_cast<unsigned char>(value[i - 1])))
      {
        value.resize(i);
        break;
      }
    }
    value = Trim(value);
    const auto problem = [&](const std::string& why) {
      problems->push_back("[" + std::string(name) + "] line " + std::to_string(line_number) + ": " + why);
    };
    if (key == "shader")
    {
      std::string lower = value;
      std::transform(lower.begin(), lower.end(), lower.begin(),
                     [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      if (GoodSpritePath(value) && lower.size() > 5 && lower.ends_with(".glsl"))
        config.shader = value;
      else
        problem("shader: \"" + value + "\" is not a .glsl file in the mod's folder");
    }
    else if (key == "option")
    {
      if (GoodOptionName(value))
        config.option = value;
      else
        problem("option: \"" + value + "\" is not a shader option's name");
    }
    else
    {
      problem(key + ": not for a screen effect (it is a vignette's)");
    }
  }
  auto follow = ParseVignetteIni(rest, name, problems);
  if (!follow)
    return std::nullopt;
  if (config.shader.empty())
  {
    problems->push_back("[" + std::string(name) + "] a shader is needed");
    return std::nullopt;
  }
  config.follow = std::move(*follow);
  return config;
}

// The name SR-Source gives a mod's shader in its Shaders folder: mod_, the
// mod's folder and the file without .glsl, with anything but letters, digits,
// '-' and '_' as '_'.
inline std::string ScreenShaderName(std::string_view mod_folder, std::string_view shader_file)
{
  std::string file(shader_file);
  const std::size_t slash = file.find_last_of("/\\");
  if (slash != std::string::npos)
    file = file.substr(slash + 1);
  if (file.size() > 5)
    file.resize(file.size() - 5);  // .glsl
  std::string name = "mod_" + std::string(mod_folder) + "_" + file;
  for (char& ch : name)
  {
    if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '-' && ch != '_')
      ch = '_';
  }
  return name;
}
}  // namespace moderngekko::detail
