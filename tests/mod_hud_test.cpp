// The mods' charge meters without Dolphin (src/runtime/mod_hud_core.hpp):
// hud.ini, and what a meter shows as the words in memory change.
#include "mod_hud_core.hpp"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace mg = moderngekko::detail;

namespace
{
struct Memory
{
  std::map<std::uint32_t, std::uint32_t> words;
  mg::ModGauge::ReadWord Reader()
  {
    return [this](std::uint32_t a) -> std::optional<std::uint32_t> {
      const auto f = words.find(a);
      return f == words.end() ? std::optional<std::uint32_t>{0} : std::optional{f->second};
    };
  }
};

bool Near(double a, double b)
{
  return std::fabs(a - b) < 1e-3;
}

std::uint32_t Bits(float f)
{
  std::uint32_t w;
  std::memcpy(&w, &f, sizeof w);
  return w;
}
}  // namespace

int main()
{
  // 1. hud.ini
  std::vector<std::string> problems;
  const auto config = mg::ParseHudIni(
      "# comment\n"
      "[meter]\n"
      "heartbeat = 0x80B7FB00\n"
      "value=0x80B7FB50   # with a comment\n"
      "step = 0x80B7F010\n"
      "step = 0x80B7F014 ; another\n"
      "step = 0x80B7F018\n"
      "event_count = 0x80B7FB20\n"
      "event_id = 0x80B7FB30\n"
      "burst_events = 5, 6,7\n"
      "magic_address = 0x80B7FB40\n"
      "magic_value = 0x534F4E44\n"
      "x = 0.4 # left\n"
      "y = 0.7\n"
      "size = 0.12\n"
      "color = #00FF80\n"
      "color = ff0000   # without '#'\n"
      "color = blue\n"
      "size2 = 1\n"
      "y = 2\n"
      "step = 0x80B7F01A\n",
      &problems);
  if (!config || problems.size() != 4)  // blue, size2, y = 2, an unaligned step
    return 1;
  if (config->heartbeat != 0x80B7FB00 || config->value != 0x80B7FB50 ||
      config->steps != std::vector<std::uint32_t>{0x80B7F010, 0x80B7F014, 0x80B7F018} ||
      config->burst_events != std::vector<std::uint32_t>{5, 6, 7} ||
      config->magic_value != 0x534F4E44 || !Near(config->x, 0.4) || !Near(config->y, 0.7) ||
      !Near(config->size, 0.12) || config->port != 0)
    return 2;
  // Two colours given, the third from the defaults.
  if (config->colors != std::vector<std::uint32_t>{0x00FF80, 0xFF0000, 0xFFE23B})
    return 3;
  problems.clear();
  if (mg::ParseHudIni("value = 0x80000010\nstep = 0x80000020\n", &problems) || problems.empty())
    return 4;  // no heartbeat
  problems.clear();
  if (mg::ParseHudIni("heartbeat = 0x80000000\nvalue = 0x80000010\n", &problems))
    return 5;  // no steps
  problems.clear();
  if (mg::ParseHudIni("heartbeat = 0x80000000\nvalue = 0x80000010\nstep = 0x80000020\n"
                      "event_count = 0x80000030\n",
                      &problems))
    return 6;  // event_count without event_id
  problems.clear();
  const auto small = mg::ParseHudIni(
      "heartbeat = 0x80000000\nvalue = 0x80000010\nstep = 0x80000020\nport = 2\n"
      "color = #112233\ncolor = #445566\n",
      &problems);
  if (!small || !problems.empty() || small->port != 2 || small->colors.size() != 1 ||
      small->magic_address != 0 || small->event_count != 0)
    return 7;

  // 2. The meter
  Memory memory;
  memory.words[0x80B7F010] = 45;
  memory.words[0x80B7F014] = 100;
  memory.words[0x80B7F018] = 160;
  mg::ModGauge gauge(*config);
  const auto read = memory.Reader();
  double now = 0;
  std::uint32_t beat = 1;
  // A game frame: the heartbeat goes up, then the meter looks (60 a second).
  const auto frame = [&](std::uint32_t value) {
    memory.words[config->heartbeat] = ++beat;
    memory.words[config->value] = value;
    now += 1.0 / 60;
    gauge.Update(read, now);
  };
  // Without the magic word: nothing, whatever the other words say.
  for (int i = 0; i < 30; ++i)
    frame(60);
  if (gauge.Look().alpha != 0)
    return 8;
  // With it: shows and fills towards level 1.
  memory.words[config->magic_address] = config->magic_value;
  for (int i = 0; i < 10; ++i)
    frame(20);
  mg::GaugeLook look = gauge.Look();
  if (look.alpha != 1.0f || look.level != 0 || look.levels != 3 ||
      !Near(look.progress, 20.0 / 45) || look.flash != 0)
    return 9;
  // Level 1: a flash, and the fill starts again towards level 2.
  frame(70);
  look = gauge.Look();
  if (look.level != 1 || !Near(look.progress, 25.0 / 55) || !Near(look.flash, 1.0))
    return 10;
  for (int i = 0; i < 30; ++i)
    frame(71);
  if (gauge.Look().flash != 0 || gauge.Look().level != 1)  // half a second later
    return 11;
  // Past the last level: level 3, full.
  frame(200);
  look = gauge.Look();
  if (look.level != 3 || look.progress != 1.0f || look.flash <= 0)
    return 12;
  // The release: value 0 and event 7. A burst at level 3, and it fades.
  memory.words[config->event_id] = 7;
  memory.words[config->event_count] = 1;
  frame(0);
  look = gauge.Look();
  if (!Near(look.burst, 1.0) || look.burst_level != 3 || look.alpha >= 1.0f || look.alpha <= 0)
    return 13;
  for (int i = 0; i < 30; ++i)
    frame(0);
  look = gauge.Look();
  if (look.alpha != 0 || look.burst != 0 || look.level != 0)
    return 14;
  // An event not in burst_events: no burst.
  memory.words[config->event_id] = 1;
  memory.words[config->event_count] = 2;
  frame(10);
  if (gauge.Look().burst != 0)
    return 15;
  // The heartbeat stops (the game paused) with value still set: it fades out.
  for (int i = 0; i < 10; ++i)
    frame(30);
  if (gauge.Look().alpha != 1.0f)
    return 16;
  for (int i = 0; i < 30; ++i)
  {
    now += 1.0 / 60;
    gauge.Update(read, now);
  }
  if (gauge.Look().alpha != 0)
    return 17;
  // The magic word goes (other code there): it fades out too.
  for (int i = 0; i < 10; ++i)
    frame(30);
  memory.words[config->magic_address] = 0;
  frame(30);
  if (gauge.Look().alpha >= 1.0f)
    return 18;
  for (int i = 0; i < 30; ++i)
    frame(30);
  if (gauge.Look().alpha != 0)
    return 19;

  // 3. Another port: its row, not port 1's.
  mg::ModHudConfig second = *config;
  second.port = 1;
  mg::ModGauge other(second);
  memory.words[config->magic_address] = config->magic_value;
  for (int i = 0; i < 10; ++i)
  {
    frame(150);  // port 1 charges
    memory.words[config->heartbeat + 4] = beat;  // port 2's code runs, not charging
    memory.words[config->value + 4] = 0;
    other.Update(read, now);
  }
  if (other.Look().alpha != 0)
    return 20;
  for (int i = 0; i < 10; ++i)
  {
    frame(0);
    memory.words[config->heartbeat + 4] = beat;
    memory.words[config->value + 4] = 110;
    other.Update(read, now);
  }
  look = other.Look();
  if (look.alpha != 1.0f || look.level != 2 || !Near(look.progress, 10.0 / 60))
    return 21;
  // Unreadable memory (the game stopping): it fades out.
  const mg::ModGauge::ReadWord nothing = [](std::uint32_t) { return std::nullopt; };
  for (int i = 0; i < 30; ++i)
  {
    now += 1.0 / 60;
    other.Update(nothing, now);
  }
  if (other.Look().alpha != 0)
    return 22;

  // The look: arc unless it says flame; anything else is a problem.
  problems.clear();
  const char* base = "heartbeat = 0x80B7FB00\nvalue = 0x80B7FB50\nstep = 0x80B7F010\n";
  const auto flame = mg::ParseHudIni(std::string(base) + "style = Flame\n", &problems);
  const auto plain = mg::ParseHudIni(base, &problems);
  if (!flame || flame->style != mg::GaugeStyle::Flame || !plain ||
      plain->style != mg::GaugeStyle::Arc || !problems.empty())
    return 23;
  const auto odd = mg::ParseHudIni(std::string(base) + "style = smoke\n", &problems);
  if (!odd || odd->style != mg::GaugeStyle::Arc || problems.size() != 1)
    return 24;

  // Netplay: the meter follows this computer's player, never another's.
  if (mg::MeterPort(0, false, {}) != 0 || mg::MeterPort(2, false, {1}) != 2 ||
      mg::MeterPort(0, true, {2}) != 2 || mg::MeterPort(1, true, {1, 3}) != 3 ||
      mg::MeterPort(1, true, {2}) != -1 || mg::MeterPort(0, true, {}) != -1)
    return 25;
  // A meter with no port (a spectator's) never shows, though port 1 charges.
  mg::ModGauge none(*config);
  none.SetPort(-1);
  for (int i = 0; i < 10; ++i)
  {
    frame(150);
    none.Update(read, now);
  }
  if (none.Look().alpha != 0 || none.Port() != -1)
    return 26;

  // A sprite: the mod's own sheet of pictures.
  problems.clear();
  const auto sprite = mg::ParseHudIni(std::string(base) +
                                          "style = sprite\nsprite = art/llama.png\nframes = 18\n"
                                          "columns = 9\nstages = 4\nfps = 12.5\n",
                                      &problems);
  if (!sprite || sprite->style != mg::GaugeStyle::Sprite || sprite->sprite != "art/llama.png" ||
      sprite->frames != 18 || sprite->columns != 9 || sprite->stages != 4 ||
      !Near(sprite->fps, 12.5) || !problems.empty())
    return 27;
  // Only a file in the mod's folder; whole numbers in range; without its
  // file it is a flame.
  if (!mg::GoodSpritePath("llama.png") || !mg::GoodSpritePath("a/..b.png") ||
      mg::GoodSpritePath("../llama.png") || mg::GoodSpritePath("a/../../b.png") ||
      mg::GoodSpritePath("a\\..\\b.png") || mg::GoodSpritePath("/etc/x.png") ||
      mg::GoodSpritePath("C:x.png") || mg::GoodSpritePath(""))
    return 28;
  problems.clear();
  const auto loose = mg::ParseHudIni(std::string(base) +
                                         "style = sprite\nsprite = ../llama.png\nframes = 2.5\n"
                                         "stages = 0\nfps = 90\n",
                                     &problems);
  if (!loose || loose->style != mg::GaugeStyle::Flame || !loose->sprite.empty() ||
      loose->frames != 1 || loose->stages != 1 || !Near(loose->fps, 12.0) || problems.size() != 5)
    return 29;

  // The sheet's cells: 1440x1920, 4 stages of 18 frames in 9 columns, so 8
  // rows of 160x240.
  std::string why;
  const auto grid = mg::MakeSpriteGrid(*sprite, 1440, 1920, &why);
  if (!grid || grid->rows != 8 || grid->cell_width != 160 || grid->cell_height != 240 ||
      mg::MakeSpriteGrid(*sprite, 1441, 1920, &why) || why.empty() ||
      mg::MakeSpriteGrid(*sprite, 9, 7, &why))
    return 30;
  mg::ModHudConfig row_of_frames;
  row_of_frames.frames = 9;
  row_of_frames.stages = 2;
  const auto rows2 = mg::MakeSpriteGrid(row_of_frames, 900, 400, &why);
  if (!rows2 || rows2->columns != 9 || rows2->rows != 2 || rows2->cell_width != 100)
    return 31;
  // Stage 3's first frame is cell 54: column 0 of row 6, half a pixel in.
  const mg::SpriteCell cell = mg::SpriteCellAt(*grid, 3, 0);
  if (!Near(cell.u0, 0.5 / 1440) || !Near(cell.v0, 1440.5 / 1920) ||
      !Near(cell.u1, 159.5 / 1440) || !Near(cell.v1, 1679.5 / 1920))
    return 32;
  // Frames go round; stages stop at the last.
  const mg::SpriteCell wrapped = mg::SpriteCellAt(*grid, 9, 19);
  const mg::SpriteCell back = mg::SpriteCellAt(*grid, 3, -17);
  if (!Near(wrapped.u0, 160.5 / 1440) || !Near(wrapped.v0, cell.v0) || !Near(back.u0, wrapped.u0))
    return 33;
  if (mg::SpriteFrame(*grid, 12.0, 0.0) != 0 || mg::SpriteFrame(*grid, 12.0, 1.0) != 12 ||
      mg::SpriteFrame(*grid, 12.0, 1.5) != 0 || mg::SpriteFrame(*grid, 12.0, -0.05) != 17 ||
      mg::SpriteStage(*grid, 0) != 0 || mg::SpriteStage(*grid, 3) != 3 ||
      mg::SpriteStage(*grid, 7) != 3 || mg::SpriteStage(*rows2, 3) != 1)
    return 34;

  // The bar under a sprite: off unless it says yes; anything else is a problem.
  problems.clear();
  const auto with_bar = mg::ParseHudIni(std::string(base) + "style = sprite\nsprite = a.png\nbar = Yes\n", &problems);
  const auto no_bar = mg::ParseHudIni(std::string(base) + "style = sprite\nsprite = a.png\nbar = no\n", &problems);
  if (!with_bar || !with_bar->bar || !no_bar || no_bar->bar || sprite->bar || !problems.empty())
    return 35;
  const auto odd_bar = mg::ParseHudIni(std::string(base) + "bar = maybe\n", &problems);
  if (!odd_bar || odd_bar->bar || problems.size() != 1)
    return 36;
  // The number's and MAX's colours: none unless given.
  problems.clear();
  const auto colored = mg::ParseHudIni(
      std::string(base) + "number_color = #FFFFFF\nmax_color = #FF2B2B\n", &problems);
  if (!colored || colored->number_color != std::optional<std::uint32_t>{0xFFFFFF} ||
      colored->max_color != std::optional<std::uint32_t>{0xFF2B2B} || with_bar->number_color ||
      with_bar->max_color || !problems.empty())
    return 37;
  const auto bad_color = mg::ParseHudIni(std::string(base) + "max_color = red\n", &problems);
  if (!bad_color || bad_color->max_color || problems.size() != 1)
    return 38;
  // The vignette: none unless given, from 0 to 1.
  problems.clear();
  const auto dark = mg::ParseHudIni(std::string(base) + "vignette = 0.45\n", &problems);
  if (!dark || !Near(dark->vignette, 0.45) || !Near(colored->vignette, 0.0) || !problems.empty())
    return 39;
  const auto too_dark = mg::ParseHudIni(std::string(base) + "vignette = 2\n", &problems);
  if (!too_dark || !Near(too_dark->vignette, 0.0) || problems.size() != 1)
    return 40;

  // 4. Bars: [bar...] sections, their own keys; the meter is the rest.
  const std::string with_bars = std::string(base) +
                                "[bar aire]\n"
                                "heartbeat = 0x80B8B55C\n"
                                "value = 0x80B8B56C\n"
                                "max = 0x80B8B5AC  # the full value\n"
                                "empty = 0x80B8B58C\n"
                                "magic_address = 0x80B8B558\n"
                                "magic_value = 0x41495245\n"
                                "x = 0.5\n"
                                "y = 0.9\n"
                                "width = 0.3\n"
                                "height = 0.04\n"
                                "color = #2EE6FF\n"
                                "label = air\n"
                                "[meter]\n"
                                "y = 0.65\n";
  const mg::HudIniParts parts = mg::SplitHudIni(with_bars);
  problems.clear();
  const auto meter = mg::ParseHudIni(parts.meter, &problems);
  if (!parts.meter_has_keys || parts.bars.size() != 1 || parts.bars[0].name != "bar aire" ||
      !meter || meter->heartbeat != 0x80B7FB00 || meter->value != 0x80B7FB50 ||
      !Near(meter->y, 0.65) || !problems.empty())
    return 41;
  const auto bar = mg::ParseBarIni(parts.bars[0].text, parts.bars[0].name, &problems);
  if (!bar || bar->heartbeat != 0x80B8B55C || bar->value != 0x80B8B56C || bar->max != 0x80B8B5AC ||
      bar->empty != 0x80B8B58C || bar->magic_value != 0x41495245 || !Near(bar->y, 0.9) ||
      !Near(bar->height, 0.04) || bar->color != 0x2EE6FF || bar->label != "AIR" ||
      bar->low_color != 0xFFB31A || !Near(bar->low, 0.25) || !problems.empty())
    return 42;
  // Only bars: no meter. A bar without max can't work; a bad label is a problem.
  const mg::HudIniParts only = mg::SplitHudIni("# just a bar\n[Bar]\nheartbeat = 0x80B8B55C\nvalue = 0x80B8B56C\n");
  if (only.meter_has_keys || only.bars.size() != 1)
    return 43;
  problems.clear();
  if (mg::ParseBarIni(only.bars[0].text, only.bars[0].name, &problems) || problems.size() != 1 ||
      problems[0].find("max") == std::string::npos)
    return 44;
  problems.clear();
  const auto labelled = mg::ParseBarIni("heartbeat = 0x80B8B55C\nvalue = 0x80B8B56C\nmax = 0x80B8B5AC\nlabel = A1R\nwidth = 3\n", "bar", &problems);
  if (!labelled || !labelled->label.empty() || !Near(labelled->width, 0.30) || problems.size() != 2)
    return 45;

  // 5. A bar: shows while its heartbeat goes, as full as value / max.
  Memory bm;
  mg::ModBar air(*bar);
  bm.words[0x80B8B558] = 0x41495245;
  bm.words[0x80B8B5AC] = Bits(100.0f);
  bm.words[0x80B8B56C] = Bits(80.0f);
  air.Update(bm.Reader(), 0.0);
  if (air.Look().alpha != 0.0f)
    return 46;
  bm.words[0x80B8B55C] = 1;
  air.Update(bm.Reader(), 0.016);
  bm.words[0x80B8B55C] = 2;
  air.Update(bm.Reader(), 0.032);
  bm.words[0x80B8B55C] = 3;
  air.Update(bm.Reader(), 0.2);
  // It appears as full as it is (no sliding in), and fades in.
  if (!(air.Look().alpha > 0.9f) || !Near(air.Look().fill, 0.8) || air.Look().empty ||
      air.Look().gain != 0.0f)
    return 47;
  // Going up flashes, and the fill follows quickly.
  bm.words[0x80B8B56C] = Bits(95.0f);
  bm.words[0x80B8B55C] = 4;
  air.Update(bm.Reader(), 0.216);
  const float following = air.Look().fill;
  if (!(air.Look().gain > 0.9f) || !(following > 0.8f && following < 0.95f))
    return 48;
  for (int k = 0; k < 40; ++k)
  {
    bm.words[0x80B8B55C] = 5 + k;
    air.Update(bm.Reader(), 0.232 + 0.016 * k);
  }
  if (!Near(air.Look().fill, 0.95) || air.Look().gain != 0.0f)
    return 49;
  // Going down slowly doesn't flash; empty is read from its row.
  bm.words[0x80B8B56C] = Bits(0.0f);
  bm.words[0x80B8B58C] = 1;
  bm.words[0x80B8B55C] = 100;
  air.Update(bm.Reader(), 0.75);
  bm.words[0x80B8B55C] = 101;
  air.Update(bm.Reader(), 1.5);
  if (!air.Look().empty || !(air.Look().fill < 0.01f) || air.Look().gain != 0.0f)
    return 50;
  // Without heartbeats it fades out; without the magic word too.
  for (int k = 0; k < 40; ++k)
    air.Update(bm.Reader(), 1.6 + 0.016 * k);
  if (air.Look().alpha != 0.0f)
    return 51;
  // Another port: its row; a port of -1 never shows.
  mg::ModBar two(*bar);
  two.SetPort(2);
  bm.words[0x80B8B56C + 8] = Bits(50.0f);
  for (int k = 0; k < 20; ++k)
  {
    bm.words[0x80B8B55C + 8] = 7 + k;
    two.Update(bm.Reader(), 3.0 + 0.016 * k);
  }
  if (!(two.Look().alpha > 0.9f) || !Near(two.Look().fill, 0.5))
    return 52;
  bm.words[0x80B8B558] = 0;
  for (int k = 0; k < 40; ++k)
  {
    bm.words[0x80B8B55C + 8] = 100 + k;
    two.Update(bm.Reader(), 3.5 + 0.016 * k);
  }
  if (two.Look().alpha != 0.0f)
    return 53;
  // Upright: off unless it says yes; then a thin one is fine.
  problems.clear();
  const auto upright = mg::ParseBarIni("heartbeat = 0x80B8B55C\nvalue = 0x80B8B56C\nmax = 0x80B8B5AC\n"
                                       "vertical = yes\nwidth = 0.008\nheight = 0.22\n", "bar", &problems);
  if (!upright || !upright->vertical || !Near(upright->width, 0.008) || !Near(upright->height, 0.22) ||
      bar->vertical || !problems.empty())
    return 54;
  const auto odd_up = mg::ParseBarIni("heartbeat = 0x80B8B55C\nvalue = 0x80B8B56C\nmax = 0x80B8B5AC\nvertical = maybe\n",
                                   "bar", &problems);
  if (!odd_up || odd_up->vertical || problems.size() != 1)
    return 55;

  // 6. Levels: a row of maxima, the most it can be, and a level.
  problems.clear();
  const auto levels = mg::ParseBarIni("heartbeat = 0x80B8B55C\nvalue = 0x80B8B56C\nmax_row = 0x80B8B4A8\n"
                                      "full = 0x80B8B4C8\nlevel = 0x80B8B498\nvertical = yes\nlabel = AIR\n",
                                      "bar aire", &problems);
  if (!levels || levels->max != 0 || levels->max_row != 0x80B8B4A8 || levels->full != 0x80B8B4C8 ||
      levels->level != 0x80B8B498 || !problems.empty())
    return 56;
  Memory lm;
  mg::ModBar lb(*levels);
  lm.words[0x80B8B4C8] = Bits(160.0f);       // full
  lm.words[0x80B8B4A8] = Bits(100.0f);       // port 0's max: level 1
  lm.words[0x80B8B498] = 1;                  // level 1
  lm.words[0x80B8B56C] = Bits(50.0f);
  double t6 = 0.0;
  for (int k = 0; k < 20; ++k)
  {
    lm.words[0x80B8B55C] = 1 + k;
    lb.Update(lm.Reader(), t6 += 0.016);
  }
  // Half full, 100 of 160 long, level 1, no burst at first sight.
  if (!Near(lb.Look().fill, 0.5) || !Near(lb.Look().length, 100.0 / 160.0) || lb.Look().level != 1 ||
      lb.Look().level_up != 0.0f)
    return 57;
  // Level 2: 130, full; it bursts and grows towards 130 of 160.
  lm.words[0x80B8B4A8] = Bits(130.0f);
  lm.words[0x80B8B498] = 2;
  lm.words[0x80B8B56C] = Bits(130.0f);
  lm.words[0x80B8B55C] = 100;
  lb.Update(lm.Reader(), t6 += 0.016);
  const float growing = lb.Look().length;
  if (lb.Look().level != 2 || !(lb.Look().level_up > 0.95f) || !(growing > 0.625f && growing < 0.8125f))
    return 58;
  for (int k = 0; k < 100; ++k)
  {
    lm.words[0x80B8B55C] = 101 + k;
    lb.Update(lm.Reader(), t6 += 0.016);
  }
  if (!Near(lb.Look().length, 130.0 / 160.0) || !Near(lb.Look().fill, 1.0) || lb.Look().level_up != 0.0f)
    return 59;
  // Without max_row nor max, it can't work.
  problems.clear();
  if (mg::ParseBarIni("heartbeat = 0x80B8B55C\nvalue = 0x80B8B56C\nfull = 0x80B8B4C8\n", "bar", &problems) ||
      problems.size() != 1)
    return 60;

  // 7. The level's text (as written, "Lvl" if not said) and the warning,
  // in the launcher's language or the one for any other.
  if (levels->level_text != "Lvl" || !levels->warning_texts.empty() || !Near(levels->warning, 0.2) ||
      !mg::BarWarningText(*levels, "es").empty())
    return 61;
  problems.clear();
  const auto warned = mg::ParseBarIni("heartbeat = 0x80B8B55C\nvalue = 0x80B8B56C\nmax = 0x80B8B5AC\n"
                                      "empty = 0x80B8B58C\nlevel_text = Nv\nwarning = 0.25\n"
                                      "warning_text = Warning\nwarning_text_ES = PELIGRO\n",
                                      "bar aire", &problems);
  if (!warned || warned->level_text != "Nv" || !Near(warned->warning, 0.25) || !problems.empty() ||
      mg::BarWarningText(*warned, "es") != "PELIGRO" || mg::BarWarningText(*warned, "en") != "WARNING" ||
      mg::BarWarningText(*warned, "ja") != "WARNING")
    return 62;
  const auto bad_text = mg::ParseBarIni("heartbeat = 0x80B8B55C\nvalue = 0x80B8B56C\nmax = 0x80B8B5AC\n"
                                        "level_text = Lv1\nwarning_text = TOO MUCH\nwarning_text_es =\n",
                                        "bar", &problems);
  if (!bad_text || bad_text->level_text != "Lvl" || !bad_text->warning_texts.empty() || problems.size() != 3)
    return 63;
  // Below `warning` it is critical, from then on; it stops only clearly over it.
  Memory wm;
  mg::ModBar wb(*warned);
  wm.words[0x80B8B5AC] = Bits(100.0f);
  wm.words[0x80B8B56C] = Bits(60.0f);
  double t7 = 0.0;
  const auto run = [&](float value, int frames) {
    wm.words[0x80B8B56C] = Bits(value);
    for (int k = 0; k < frames; ++k)
    {
      wm.words[0x80B8B55C] += 1;
      wb.Update(wm.Reader(), t7 += 0.016);
    }
  };
  run(60.0f, 10);
  if (wb.Look().warning >= 0)
    return 64;
  run(20.0f, 10);
  const double since = wb.Look().warning;
  if (!(since >= 0.0 && since < 0.17))
    return 65;
  run(26.0f, 5);  // over 0.25, but not by 0.02: still
  if (!(wb.Look().warning > since))
    return 66;
  run(28.0f, 1);
  if (wb.Look().warning >= 0)
    return 67;
  // Empty is critical whatever the value says.
  wm.words[0x80B8B58C] = 1;
  run(50.0f, 2);
  if (!(wb.Look().warning >= 0))
    return 68;
  wm.words[0x80B8B58C] = 0;
  run(50.0f, 1);
  if (wb.Look().warning >= 0)
    return 69;

  // 8. The level-up banner: its text by language (letters, spaces and "!"),
  // where it goes, and how long since the level went up.
  problems.clear();
  const auto banner = mg::ParseBarIni("heartbeat = 0x80B8B55C\nvalue = 0x80B8B56C\nmax_row = 0x80B8B4A8\n"
                                      "full = 0x80B8B4C8\nlevel = 0x80B8B498\nlevel_up_text = Level up!\n"
                                      "level_up_text_es = SUBES DE NIVEL!\nlevel_up_y = 0.25\n",
                                      "bar aire", &problems);
  if (!banner || !problems.empty() || mg::BarLevelUpText(*banner, "es") != "SUBES DE NIVEL!" ||
      mg::BarLevelUpText(*banner, "ja") != "LEVEL UP!" || !Near(banner->level_up_y, 0.25) ||
      !Near(banner->level_up_x, 0.5) || !mg::BarWarningText(*banner, "en").empty() ||
      !Near(banner->level_up_size, 0.06))
    return 70;
  problems.clear();
  const auto smaller = mg::ParseBarIni("heartbeat = 0x80B8B55C\nvalue = 0x80B8B56C\nmax = 0x80B8B5AC\n"
                                     "level_up_size = 0.045\n", "bar", &problems);
  const auto tiny = mg::ParseBarIni("heartbeat = 0x80B8B55C\nvalue = 0x80B8B56C\nmax = 0x80B8B5AC\n"
                                    "level_up_size = 0.5\n", "bar", &problems);
  if (!smaller || !Near(smaller->level_up_size, 0.045) || !tiny || problems.size() != 1)
    return 76;
  problems.clear();
  const auto bad_banner = mg::ParseBarIni("heartbeat = 0x80B8B55C\nvalue = 0x80B8B56C\nmax = 0x80B8B5AC\n"
                                          "level_up_text = LEVEL UP?\nwarning_text = UP!\n"
                                          "level_up_text_es = MUCHISIMO MAS LARGO\n",
                                          "bar", &problems);
  if (!bad_banner || !bad_banner->level_up_texts.empty() || !bad_banner->warning_texts.empty() ||
      problems.size() != 3)
    return 71;
  Memory um;
  mg::ModBar ub(*banner);
  um.words[0x80B8B4C8] = Bits(160.0f);
  um.words[0x80B8B4A8] = Bits(100.0f);
  um.words[0x80B8B56C] = Bits(100.0f);
  um.words[0x80B8B498] = 1;
  double t8 = 0.0;
  const auto step = [&](int frames) {
    for (int k = 0; k < frames; ++k)
    {
      um.words[0x80B8B55C] += 1;
      ub.Update(um.Reader(), t8 += 0.016);
    }
  };
  step(20);
  if (ub.Look().level_up_since >= 0)
    return 72;
  um.words[0x80B8B498] = 2;
  um.words[0x80B8B4A8] = Bits(130.0f);
  step(1);
  if (!(ub.Look().level_up_since >= 0 && ub.Look().level_up_since < 0.02) || !(ub.Look().level_up > 0.9f))
    return 73;
  step(60);  // ~1 s: the halo is over, the banner isn't
  if (ub.Look().level_up != 0.0f || !(ub.Look().level_up_since > 0.9))
    return 74;
  step(50);
  if (ub.Look().level_up_since >= 0)
    return 75;

  // 16. More meters ([meter ...]), style = bar, and vignettes ([vignette ...]).
  const auto parts3 = mg::SplitHudIni(
      "heartbeat = 0x80B7FB80\n"
      "value = 0x80B7FBE4\n"
      "step = 0x80B7FAF0\n"
      "[meter]\n"
      "x = 0.40\n"
      "[bar aire]\n"
      "heartbeat = 0x80B8B55C\n"
      "[meter salto]\n"
      "heartbeat = 0x809300B8\n"
      "value = 0x809300C8\n"
      "step = 0x80930128\n"
      "style = bar\n"
      "[vignette nitro]\n"
      "heartbeat = 0x80B8B55C\n"
      "value = 0x80A62530\n"
      "strength = 0.4\n"
      "color = #001A33\n"
      "lines = 0.6\n"
      "magic_address = 0x808EECD8\n"
      "magic_value = 0x809D0A9C\n");
  if (parts3.bars.size() != 1 || parts3.meters.size() != 1 || parts3.vignettes.size() != 1 ||
      !parts3.meter_has_keys || parts3.meters[0].name != "meter salto")
    return 77;
  {
    std::vector<std::string> p3;
    const auto main_meter = mg::ParseHudIni(parts3.meter, &p3);  // [meter] alone is still the main one
    const auto jump = mg::ParseHudIni(parts3.meters[0].text, &p3);
    if (!p3.empty() || !main_meter || !jump || main_meter->value != 0x80B7FBE4 ||
        !Near(main_meter->x, 0.40) || jump->value != 0x809300C8 || jump->style != mg::GaugeStyle::Bar ||
        jump->steps.size() != 1)
      return 78;
    // A problem's line is still hud.ini's.
    std::vector<std::string> p4;
    (void)mg::ParseHudIni(mg::SplitHudIni("[meter x]\nheartbeat = 1\n").meters[0].text, &p4);
    if (p4.empty() || p4[0].rfind("line 2:", 0) != 0)
      return 79;
  }
  {
    std::vector<std::string> p5;
    const auto v = mg::ParseVignetteIni(parts3.vignettes[0].text, parts3.vignettes[0].name, &p5);
    if (!p5.empty() || !v || v->value != 0x80A62530 || v->heartbeat != 0x80B8B55C ||
        !Near(v->strength, 0.4) || v->color != 0x001A33 || !Near(v->lines, 0.6) ||
        v->lines_color != 0xFFFFFF || v->magic_value != 0x809D0A9C)
      return 80;
    std::vector<std::string> p6;
    const auto bad = mg::ParseVignetteIni("value = 0x80A62530\nstrength = 2\nwhat = 1\n", "vignette x", &p6);
    if (bad || p6.size() != 3)
      return 81;
    // How much it shows: follows the float of its port while the heartbeat goes.
    mg::ModVignette vig(*v);
    vig.SetPort(1);
    Memory vm;
    vm.words[0x808EECD8] = 0x809D0A9C;
    double tv = 0.0;
    const auto run = [&](int frames, bool beat) {
      for (int k = 0; k < frames; ++k)
      {
        if (beat)
          vm.words[0x80B8B55C + 4] += 1;
        vig.Update(vm.Reader(), tv += 0.016);
      }
    };
    vm.words[0x80A62530 + 4] = Bits(1.0f);
    vm.words[0x80A62530] = Bits(0.3f);  // another port's
    run(2, true);
    run(8, true);
    if (!(vig.Look().amount > 0.99f))
      return 82;
    vm.words[0x80A62530 + 4] = Bits(0.5f);
    run(4, true);
    const float going = vig.Look().amount;
    run(20, true);
    if (!(going > 0.55f && going < 0.95f) || !Near(vig.Look().amount, 0.5))
      return 83;
    run(30, false);  // the heartbeat stops: it fades
    if (vig.Look().amount != 0.0f)
      return 84;
    vm.words[0x80A62530 + 4] = Bits(std::nanf(""));
    run(20, true);
    if (vig.Look().amount != 0.0f)
      return 85;
    vm.words[0x80A62530 + 4] = Bits(1.0f);
    vm.words[0x808EECD8] = 0;  // its code isn't there
    run(20, true);
    if (vig.Look().amount != 0.0f)
      return 86;
  }
  {
    // number = no: the bar without the level's number.
    std::vector<std::string> p7;
    const auto plain = mg::ParseHudIni("heartbeat = 0x809300B8\nvalue = 0x809300C8\nstep = 0x80930128\n"
                                       "style = bar\nnumber = no\n", &p7);
    const auto with = mg::ParseHudIni("heartbeat = 0x809300B8\nvalue = 0x809300C8\nstep = 0x80930128\n", &p7);
    std::vector<std::string> p8;
    (void)mg::ParseHudIni("heartbeat = 0x809300B8\nvalue = 0x809300C8\nstep = 0x80930128\nnumber = maybe\n", &p8);
    if (!p7.empty() || !plain || plain->number || !with || !with->number || p8.size() != 1)
      return 87;
  }
  {
    // 17. Screen effects ([screen ...]): a shader of the mod's and its option.
    const auto parts4 = mg::SplitHudIni(
        "[vignette nitro]\nheartbeat = 0x80B8B55C\nvalue = 0x80A62530\n"
        "[screen nitro]\n"
        "heartbeat = 0x80B8B55C\n"
        "value = 0x80A62530\n"
        "magic_address = 0x808EECD8\n"
        "magic_value = 0x809D0A9C\n"
        "port = 1\n"
        "shader = fx/nitro.glsl\n");
    if (parts4.screens.size() != 1 || parts4.vignettes.size() != 1)
      return 88;
    std::vector<std::string> p9;
    const auto screen = mg::ParseScreenIni(parts4.screens[0].text, parts4.screens[0].name, &p9);
    if (!p9.empty() || !screen || screen->shader != "fx/nitro.glsl" || screen->option != "AMOUNT" ||
        screen->follow.value != 0x80A62530 || screen->follow.port != 1 ||
        screen->follow.magic_value != 0x809D0A9C)
      return 89;
    std::vector<std::string> p10;
    const auto bad = mg::ParseScreenIni("heartbeat = 0x80B8B55C\nvalue = 0x80A62530\nshader = ../x.glsl\n"
                                        "option = 2BAD\nstrength = 0.5\n", "screen x", &p10);
    if (bad || p10.size() != 4 || p10[0].find("line 3") == std::string::npos)
      return 90;
    std::vector<std::string> p11;
    const auto named = mg::ParseScreenIni("heartbeat = 0x80B8B55C\nvalue = 0x80A62530\nshader = n.GLSL\n"
                                          "option = MY_AMOUNT2  # comment\n", "screen y", &p11);
    if (!p11.empty() || !named || named->option != "MY_AMOUNT2" || named->shader != "n.GLSL")
      return 91;
    if (mg::ScreenShaderName("Sonic Riders: Heartburst Collection", "fx/nitro.glsl") !=
            "mod_Sonic_Riders__Heartburst_Collection_nitro" ||
        mg::ScreenShaderName("a", "b.glsl") != "mod_a_b")
      return 92;
  }
  return 0;
}
