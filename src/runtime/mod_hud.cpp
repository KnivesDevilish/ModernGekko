#include "mod_hud.hpp"

#include "mod_hud_core.hpp"
#include "mod_hud_draw.hpp"

#include "launcher_text.hpp"  // the launcher's language, for the bars' warnings

#include "Common/Buffer.h"
#include "Common/CommonTypes.h"
#include "Common/FileUtil.h"
#include "Common/HookableEvent.h"
#include "Common/Image.h"
#include "Core/Core.h"
#include "Core/HW/Memmap.h"
#include "Core/System.h"
#include "VideoCommon/AbstractGfx.h"
#include "VideoCommon/AbstractTexture.h"
#include "VideoCommon/PostProcessing.h"
#include "VideoCommon/Present.h"
#include "VideoCommon/RenderState.h"
#include "VideoCommon/TextureConfig.h"

#include <imgui.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace moderngekko::detail
{
namespace
{
namespace fs = std::filesystem;

std::string PathText(const fs::path& path)
{
  const auto text = path.u8string();
  return std::string(text.begin(), text.end());
}

// A sprite meter's sheet (style = sprite), as the 4:3 border's pictures
// (game_border.cpp): read when the game starts, its texture made on the video
// thread the first time it is drawn.
struct SpriteSheet
{
  SpriteGrid grid;
  // RGBA, kept to make the texture again for a new video backend.
  Common::UniqueBuffer<u8> pixels;
  std::unique_ptr<AbstractTexture> texture;
  const VideoCommon::Presenter* presenter = nullptr;
  bool failed = false;
};

// Reads `config`'s sheet from `mod`; none, with why in `problem`, when it
// can't be read or cut into its cells.
std::unique_ptr<SpriteSheet> ReadSpriteSheet(const fs::path& mod, const ModHudConfig& config,
                                             std::string* problem)
{
  const fs::path path =
      mod / fs::path(std::u8string(config.sprite.begin(), config.sprite.end()));
  std::ifstream file(path, std::ios::binary);
  if (!file)
  {
    *problem = "can't read " + config.sprite;
    return nullptr;
  }
  const std::vector<u8> bytes{std::istreambuf_iterator<char>(file),
                              std::istreambuf_iterator<char>()};
  auto sheet = std::make_unique<SpriteSheet>();
  u32 width = 0;
  u32 height = 0;
  if (bytes.empty() ||
      !Common::LoadPNG(std::span<const u8>(bytes), &sheet->pixels, &width, &height) ||
      width == 0 || height == 0)
  {
    *problem = config.sprite + " is not a PNG picture";
    return nullptr;
  }
  std::string why;
  const auto grid = MakeSpriteGrid(config, width, height, &why);
  if (!grid)
  {
    *problem = config.sprite + ": " + why;
    return nullptr;
  }
  sheet->grid = *grid;
  return sheet;
}

bool HasTexture(SpriteSheet& sheet)
{
  if (sheet.texture && sheet.presenter == g_presenter.get())
    return true;
  if (sheet.failed)
    return false;
  // A texture of a video backend that is gone can't be destroyed any more.
  if (sheet.texture)
    (void)sheet.texture.release();
  const SpriteGrid& grid = sheet.grid;
  const TextureConfig config(grid.width, grid.height, 1, 1, 1, AbstractTextureFormat::RGBA8, 0,
                             AbstractTextureType::Texture_2DArray);
  sheet.texture = g_gfx->CreateTexture(config, "mod hud sprite");
  if (!sheet.texture)
  {
    std::cerr << "mod hud: can't make a " << grid.width << "x" << grid.height << " texture\n";
    sheet.failed = true;
    return false;
  }
  sheet.texture->Load(0, grid.width, grid.height, grid.width, sheet.pixels.data(),
                      sheet.pixels.size());
  sheet.presenter = g_presenter.get();
  return true;
}

// The video backend draws the on-screen UI with point sampling; the sprites
// are scaled, so they are drawn with linear sampling and the UI's own is put
// back after them, as the border does.
void UseLinearSampling(const ImDrawList*, const ImDrawCmd*)
{
  g_gfx->SetSamplerState(0, RenderState::GetLinearSamplerState());
}

void UsePointSampling(const ImDrawList*, const ImDrawCmd*)
{
  g_gfx->SetSamplerState(0, RenderState::GetPointSamplerState());
}
}  // namespace

struct ModHud::State
{
  std::vector<ModGauge> gauges;    // the meter outside the sections, and [meter ...] ones
  std::vector<ModBar> bars;        // hud.ini's [bar...] sections
  std::vector<ModVignette> vignettes;  // its [vignette...] sections
  // [screen...] sections: each follows its value, and gives it to its shader's
  // option while that shader (by its name) is the post-processing one.
  struct Screen
  {
    ModVignette follow;
    std::string shader_name;
    std::string option;
  };
  std::vector<Screen> screens;
  // One for each gauge: its sheet, or none (not a sprite, or it couldn't be
  // read: then it is drawn as a flame).
  std::vector<std::unique_ptr<SpriteSheet>> sprites;
  // Held while the meters read the game's memory; the state callback takes it
  // to say Dolphin is stopping, so from then on they don't.
  std::mutex mutex;
  bool stopping = false;
  Common::EventHook state_hook;
  int last_frame = -1;
  std::chrono::steady_clock::time_point start = std::chrono::steady_clock::now();
};

std::string ModHud::InstallScreenShader(const std::vector<fs::path>& mods)
{
  std::string installed;
  for (const fs::path& mod : mods)
  {
    std::error_code ec;
    const fs::path ini_path = mod / "hud.ini";
    if (!fs::is_regular_file(ini_path, ec))
      continue;
    std::ifstream file(ini_path, std::ios::binary);
    if (!file)
      continue;
    const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    const std::string name = PathText(mod.filename());
    for (const HudIniParts::Bar& section : SplitHudIni(text).screens)
    {
      std::vector<std::string> problems;
      const auto config = ParseScreenIni(section.text, section.name, &problems);
      if (!config)
        continue;  // Create says why
      if (!installed.empty())
      {
        std::cerr << "mod hud: " << name << ": [" << section.name
                  << "] left out: only one screen effect works at a time\n";
        continue;
      }
      const fs::path source = mod / fs::path(std::u8string(config->shader.begin(), config->shader.end()));
      std::ifstream shader_file(source, std::ios::binary);
      const std::string code{std::istreambuf_iterator<char>(shader_file), std::istreambuf_iterator<char>()};
      if (!shader_file.is_open() || code.empty())
      {
        std::cerr << "mod hud: " << name << ": [" << section.name << "] can't read " << config->shader
                  << '\n';
        continue;
      }
      const std::string shader_name = ScreenShaderName(name, config->shader);
      const std::string dir = File::GetUserPath(D_SHADERS_IDX);
      const std::string path = dir + shader_name + ".glsl";
      std::string old;
      if (!(File::ReadFileToString(path, old) && old == code) &&
          !(File::CreateFullPath(dir) && File::WriteStringToFile(path, code)))
      {
        std::cerr << "mod hud: " << name << ": [" << section.name << "] can't write " << path << '\n';
        continue;
      }
      std::cerr << "mod hud: " << name << ": [" << section.name << "], the post-processing shader "
                << shader_name << '\n';
      installed = shader_name;
    }
  }
  return installed;
}

std::unique_ptr<ModHud> ModHud::Create(const std::vector<fs::path>& mods, bool netplay,
                                       const std::vector<int>& local_ports)
{
  auto state = std::make_unique<State>();
  for (const fs::path& mod : mods)
  {
    const fs::path ini_path = mod / "hud.ini";
    std::error_code ec;
    if (!fs::is_regular_file(ini_path, ec))
      continue;
    const std::string name = PathText(mod.filename());
    std::ifstream file(ini_path, std::ios::binary);
    if (!file)
    {
      std::cerr << "mod hud: " << name << ": can't read hud.ini\n";
      continue;
    }
    const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
    const HudIniParts parts = SplitHudIni(text);
    // Its bars ([bar...] sections).
    for (const HudIniParts::Bar& section : parts.bars)
    {
      std::vector<std::string> problems;
      auto bar = ParseBarIni(section.text, section.name, &problems);
      for (const std::string& problem : problems)
        std::cerr << "mod hud: " << name << ": hud.ini, " << problem << '\n';
      if (!bar)
      {
        std::cerr << "mod hud: " << name << ": [" << section.name << "] left out\n";
        continue;
      }
      const int port = MeterPort(bar->port, netplay, local_ports);
      std::cerr << "mod hud: " << name << ": a bar, [" << section.name << "], "
                << (port < 0 ? std::string("no port (watching)")
                             : "port " + std::to_string(port + 1))
                << '\n';
      state->bars.emplace_back(std::move(*bar));
      state->bars.back().SetPort(port);
    }
    // Its vignettes ([vignette...] sections).
    for (const HudIniParts::Bar& section : parts.vignettes)
    {
      std::vector<std::string> problems;
      auto vignette = ParseVignetteIni(section.text, section.name, &problems);
      for (const std::string& problem : problems)
        std::cerr << "mod hud: " << name << ": hud.ini, " << problem << '\n';
      if (!vignette)
      {
        std::cerr << "mod hud: " << name << ": [" << section.name << "] left out\n";
        continue;
      }
      const int port = MeterPort(vignette->port, netplay, local_ports);
      std::cerr << "mod hud: " << name << ": a vignette, [" << section.name << "], "
                << (port < 0 ? std::string("no port (watching)")
                             : "port " + std::to_string(port + 1))
                << '\n';
      state->vignettes.emplace_back(std::move(*vignette));
      state->vignettes.back().SetPort(port);
    }
    // Its screen effects ([screen...] sections).
    for (const HudIniParts::Bar& section : parts.screens)
    {
      std::vector<std::string> problems;
      auto screen = ParseScreenIni(section.text, section.name, &problems);
      for (const std::string& problem : problems)
        std::cerr << "mod hud: " << name << ": hud.ini, " << problem << '\n';
      if (!screen)
      {
        std::cerr << "mod hud: " << name << ": [" << section.name << "] left out\n";
        continue;
      }
      const int port = MeterPort(screen->follow.port, netplay, local_ports);
      State::Screen entry{ModVignette(screen->follow), ScreenShaderName(name, screen->shader),
                          screen->option};
      entry.follow.SetPort(port);
      state->screens.push_back(std::move(entry));
    }
    // Its meters: the lines outside the sections, if it has them, and each
    // [meter ...] section.
    const auto add_meter = [&](const std::string& text, const std::string& label) {
      std::vector<std::string> problems;
      auto config = ParseHudIni(text, &problems);
      for (const std::string& problem : problems)
        std::cerr << "mod hud: " << name << ": hud.ini, " << label << problem << '\n';
      if (!config)
      {
        std::cerr << "mod hud: " << name << ": " << label << "left out\n";
        return;
      }
      std::unique_ptr<SpriteSheet> sheet;
      if (config->style == GaugeStyle::Sprite)
      {
        std::string problem;
        sheet = ReadSpriteSheet(mod, *config, &problem);
        if (!sheet)
          std::cerr << "mod hud: " << name << ": hud.ini, " << label << problem << ": a flame instead\n";
      }
      const int port = MeterPort(config->port, netplay, local_ports);
      std::cerr << "mod hud: " << name << ": " << label << "a meter with " << config->steps.size()
                << " level(s), "
                << (port < 0 ? std::string("no port (watching)")
                             : "port " + std::to_string(port + 1));
      if (sheet)
        std::cerr << ", " << config->sprite << " (" << sheet->grid.stages << " stage(s) of "
                  << sheet->grid.frames << " frame(s))\n";
      else if (config->style == GaugeStyle::Bar)
        std::cerr << ", a bar\n";
      else if (config->style != GaugeStyle::Arc)
        std::cerr << ", a flame\n";
      else
        std::cerr << "\n";
      state->gauges.emplace_back(std::move(*config));
      state->gauges.back().SetPort(port);
      state->sprites.push_back(std::move(sheet));
    };
    if (parts.meter_has_keys)
      add_meter(parts.meter, "");
    for (const HudIniParts::Bar& section : parts.meters)
      add_meter(section.text, "[" + section.name + "] ");
  }
  if (state->gauges.empty() && state->bars.empty() && state->vignettes.empty() &&
      state->screens.empty())
    return nullptr;
  return std::unique_ptr<ModHud>(new ModHud(std::move(state)));
}

ModHud::ModHud(std::unique_ptr<State> state) : m_state(std::move(state))
{
  m_state->state_hook = Core::AddOnStateChangedCallback([state = m_state.get()](Core::State s) {
    if (s == Core::State::Stopping || s == Core::State::Uninitialized)
    {
      std::lock_guard lock(state->mutex);
      state->stopping = true;
    }
  });
}

ModHud::~ModHud()
{
  m_state->state_hook = {};
  // As the border's: Dolphin destroys its video backend before this, and a
  // texture can't be destroyed after its backend; the process ends soon
  // after the game.
  for (auto& sheet : m_state->sprites)
  {
    if (sheet)
      (void)sheet->texture.release();
  }
}

void ModHud::AddToFrame()
{
  if (!g_presenter || !g_gfx || !ImGui::GetCurrentContext())
    return;
  // Once per frame of the on-screen UI, as the border.
  const int frame = ImGui::GetFrameCount();
  if (frame == m_state->last_frame)
    return;
  m_state->last_frame = frame;
  const double now =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - m_state->start).count();
  {
    std::lock_guard lock(m_state->mutex);
    Core::System& system = Core::System::GetInstance();
    const Core::State core = Core::GetState(system);
    const bool readable =
        !m_state->stopping && (core == Core::State::Running || core == Core::State::Paused);
    Memory::MemoryManager& memory = system.GetMemory();
    const std::uint8_t* ram = readable ? memory.GetRAM() : nullptr;
    const std::uint32_t ram_size = readable ? memory.GetRamSizeReal() : 0;
    // Nothing to read (the game stopping): the meters see no heartbeat and fade.
    const auto read = [ram, ram_size](std::uint32_t address) -> std::optional<std::uint32_t> {
      const std::uint32_t offset = address - 0x80000000u;
      if (!ram || address < 0x80000000u || (address & 3) != 0 || offset + 4 > ram_size)
        return std::nullopt;
      const std::uint8_t* p = ram + offset;
      return (std::uint32_t{p[0]} << 24) | (std::uint32_t{p[1]} << 16) |
             (std::uint32_t{p[2]} << 8) | std::uint32_t{p[3]};
    };
    for (ModGauge& gauge : m_state->gauges)
      gauge.Update(read, now);
    for (ModBar& bar : m_state->bars)
      bar.Update(read, now);
    for (ModVignette& vignette : m_state->vignettes)
      vignette.Update(read, now);
    for (State::Screen& screen : m_state->screens)
      screen.follow.Update(read, now);
  }
  // The screen effects: their value to their shader's option, while it is the
  // post-processing shader (it was chosen before the game started).
  if (VideoCommon::PostProcessing* post = g_presenter->GetPostProcessor())
  {
    VideoCommon::PostProcessingConfiguration* config = post->GetConfig();
    for (const State::Screen& screen : m_state->screens)
    {
      if (config->GetShader() == screen.shader_name && config->GetOptions().contains(screen.option))
        config->SetOptionf(screen.option, 0, screen.follow.Look().amount);
    }
  }
  // The game's picture in the window, from the last frame presented.
  const auto& game = g_presenter->GetTargetRectangle();
  const ImVec2 origin(static_cast<float>(game.left), static_cast<float>(game.top));
  const ImVec2 size(static_cast<float>(game.GetWidth()), static_cast<float>(game.GetHeight()));
  ImDrawList* list = ImGui::GetBackgroundDrawList();
  // The vignettes under everything, then the bars, so a meter over one is seen.
  for (const ModVignette& vignette : m_state->vignettes)
    DrawScreenVignette(list, vignette.Config(), vignette.Look(), origin, size);
  const char* language = frontend::LanguageCode(frontend::ActiveLanguage().load());
  for (const ModBar& bar : m_state->bars)
    DrawBar(list, bar.Config(), bar.Look(), origin, size, language);
  for (std::size_t i = 0; i < m_state->gauges.size(); ++i)
  {
    const ModGauge& gauge = m_state->gauges[i];
    const GaugeLook look = gauge.Look();
    if (std::max(look.alpha, look.burst) <= 0.002f)
      continue;
    SpriteSheet* sheet = m_state->sprites[i].get();
    if (!sheet || !HasTexture(*sheet))
    {
      // A sprite without its sheet is drawn as a flame.
      DrawGauge(list, gauge.Config(), look, origin, size);
      continue;
    }
    const GaugeSprite sprite{*sheet->texture, sheet->grid};
    list->AddCallback(UseLinearSampling, nullptr);
    DrawGauge(list, gauge.Config(), look, origin, size, &sprite);
    list->AddCallback(UsePointSampling, nullptr);
  }
}
}  // namespace moderngekko::detail
