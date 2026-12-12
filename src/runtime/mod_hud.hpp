#pragma once

// The mods' charge meters: a mod folder with a hud.ini (its format in
// mod_hud_core.hpp) gets a meter drawn over the game that fills while the
// mod's code charges something, as its words in the game's memory say, and
// a bar for each of its [bar...] sections that shows how full something is
// (an air gauge, say). It is
// drawn on Dolphin's on-screen UI layer, before each frame is shown, as the
// 4:3 border is (game_border.hpp): no change to the game's picture or to the
// video backends. A [screen...] section is the one exception: a shader of
// the mod's, used as Dolphin's post-processing shader, that changes the
// whole picture as the mod's words say.

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace moderngekko::detail
{
class ModHud
{
public:
  // Reads each mod's hud.ini, and the sheet of a sprite meter; nullptr when
  // no mod has a meter or a bar that works (the reasons on stderr). In Netplay (`netplay`), a meter follows this
  // computer's player (`local_ports`, MeterPort), and a spectator's shows
  // none.
  static std::unique_ptr<ModHud> Create(const std::vector<std::filesystem::path>& mods,
                                        bool netplay = false,
                                        const std::vector<int>& local_ports = {});
  // Before the game starts, when the launcher has no post-processing shader
  // chosen: copies the shader of the first [screen...] section of the mods'
  // hud.ini that works to Dolphin's Shaders folder, and returns its name, to
  // use as the post-processing shader (empty: none; the reasons on stderr).
  static std::string InstallScreenShader(const std::vector<std::filesystem::path>& mods);

  ~ModHud();
  ModHud(const ModHud&) = delete;
  ModHud& operator=(const ModHud&) = delete;

  // On the video thread, before a frame is presented (VideoEvents'
  // before_present_event): reads the mods' words and adds the meters to that
  // frame's on-screen UI.
  void AddToFrame();

  struct State;

private:
  explicit ModHud(std::unique_ptr<State> state);
  std::unique_ptr<State> m_state;
};
}  // namespace moderngekko::detail
