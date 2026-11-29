#pragma once

// The menu the player opens over the game with the menu button (M on the
// keyboard, Guide on a pad, as the first controller's profile has them):
// Continue, Quick settings, See controls, Take screenshot, Back to the
// launcher and Quit game, the last two after a question. How a screenshot
// went shows at the bottom of the screen, whether the menu is open or not.
// In solo play it pauses the game, which is drawn again under the menu while
// it stays open; in Netplay the match goes on behind it. While it is open the
// game gets no input from the controllers (Host_UIBlocksControllerState).
//
// What the menu shows and how it moves is game_menu_state.hpp, and its look
// game_menu_draw.hpp.

#include "moderngekko/runtime.hpp"
#include "screenshot.hpp"

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>

namespace moderngekko::detail
{
struct GameMenuFonts;

// How the player left the game from the menu.
enum class GameMenuChoice
{
  None,      // they didn't: the game closed some other way
  Launcher,  // Back to the launcher (to the lobby in Netplay)
  Quit,      // Quit game: the launcher closes too
};

struct GameMenuHooks
{
  // Draws the rest of Dolphin's on-screen UI layer (the 4:3 border), on the
  // video thread, when the menu draws a paused game again.
  std::function<void()> draw_others;
  // Ends the game, as closing its window does. From the menu's own thread.
  std::function<void()> stop_game;
  // Makes a quick setting's choice take effect in the game, from the menu's
  // own thread.
  std::function<void(const QuickSetting& setting, std::size_t choice)> apply_setting;
  // Takes a screenshot (screenshot.hpp), and says how the last one went.
  // Without them the menu has no Take screenshot.
  std::function<bool()> take_screenshot;
  std::function<ScreenshotStatus()> screenshot_status;
};

class GameMenu
{
public:
  // After the game has booted, and destroyed before Dolphin stops: until then
  // a thread reads the controller. nullptr when settings.enabled is false.
  static std::unique_ptr<GameMenu> Create(const GameMenuSettings& settings, GameMenuHooks hooks);
  ~GameMenu();
  GameMenu(const GameMenu&) = delete;
  GameMenu& operator=(const GameMenu&) = delete;

  // On the video thread, before a frame is presented (VideoEvents'
  // before_present_event): adds the open menu, and the screenshot notice, to
  // that frame's on-screen UI.
  void AddToFrame();

  // Whether the menu is open (the FPS counter hides under it).
  bool IsOpen() const;

  GameMenuChoice Choice() const;

private:
  struct Impl;
  explicit GameMenu(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> m_impl;
};

// The fonts the menu and the FPS counter draw with: the launcher's interface
// font with its Japanese characters, and the game selection screen's (Teko)
// for big words and numbers, added to Dolphin's on-screen UI the first time
// either is drawn. On the video thread.
const GameMenuFonts& OverlayFonts(const std::filesystem::path& release_directory);

// While the menu is open, and until its buttons are let go after it closes,
// the game reads no controller input: what Host_UIBlocksControllerState says.
bool GameMenuBlocksInput();
}  // namespace moderngekko::detail
