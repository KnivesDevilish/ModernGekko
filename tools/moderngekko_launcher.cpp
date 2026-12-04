#include "frontend_config.hpp"
#include "dol_patch.hpp"
#include "game_borders.hpp"
#include "launcher_savestates.hpp"
#include "launcher_summary.hpp"
#include "launcher_text.hpp"
#include "button_glyphs.hpp"
#include "launcher_music.hpp"
#include "launcher_patch_notes.hpp"
#include "launcher_picture.hpp"
#include "launcher_gallery.hpp"
#include "launcher_game_select.hpp"
#include "launcher_arcade.hpp"
#include "launcher_banner.hpp"
#include "launcher_controls.hpp"
#include "launcher_games.hpp"
#include "launcher_line_break.hpp"
#include "launcher_handoff.hpp"
#include "launcher_loading.hpp"
#include "launcher_process.hpp"
#include "launcher_transition.hpp"
#include "launcher_user_folder.hpp"
#include "file_mods.hpp"
#include "launcher_save.hpp"
#include "launcher_splash.hpp"
#include "launcher_title.hpp"
#include "launcher_ui.hpp"
#include "launcher_update.hpp"
#include "moderngekko/game.hpp"
#include "netplay_address.hpp"
#include "netplay_session.hpp"
#include "runner_exit_code.hpp"
#include "text_paths.hpp"
#include "windows_firewall.hpp"

#include "DiscIO/DiscExtractor.h"
#include "DiscIO/Filesystem.h"
#include "DiscIO/Volume.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
// FocusItem() and the keys' held time, for moving through the launcher with a
// gamepad.
#include <imgui_internal.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

namespace fs = std::filesystem;
// Interface texts are written in English and drawn through Tr().
using moderngekko::frontend::Format;
using moderngekko::frontend::Tr;
using moderngekko::text::EnvironmentPath;
using moderngekko::text::PathText;
using moderngekko::text::TextPath;

namespace
{
#ifndef MODERNGEKKO_FRONTEND_NAME
#define MODERNGEKKO_FRONTEND_NAME "ModernGekko"
#endif

#ifndef MODERNGEKKO_RUNNER_FILENAME
#define MODERNGEKKO_RUNNER_FILENAME "moderngekko-run"
#endif

// The launcher's own name (MODERNGEKKO_LAUNCHER_TITLE): its window's title
// and the top bar's heading. Without one, the window takes the frontend's
// name and the top bar says "Launcher".
#ifdef MODERNGEKKO_LAUNCHER_TITLE
#define MODERNGEKKO_LAUNCHER_HEADING MODERNGEKKO_LAUNCHER_TITLE
#else
#define MODERNGEKKO_LAUNCHER_TITLE MODERNGEKKO_FRONTEND_NAME
#define MODERNGEKKO_LAUNCHER_HEADING "Launcher"
#endif
// The user folder's earlier names (launcher_user_folder.hpp), as name|name.
#ifndef MODERNGEKKO_PREVIOUS_USER_DIRECTORY_NAMES
#define MODERNGEKKO_PREVIOUS_USER_DIRECTORY_NAMES ""
#endif
#ifndef MODERNGEKKO_USER_DIRECTORY_NAME
#define MODERNGEKKO_USER_DIRECTORY_NAME "moderngekko"
#endif

#ifndef MODERNGEKKO_LOG_FILENAME
#define MODERNGEKKO_LOG_FILENAME "ModernGekko.log"
#endif

#ifdef MODERNGEKKO_GAMECUBE_CONTROLLERS
constexpr std::string_view CONTROLLER_PROFILE_NAME = "GCPadNew.ini";
constexpr std::string_view CONTROLLER_PROFILE_SECTION = "[GCPad1]";
constexpr const char* CONTROLLER_MAPPED_STATUS = MODERNGEKKO_UI_TEXT("1 GameCube controller mapped");
#else
constexpr std::string_view CONTROLLER_PROFILE_NAME = "WiimoteNew.ini";
constexpr std::string_view CONTROLLER_PROFILE_SECTION = "[Wiimote1]";
constexpr const char* CONTROLLER_MAPPED_STATUS = MODERNGEKKO_UI_TEXT("1 sideways Wii Remote mapped");
#endif

// A status line kept as its English text and values, so that it is drawn in
// the language chosen at that moment (the Controls page and the footer).
struct StatusText
{
  const char* format = "";
  std::string first;
  std::string second;

  std::string Text() const { return Format(Tr(format), first.c_str(), second.c_str()); }
  std::string English() const { return Format(format, first.c_str(), second.c_str()); }
};

struct ExtractionState
{
  std::atomic<bool> running{false};
  std::atomic<unsigned> completed{0};
  std::atomic<unsigned> total{1};
  std::mutex mutex;
  std::string status;
  std::string error;
  std::optional<fs::path> finished_game;
};

struct DialogState
{
  std::mutex mutex;
  std::optional<fs::path> selected;
  std::string error;
};

struct ControllerOption
{
  std::string label;
  std::string device;
  SDL_JoystickID joystick_id = 0;  // lets the Controls page tester open this pad
};

std::string RequiredGameError(const moderngekko::GameMetadata& metadata)
{
  // One of the build's games (tools/launcher_games.hpp), or any without them.
  if (!moderngekko::frontend::AcceptsGame(metadata.disc_id))
    return Format(Tr("expected disc ID %s, found %s"),
                  moderngekko::frontend::KnownGameIds().c_str(), metadata.disc_id.c_str());
#ifdef MODERNGEKKO_REQUIRED_DOL_SHA256
  if (metadata.dol_sha256 != MODERNGEKKO_REQUIRED_DOL_SHA256)
    return Tr("main DOL does not match the pinned release");
#endif
#ifdef MODERNGEKKO_REQUIRED_REL_SHA256
  if (metadata.rel_sha256 != MODERNGEKKO_REQUIRED_REL_SHA256)
    return Tr("_Main.rel does not match the pinned release");
#endif
#ifdef MODERNGEKKO_REQUIRED_ASSETS_SHA256
  if (metadata.assets_sha256 != MODERNGEKKO_REQUIRED_ASSETS_SHA256)
    return Tr("game assets do not match the pinned release");
#endif
  return {};
}

// The launcher only compares assets_sha256 when a build pins it (see
// RequiredGameError). Without a pin, hashing the whole files/ tree just blocks
// the window for tens of seconds on a multi-GB game, so skip it. The disc ID,
// boot.bin, DOL and REL checks still run.
moderngekko::GameInspectResult InspectForLauncher(const fs::path& root)
{
  moderngekko::GameInspectOptions options;
#ifndef MODERNGEKKO_REQUIRED_ASSETS_SHA256
  options.hash_assets = false;
#endif
  return moderngekko::InspectGame(root, options);
}

std::vector<ControllerOption> EnumerateControllers()
{
  std::vector<ControllerOption> result;
  std::unordered_map<std::string, int> device_ids;
  int count = 0;
  SDL_JoystickID* joystick_ids = SDL_GetJoysticks(&count);
  for (int i = 0; i < count; ++i)
  {
    const SDL_JoystickID joystick_id = joystick_ids[i];
    const bool gamepad = SDL_IsGamepad(joystick_id);
    const char* name_value =
        gamepad ? SDL_GetGamepadNameForID(joystick_id) : SDL_GetJoystickNameForID(joystick_id);
    const std::string name = name_value && *name_value ? name_value : "Unknown Controller";
    const int device_id = device_ids[name]++;
    if (!gamepad)
      continue;
    ControllerOption option;
    option.label = device_id == 0 ? name : name + " (" + std::to_string(device_id + 1) + ")";
    option.device = "SDL/" + std::to_string(device_id) + "/" + name;
    option.joystick_id = joystick_id;
    result.emplace_back(std::move(option));
  }
  SDL_free(joystick_ids);
  return result;
}

int FindController(const std::vector<ControllerOption>& controllers, std::string_view device)
{
  const auto found = std::ranges::find(controllers, device, &ControllerOption::device);
  return found == controllers.end() ? -1 : static_cast<int>(found - controllers.begin());
}

// The folders come from the environment in Unicode (EnvironmentPath): on
// Windows, std::getenv gives them in the system's code page, which can't
// hold every user name.
fs::path DefaultUserDirectory()
{
#ifdef MODERNGEKKO_USER_DIRECTORY_IN_DOCUMENTS
#if defined(_WIN32)
  if (const auto user_profile = EnvironmentPath("USERPROFILE"))
    return *user_profile / "Documents" / MODERNGEKKO_USER_DIRECTORY_NAME;
#endif
  if (const auto home = EnvironmentPath("HOME"))
    return *home / "Documents" / MODERNGEKKO_USER_DIRECTORY_NAME;
#endif
#if defined(_WIN32)
  if (const auto local_app_data = EnvironmentPath("LOCALAPPDATA"))
    return *local_app_data / MODERNGEKKO_USER_DIRECTORY_NAME;
#endif
  if (const auto xdg = EnvironmentPath("XDG_DATA_HOME"))
    return *xdg / MODERNGEKKO_USER_DIRECTORY_NAME;
  if (const auto home = EnvironmentPath("HOME"))
    return *home / ".local/share" / MODERNGEKKO_USER_DIRECTORY_NAME;
  return TextPath(std::string(MODERNGEKKO_USER_DIRECTORY_NAME) + "-user");
}

fs::path DocumentsDirectory()
{
#if defined(_WIN32)
  if (const auto user_profile = EnvironmentPath("USERPROFILE"))
    return *user_profile / "Documents";
#endif
  if (const auto home = EnvironmentPath("HOME"))
    return *home / "Documents";
  return fs::current_path();
}

// The launcher's file as the system knows it (/proc/self/exe,
// GetModuleFileNameW); argv[0] is only a guess when it won't say: a bare name
// or a path from another working folder, as another program may start it.
fs::path ExecutableFile(const char* argv0)
{
  const fs::path known = moderngekko::text::ExecutablePath();
  if (!known.empty())
    return known;
  std::error_code ec;
  const fs::path executable = fs::weakly_canonical(TextPath(argv0), ec);
  return ec ? fs::current_path() / "launcher" : executable;
}

fs::path ExecutableDirectory(const char* argv0)
{
  return ExecutableFile(argv0).parent_path();
}

fs::path SiblingExecutable(const fs::path& release_directory, std::string name)
{
#if defined(_WIN32)
  name += ".exe";
#endif
  const fs::path sibling = release_directory / TextPath(name);
  return fs::is_regular_file(sibling) ? sibling : TextPath(name);
}

bool ApplyBundledDolPatch(const fs::path& game_root, const fs::path& release_directory,
                          bool* changed, std::string* error)
{
#ifdef MODERNGEKKO_DOL_PATCH_MANIFEST
  if (game_root.empty() || !fs::is_directory(game_root))
  {
    *changed = false;
    return true;
  }
  return moderngekko::frontend::ApplyDolPatchManifest(
      game_root / "sys" / "main.dol", release_directory / MODERNGEKKO_DOL_PATCH_MANIFEST,
      changed, error);
#else
  *changed = false;
  return true;
#endif
}

fs::path DefaultGameFile(const fs::path& user_directory, const fs::path& release_directory)
{
#ifdef MODERNGEKKO_PORTABLE_DEFAULT_GAME
  return release_directory / "default-game.txt";
#else
  return user_directory / "default-game.txt";
#endif
}

fs::path ReadDefaultGame(const fs::path& user_directory, const fs::path& release_directory)
{
  std::ifstream file(DefaultGameFile(user_directory, release_directory));
  std::string value;
  std::getline(file, value);
  if (!value.empty() && value.back() == '\r')
    value.pop_back();
  fs::path game = TextPath(value);
  if (game.is_relative())
    game = release_directory / game;
  return game;
}

bool WriteDefaultGame(const fs::path& user_directory, const fs::path& release_directory,
                      const fs::path& game, std::string* error)
{
  const fs::path destination = DefaultGameFile(user_directory, release_directory);
  std::error_code ec;
  fs::create_directories(destination.parent_path(), ec);
  std::ofstream file(destination, std::ios::trunc);
  if (!file)
  {
    if (error)
      *error = "can't save default-game.txt";
    return false;
  }
  fs::path stored = game;
#ifdef MODERNGEKKO_PORTABLE_DEFAULT_GAME
  const fs::path relative = fs::relative(game, release_directory, ec);
  if (!ec && !relative.empty())
    stored = relative;
#endif
  file << PathText(stored) << '\n';
  return true;
}

std::vector<fs::path> FindDiscImages()
{
  std::vector<fs::path> images;
  std::error_code ec;
  const fs::path documents = DocumentsDirectory();
  if (!fs::is_directory(documents, ec))
    return images;
  fs::recursive_directory_iterator iterator(documents,
                                            fs::directory_options::skip_permission_denied, ec);
  const fs::recursive_directory_iterator end;
  while (iterator != end)
  {
    if (iterator.depth() > 4)
      iterator.disable_recursion_pending();
    if (iterator->is_regular_file(ec))
    {
      std::string extension = PathText(iterator->path().extension());
      std::ranges::transform(extension, extension.begin(),
                             [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      if (extension == ".wbfs" || extension == ".iso" || extension == ".rvz")
        images.push_back(iterator->path());
    }
    iterator.increment(ec);
    if (ec)
      ec.clear();
  }
  std::ranges::sort(images);
  return images;
}

std::optional<fs::path> PrepareDisc(const fs::path& image, const fs::path& user_directory,
                                    const fs::path& release_directory, ExtractionState* state,
                                    std::string* error)
{
  std::unique_ptr<DiscIO::Volume> source = DiscIO::CreateVolume(PathText(image));
  if (!source)
  {
    *error = Tr("Image rejected: the selected file is not a valid disc image.");
    return std::nullopt;
  }
#ifndef MODERNGEKKO_REQUIRED_DISC_ID
  // A build that requires no disc (one for any GameCube or Wii game, such as
  // a test build): the disc is extracted as it is.
  return image;
#else
  const std::string source_id = source->GetGameID(source->GetGamePartition());
  if (moderngekko::frontend::AcceptsGame(source_id))
    return image;
#endif
#if defined(MODERNGEKKO_DISC_PREPARER_FILENAME) && \
    defined(MODERNGEKKO_ACCEPTED_SOURCE_DISC_ID) && defined(MODERNGEKKO_REQUIRED_DISC_ID)
  if (source_id != MODERNGEKKO_ACCEPTED_SOURCE_DISC_ID)
  {
    *error = "expected clean " MODERNGEKKO_ACCEPTED_SOURCE_DISC_ID " or patched "
             MODERNGEKKO_REQUIRED_DISC_ID "; selected " + source_id;
    return std::nullopt;
  }
  const fs::path output = user_directory / "Setup" / (MODERNGEKKO_REQUIRED_DISC_ID ".iso");
  std::error_code ec;
  fs::create_directories(output.parent_path(), ec);
  if (ec)
  {
    *error = "can't create setup directory: " + ec.message();
    return std::nullopt;
  }
  {
    std::lock_guard lock(state->mutex);
    state->status = Tr("Preparing the disc");
  }
  const fs::path preparer =
      SiblingExecutable(release_directory, MODERNGEKKO_DISC_PREPARER_FILENAME);
  const std::array<std::string, 5> storage = {
      PathText(preparer), "--input", PathText(image), "--output", PathText(output)};
  std::array<const char*, 6> arguments{};
  for (std::size_t i = 0; i < storage.size(); ++i)
    arguments[i] = storage[i].c_str();
  SDL_Process* process = SDL_CreateProcess(arguments.data(), false);
  if (!process)
  {
    *error = Format(Tr("can't start the disc preparer: %s"), SDL_GetError());
    return std::nullopt;
  }
  int exit_code = 1;
  const bool waited = SDL_WaitProcess(process, true, &exit_code);
  SDL_DestroyProcess(process);
  if (!waited || exit_code != 0)
  {
    *error = Tr("Preparing the disc failed");
    return std::nullopt;
  }
  return output;
#elif defined(MODERNGEKKO_REQUIRED_DISC_ID)
  *error = Tr("this disc is not the pinned patched release");
  return std::nullopt;
#endif
}

bool ExtractDisc(const fs::path& image, const fs::path& user_directory,
                 const fs::path& release_directory, ExtractionState* state)
{
  auto fail = [&](std::string message)
  {
    std::lock_guard lock(state->mutex);
    state->error = std::move(message);
    state->running = false;
    return false;
  };

  {
    std::lock_guard lock(state->mutex);
    state->status = Format(Tr("Opening %s"), PathText(image.filename()).c_str());
  }
  std::string preparation_error;
  const std::optional<fs::path> prepared =
      PrepareDisc(image, user_directory, release_directory, state, &preparation_error);
  if (!prepared)
    return fail(std::move(preparation_error));
  std::unique_ptr<DiscIO::Volume> volume = DiscIO::CreateVolume(PathText(*prepared));
  if (!volume)
    return fail(Tr("Image rejected: the prepared disc image could not be opened."));

  const DiscIO::Partition partition = volume->GetGamePartition();
  const DiscIO::FileSystem* filesystem = volume->GetFileSystem(partition);
  if (!filesystem || !filesystem->IsValid())
    return fail(Tr("The game's files could not be read from the disc image."));

  std::string disc_id = volume->GetGameID(partition);
  if (disc_id.size() != 6)
    return fail(Tr("the selected image has an invalid disc ID"));
  if (!moderngekko::frontend::AcceptsGame(disc_id))
    return fail(Format(Tr("this frontend requires disc ID %s; selected %s"),
                       moderngekko::frontend::KnownGameIds().c_str(), disc_id.c_str()));
#ifdef MODERNGEKKO_PORTABLE_DEFAULT_GAME
  const fs::path games_directory = release_directory;
  const fs::path output = games_directory / "Game";
#else
  const fs::path games_directory = user_directory / "games";
  const fs::path output = games_directory / disc_id;
#endif
  std::error_code ec;
  if (fs::is_directory(output, ec))
  {
    bool changed = false;
    std::string patch_error;
    if (!ApplyBundledDolPatch(output, release_directory, &changed, &patch_error))
      return fail(Format(Tr("existing extraction patching failed: %s"), patch_error.c_str()));
  }
  const auto existing = InspectForLauncher(output);
  if (existing && RequiredGameError(*existing.metadata).empty())
  {
    std::string error;
    if (!WriteDefaultGame(user_directory, release_directory, output, &error))
      return fail(error);
    std::lock_guard lock(state->mutex);
    state->finished_game = output;
    state->status = Tr("Using existing extraction");
    state->running = false;
    return true;
  }

  const fs::path staging = games_directory / (disc_id + ".extracting");
  fs::remove_all(staging, ec);
  fs::create_directories(staging / "files", ec);
  if (ec)
    return fail(Format(Tr("can't create extraction directory: %s"), ec.message().c_str()));

  {
    std::lock_guard lock(state->mutex);
    state->status = Tr("Extracting system data");
  }
  if (!DiscIO::ExportSystemData(*volume, partition, PathText(staging)))
  {
    fs::remove_all(staging, ec);
    return fail(Tr("The disc's system data could not be extracted."));
  }

  state->total = std::max(1u, filesystem->GetRoot().GetTotalChildren());
  {
    std::lock_guard lock(state->mutex);
    state->status = Tr("Extracting game files");
  }
  DiscIO::ExportDirectory(*volume, partition, filesystem->GetRoot(), true, "",
                          PathText(staging / "files"),
                          [state](const std::string& path)
                          {
                            ++state->completed;
                            std::lock_guard lock(state->mutex);
                            state->status = Format(Tr("Extracting %s"), path.c_str());
                            return false;
                          });

  bool dol_changed = false;
  std::string dol_patch_error;
  if (!ApplyBundledDolPatch(staging, release_directory, &dol_changed, &dol_patch_error))
  {
    fs::remove_all(staging, ec);
    return fail(Format(Tr("extracted DOL patching failed: %s"), dol_patch_error.c_str()));
  }

  const auto inspected = InspectForLauncher(staging);
  if (!inspected)
  {
    fs::remove_all(staging, ec);
    return fail(Format(Tr("extracted game validation failed: %s"), inspected.error.c_str()));
  }
  if (const std::string identity_error = RequiredGameError(*inspected.metadata);
      !identity_error.empty())
  {
    fs::remove_all(staging, ec);
    return fail(Format(Tr("extracted game validation failed: %s"), identity_error.c_str()));
  }

  fs::remove_all(output, ec);
  ec.clear();
  fs::rename(staging, output, ec);
  if (ec)
    return fail(Format(Tr("can't publish extracted game: %s"), ec.message().c_str()));
  std::string error;
  if (!WriteDefaultGame(user_directory, release_directory, output, &error))
    return fail(error);

  {
    std::lock_guard lock(state->mutex);
    state->finished_game = output;
    state->status = Tr("Extraction complete");
  }
  state->running = false;
  return true;
}

void SDLCALL FileDialogCallback(void* userdata, const char* const* filelist, int)
{
  auto* state = static_cast<DialogState*>(userdata);
  std::lock_guard lock(state->mutex);
  if (!filelist)
    state->error = SDL_GetError();
  else if (filelist[0])
    state->selected = TextPath(filelist[0]);  // SDL gives UTF-8
}

fs::path SiblingRunner(const char* argv0)
{
  const fs::path self = ExecutableFile(argv0);
  fs::path runner = MODERNGEKKO_RUNNER_FILENAME;
#if defined(_WIN32)
  runner += ".exe";
#endif
  const fs::path sibling = self.parent_path() / runner;
  return fs::is_regular_file(sibling) ? sibling : runner;
}

// The launcher's window as its window system names it, for the runner to
// open the game's window centred on it (--launcher-window): the X11 window ID
// or the Windows HWND. 0 elsewhere (Wayland, where windows can't place
// themselves).
std::uint64_t NativeWindowId(SDL_Window* window)
{
  const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
#if defined(_WIN32)
  return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(
      SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr)));
#else
  const Sint64 x11_window = SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0);
  return x11_window > 0 ? static_cast<std::uint64_t>(x11_window) : 0;
#endif
}

// The look shared with the Netplay lobby (theme, fonts, status pills, panels,
// buttons, images) lives in launcher_ui.hpp.
using namespace moderngekko::frontend::ui;

// Launcher-only drawing helpers.

// A Netplay dialog row that can hold an address or invite code: [field] [Show]
// Label. The field shows asterisks until Show is clicked, for players who
// stream. label_width is the dialog's label column, so the label lines up
// with the other rows. Returns true when an edit of the field has finished.
bool DrawHiddenField(const char* id, char* buffer, std::size_t size, const char* label,
                     float label_width, bool* shown)
{
  const ImGuiStyle& style = ImGui::GetStyle();
  const float show_width =
      std::max(ImGui::CalcTextSize(Tr("Show")).x, ImGui::CalcTextSize(Tr("Hide")).x) +
      style.FramePadding.x * 2.0f;
  ImGui::SetNextItemWidth(-(label_width + show_width + style.ItemInnerSpacing.x));
  ImGui::InputText(id, buffer, size,
                   *shown ? ImGuiInputTextFlags_None : ImGuiInputTextFlags_Password);
  const bool edited = ImGui::IsItemDeactivatedAfterEdit();
  ImGui::SameLine(0.0f, style.ItemInnerSpacing.x);
  if (ImGui::Button((std::string(*shown ? Tr("Hide") : Tr("Show")) + id + "_show").c_str(),
                    ImVec2(show_width, 0.0f)))
    *shown = !*shown;
  ImGui::SameLine(0.0f, style.ItemInnerSpacing.x);
  ImGui::TextUnformatted(label);
  return edited;
}

enum class LauncherPage
{
  Play,
  Settings,
  Controls,
  GameFiles,
  Mods,
  Screenshots,
  Credits,
};

// The pages in the bar's order, which LB and RB also go through.
constexpr std::array<std::pair<LauncherPage, const char*>, 7> LAUNCHER_PAGES = {{
    {LauncherPage::Play, MODERNGEKKO_UI_TEXT("PLAY")},
    {LauncherPage::Settings, MODERNGEKKO_UI_TEXT("Settings")},
    {LauncherPage::Controls, MODERNGEKKO_UI_TEXT("Controls")},
    {LauncherPage::GameFiles, MODERNGEKKO_UI_TEXT("Game Files")},
    {LauncherPage::Mods, MODERNGEKKO_UI_TEXT("Mods & expansions")},
    {LauncherPage::Screenshots, MODERNGEKKO_UI_TEXT("Screenshots")},
    {LauncherPage::Credits, MODERNGEKKO_UI_TEXT("Credits")},
}};

// How a gamepad labels its buttons, for the footer's hints.
PadStyle PadStyleOf(SDL_GamepadType type)
{
  switch (type)
  {
  case SDL_GAMEPAD_TYPE_PS3:
  case SDL_GAMEPAD_TYPE_PS4:
  case SDL_GAMEPAD_TYPE_PS5:
    return PadStyle::PlayStation;
  case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
  case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
  case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
  case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
    return PadStyle::Nintendo;
  default:
    return PadStyle::Xbox;
  }
}

// A keyboard key in a footer hint: by its name ("Esc", "Q"), or an arrow.
struct FooterKey
{
  std::string name;
  int arrow = 0;  // -1 left, 1 right: drawn instead of a name
};

// The picture of a gamepad of this kind.
DeviceIcon DeviceIconOf(SDL_GamepadType type)
{
  switch (type)
  {
  case SDL_GAMEPAD_TYPE_XBOX360:
  case SDL_GAMEPAD_TYPE_XBOXONE:
    return DeviceIcon::Xbox;
  case SDL_GAMEPAD_TYPE_PS3:
  case SDL_GAMEPAD_TYPE_PS4:
  case SDL_GAMEPAD_TYPE_PS5:
    return DeviceIcon::PlayStation;
  case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:
  case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
  case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
  case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
    return DeviceIcon::Nintendo;
  default:
    return DeviceIcon::Gamepad;
  }
}

// One hint of the footer: a button (or two) and what it does, and the key
// (or keys) that do it on the keyboard.
struct FooterHint
{
  PadButton button;
  std::optional<PadButton> second;
  const char* text;
  std::vector<FooterKey> keys;
};

// The footer's hints, right-aligned on the line at line_min (screen
// coordinates) whose right end is `right`: the gamepad's buttons, or with
// keyboard true the keys (a hint without keys is left out then). Returns how
// wide they are; with draw false, only measures them.
float DrawFooterHints(std::span<const FooterHint> all_hints, PadStyle style, bool keyboard,
                      ImFont* bold, ImVec2 line_min, float right, bool draw)
{
  std::vector<FooterHint> hints;
  for (const FooterHint& hint : all_hints)
  {
    if (!keyboard || !hint.keys.empty())
      hints.push_back(hint);
  }
  ImFont* font = ImGui::GetFont();
  const float font_size = ImGui::GetFontSize();
  const float glyph = std::floor(ImGui::GetTextLineHeight() * 0.95f);
  const float gap = ImGui::GetStyle().ItemSpacing.x;
  const auto key_width = [&](const FooterKey& key) {
    return key.arrow != 0 ? glyph : KeyCapWidth(bold, glyph, key.name);
  };
  const auto glyphs_width = [&](const FooterHint& hint) {
    float width = 0.0f;
    if (keyboard)
    {
      for (std::size_t k = 0; k < hint.keys.size(); ++k)
        width += (k > 0 ? 4.0f : 0.0f) + key_width(hint.keys[k]);
      return width;
    }
    width = PadButtonWidth(bold, glyph, style, hint.button);
    if (hint.second)
      width += 4.0f + PadButtonWidth(bold, glyph, style, *hint.second);
    return width;
  };
  float width = 0.0f;
  for (std::size_t i = 0; i < hints.size(); ++i)
  {
    width += glyphs_width(hints[i]);
    width += gap * 0.6f + ImGui::CalcTextSize(hints[i].text).x;
    if (i + 1 < hints.size())
      width += gap * 2.0f;
  }
  if (!draw)
    return width;
  ImDrawList* list = ImGui::GetWindowDrawList();
  float x = right - width;
  const float glyph_y = line_min.y + std::floor((ImGui::GetTextLineHeight() - glyph) * 0.5f);
  for (std::size_t i = 0; i < hints.size(); ++i)
  {
    if (keyboard)
    {
      for (std::size_t k = 0; k < hints[i].keys.size(); ++k)
      {
        const FooterKey& key = hints[i].keys[k];
        if (k > 0)
          x += 4.0f;
        x += key.arrow != 0 ? DrawArrowKeyCap(list, ImVec2(x, glyph_y), glyph, key.arrow < 0)
                            : DrawKeyCap(list, bold, ImVec2(x, glyph_y), glyph, key.name);
      }
    }
    else
    {
      x += DrawPadButton(list, bold, ImVec2(x, glyph_y), glyph, style, hints[i].button);
      if (hints[i].second)
        x += 4.0f + DrawPadButton(list, bold, ImVec2(x + 4.0f, glyph_y), glyph, style,
                                  *hints[i].second);
    }
    x += gap * 0.6f;
    list->AddText(font, font_size, ImVec2(x, line_min.y), ImGui::GetColorU32(ImGuiCol_TextDisabled),
                  hints[i].text);
    x += ImGui::CalcTextSize(hints[i].text).x + gap * 2.0f;
  }
  return width;
}

using LauncherBanner = LauncherImage;

// largest_width: the most pixels wide it is drawn (LoadLauncherImage).
LauncherBanner LoadLauncherBanner(SDL_Renderer* renderer, const fs::path& release_directory,
                                  float largest_width)
{
  return LoadLauncherImage(renderer, release_directory, "launcher-banner.png", "launcher banner",
                           false, largest_width);
}

// Draws the banner at the cursor, `width` wide, with the panels' rounding.
void DrawLauncherBanner(const LauncherBanner& banner, float width)
{
  const ImVec2 size(width, width * banner.aspect);
  const ImVec2 position = ImGui::GetCursorScreenPos();
  ImGui::GetWindowDrawList()->AddImageRounded(
      ImTextureRef(static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(banner.texture))),
      position, ImVec2(position.x + size.x, position.y + size.y), ImVec2(0.0f, 0.0f),
      ImVec2(1.0f, 1.0f), IM_COL32_WHITE, ImGui::GetStyle().ChildRounding);
  ImGui::Dummy(size);
}

// The system's first preferred language, such as "es" from es_VE.UTF-8, or
// empty when SDL can't tell.
std::string SystemLanguageCode()
{
  int count = 0;
  SDL_Locale** locales = SDL_GetPreferredLocales(&count);
  std::string language =
      locales && count > 0 && locales[0]->language ? locales[0]->language : "";
  SDL_free(locales);
  return language;
}

// The language menu: with compact, the menu alone (Settings has it in its
// LANGUAGE section); otherwise under a LANGUAGE label at the bottom of a
// column. setting is config.ini's "language" value; returns true when the
// player picks another one.
bool DrawLanguageMenu(std::string& setting, std::string_view system_language, float scale,
                      bool compact = false)
{
  using moderngekko::frontend::Language;
  using moderngekko::frontend::LanguageName;
  if (!compact)
  {
    const float height = ImGui::GetTextLineHeightWithSpacing() + ImGui::GetFrameHeight();
    ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), ImGui::GetWindowHeight() - height));
    ImGui::Indent(12.0f * scale);
    // White, so it reads well over the background.
    ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), "%s", Tr("LANGUAGE"));
  }
  const std::string automatic = Format(
      Tr("System (%s)"),
      LanguageName(moderngekko::frontend::ResolveLanguage("auto", system_language)));
  const std::array<std::pair<const char*, std::string>, 4> choices = {{
      {"auto", automatic},
      {"en", LanguageName(Language::English)},
      {"es", LanguageName(Language::Spanish)},
      {"ja", LanguageName(Language::Japanese)},
  }};
  const auto current = std::ranges::find_if(
      choices, [&](const auto& choice) { return setting == choice.first; });
  bool changed = false;
  // Compact (in Settings, under its LANGUAGE heading): only the menu.
  ImGui::SetNextItemWidth(-1.0f);
  if (arcade::BeginSelector("##language",
                        current != choices.end() ? current->second.c_str() : automatic.c_str()))
  {
    for (const auto& [value, label] : choices)
    {
      const bool selected = setting == value;
      if (arcade::SelectorItem(label.c_str(), selected) && !selected)
      {
        setting = value;
        changed = true;
      }
      if (selected)
        ImGui::SetItemDefaultFocus();
    }
    arcade::EndSelector();
  }
  if (!compact)
    ImGui::Unindent(12.0f * scale);
  return changed;
}

// The PLAY page's name for a savestate. The newest one is marked, as
// LauncherSavestateLabel() does, in the interface's language.
std::string SavestateLabel(const fs::path& path, bool latest)
{
  const std::string filename = moderngekko::frontend::PathText(path.filename());
  return latest ? Format(Tr("Latest - %s"), filename.c_str()) : filename;
}

// Without the CMake option (CMakeLists.txt always passes it), savestates stay.
#ifndef MODERNGEKKO_SAVESTATES
#define MODERNGEKKO_SAVESTATES 1
#endif

// The savestates the PLAY page offers to start from. A build without
// savestates (MODERNGEKKO_SAVESTATES OFF) offers none, so the choice never
// shows: its game window has no keys to make them.
std::vector<fs::path> PlaySavestates(const fs::path& user_directory)
{
#if MODERNGEKKO_SAVESTATES
  return moderngekko::frontend::ListLauncherSavestates(user_directory / "StateSaves");
#else
  (void)user_directory;
  return {};
#endif
}

// One card of the PLAY page summary: a small heading over one value. With a
// destination it is a button; the tooltip says where it leads.
struct SummaryTile
{
  const char* id = "";
  const char* heading = "";
  std::string value;
  bool warning = false;  // the value is drawn in amber
  std::string tooltip;
  bool clickable = false;
  // Shown instead of value when value doesn't fit; "..." cuts it otherwise.
  std::string short_value;
  // A picture before the value: what the player plays with.
  std::optional<DeviceIcon> icon;
};

// What the PLAY page shows below the button, built from plain values so the
// page code only gathers them.
struct PlaySummary
{
  std::uint64_t time_played_ms = 0;
  // The connected gamepad's name, or empty when the profile's pad is missing.
  std::string controller;
  // Its picture (a gamepad of its kind), or the keyboard's.
  std::optional<DeviceIcon> controller_icon;
  bool keyboard_only = false;
  // GameCube mode: the first controller also answers to the keyboard, so the
  // game is playable while the pad is unplugged.
  bool keys_without_pad = false;
  std::string_view aspect_ratio;  // "16:9", "4:3" or "custom"
  std::string_view custom_aspect; // the shape of "custom", such as "21:9"
  bool fullscreen = false;
  int installed_mods = 0;
  std::string mods_folder;
};

std::array<SummaryTile, 4> BuildPlaySummaryTiles(const PlaySummary& summary)
{
  std::array<SummaryTile, 4> tiles;
  tiles[0] = {"##summary_time", Tr("TIME PLAYED"),
              Tr(moderngekko::frontend::FormatTimePlayed(summary.time_played_ms)), false, {},
              false};

  SummaryTile& controls = tiles[1];
  controls = {"##summary_controls", Tr("CONTROLS"), {}, false, Tr("Open Controls"), true};
  controls.icon = summary.controller_icon;
  if (!summary.controller.empty())
    controls.value = summary.controller;
  else if (summary.keyboard_only)
    controls.value = Tr("Keyboard only");
  else if (summary.keys_without_pad)
  {
    controls.value = Tr("Keyboard");
    controls.tooltip = Tr("Your controller isn't connected; the keyboard still works.\n"
                          "Open Controls");
  }
  else
  {
    controls.value = Tr("Not detected");
    controls.warning = true;
  }

  const std::string aspect = summary.aspect_ratio == "custom" ? std::string(summary.custom_aspect)
                             : summary.aspect_ratio.empty()   ? std::string("16:9")
                                                              : std::string(summary.aspect_ratio);
  tiles[2] = {"##summary_display", Tr("DISPLAY"),
              summary.fullscreen ? Format(Tr("%s \xC2\xB7 Fullscreen"), aspect.c_str())
                                 : Format(Tr("%s \xC2\xB7 Window"), aspect.c_str()),
              false, Tr("Open Settings"), true,
              summary.fullscreen ? Format(Tr("%s \xC2\xB7 Full"), aspect.c_str())
                                 : Format(Tr("%s \xC2\xB7 Win"), aspect.c_str())};

  tiles[3] = {"##summary_mods", Tr("MODS"),
              summary.installed_mods == 0   ? std::string(Tr("None"))
              : summary.installed_mods == 1 ? std::string(Tr("1 on"))
                                            : Format(Tr("%d on"), summary.installed_mods),
              false,
              Format(Tr("Mods go in %s"), summary.mods_folder.c_str()) + "\n" +
                  Tr("Open Mods & expansions"),
              true};
  return tiles;
}

// Cuts text to max_width with "...", one whole UTF-8 character at a time.
std::string FitTextToWidth(ImFont* font, float size, const std::string& text, float max_width)
{
  if (font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str()).x <= max_width)
    return text;
  std::string fitted = text;
  while (!fitted.empty())
  {
    std::size_t cut = fitted.size() - 1;
    while (cut > 0 && (static_cast<unsigned char>(fitted[cut]) & 0xC0) == 0x80)
      --cut;
    fitted.erase(cut);
    while (!fitted.empty() && fitted.back() == ' ')
      fitted.pop_back();
    const std::string candidate = fitted + "...";
    if (font->CalcTextSizeA(size, FLT_MAX, 0.0f, candidate.c_str()).x <= max_width)
      return candidate;
  }
  return "...";
}

float SummaryTileHeight(float scale)
{
  const float value_size = ImGui::GetFontSize();
  return 9.0f * scale * 2.0f + value_size * 0.78f + 3.0f * scale + value_size;
}

// Draws one card at the cursor. Returns true when a clickable card is clicked.
bool DrawSummaryTile(const SummaryTile& tile, float width, ImFont* bold, float scale)
{
  const ImGuiStyle& style = ImGui::GetStyle();
  ImFont* font = ImGui::GetFont();
  const float value_size = ImGui::GetFontSize();
  const float heading_size = value_size * 0.78f;
  const ImVec2 padding(10.0f * scale, 9.0f * scale);
  const ImVec2 size(width, SummaryTileHeight(scale));
  const ImVec2 min = ImGui::GetCursorScreenPos();
  const ImVec2 max(min.x + size.x, min.y + size.y);
  // A gamepad or the keyboard can reach the cards that open a page.
  const bool pressed = ImGui::InvisibleButton(
      tile.id, size, tile.clickable ? ImGuiButtonFlags_EnableNav : ImGuiButtonFlags_None);
  const bool hovered = ImGui::IsItemHovered();
  const bool highlight = tile.clickable && hovered;

  ImDrawList* draw_list = ImGui::GetWindowDrawList();
  draw_list->AddRectFilled(min, max,
                           ImGui::GetColorU32(highlight ? ImGuiCol_FrameBgHovered : ImGuiCol_ChildBg),
                           style.ChildRounding);
  ImVec4 border = style.Colors[ImGuiCol_Border];
  if (highlight)
  {
    border = LAUNCHER_ACCENT;
    border.w = 0.55f;
  }
  draw_list->AddRect(min, max, ImGui::GetColorU32(border), style.ChildRounding, 0,
                     std::max(1.0f, style.ChildBorderSize));
  draw_list->AddText(font, heading_size, ImVec2(min.x + padding.x, min.y + padding.y),
                     ImGui::GetColorU32(ImGuiCol_TextDisabled), tile.heading);
  // The device's picture before the value, as tall as the value's letters.
  float icon_width = 0.0f;
  if (tile.icon)
  {
    const float icon_height = std::floor(value_size * 0.95f);
    icon_width = DrawDeviceIcon(draw_list,
                                ImVec2(min.x + padding.x,
                                       min.y + padding.y + heading_size + 3.0f * scale +
                                           (value_size - icon_height) * 0.5f),
                                icon_height, *tile.icon) +
                 5.0f * scale;
  }
  const float text_width = size.x - padding.x * 2.0f - icon_width;
  // The value at full size, or a little smaller, then its short form the
  // same way, and only then cut with "...": the compact window's cards stay
  // whole for nearly every value.
  std::string shown;
  float shown_size = value_size;
  const auto fit = [&](const std::string& text)
  {
    if (text.empty())
      return false;
    for (const float factor : {1.0f, 0.9f, 0.8f, 0.75f})
    {
      if (bold->CalcTextSizeA(value_size * factor, FLT_MAX, 0.0f, text.c_str()).x <= text_width)
      {
        shown = text;
        shown_size = value_size * factor;
        return true;
      }
    }
    return false;
  };
  if (!fit(tile.value) && !fit(tile.short_value))
  {
    shown_size = value_size * 0.9f;
    shown = FitTextToWidth(bold, shown_size,
                           tile.short_value.empty() ? tile.value : tile.short_value, text_width);
  }
  const ImVec4 value_color =
      tile.warning ? ImVec4(1.0f, 0.75f, 0.3f, 1.0f) : style.Colors[ImGuiCol_Text];
  // A smaller value sits a little lower, on about the same baseline.
  draw_list->AddText(bold, shown_size,
                     ImVec2(min.x + padding.x + icon_width,
                            min.y + padding.y + heading_size + 3.0f * scale +
                                (value_size - shown_size) * 0.7f),
                     ImGui::GetColorU32(value_color), shown.c_str());
  if (hovered)
  {
    if (tile.clickable)
      ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    // A cut value is shown whole in the tooltip.
    std::string tooltip = shown != tile.value ? tile.value : std::string();
    if (!tile.tooltip.empty())
      tooltip += (tooltip.empty() ? "" : "\n") + tile.tooltip;
    if (!tooltip.empty())
      ImGui::SetTooltip("%s", tooltip.c_str());
  }
  return tile.clickable && pressed;
}

// The four cards in one row. Returns the index of a clicked card, or -1.
int DrawSummaryRow(const std::array<SummaryTile, 4>& tiles, ImFont* bold, float scale)
{
  const float spacing = ImGui::GetStyle().ItemSpacing.x;
  const float width =
      std::floor((ImGui::GetContentRegionAvail().x - spacing * (tiles.size() - 1)) /
                 static_cast<float>(tiles.size()));
  int clicked = -1;
  for (std::size_t i = 0; i < tiles.size(); ++i)
  {
    if (i > 0)
      ImGui::SameLine(0.0f, spacing);
    if (DrawSummaryTile(tiles[i], width, bold, scale))
      clicked = static_cast<int>(i);
  }
  return clicked;
}

// A web address drawn as a link. A click opens it in the browser and also
// copies it, since a container such as Distrobox may have no browser to open.
void DrawWebLink(const char* label, const char* url)
{
  static double copied_at = -10.0;
  static const char* copied_url = nullptr;
  ImGui::PushStyleColor(ImGuiCol_Text, LAUNCHER_ACCENT);
  ImGui::TextUnformatted(label);
  ImGui::PopStyleColor();
  if (!ImGui::IsItemHovered())
    return;
  const ImVec2 min = ImGui::GetItemRectMin();
  const ImVec2 max = ImGui::GetItemRectMax();
  ImGui::GetWindowDrawList()->AddLine(ImVec2(min.x, max.y), max,
                                      ImGui::GetColorU32(LAUNCHER_ACCENT));
  ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
  if (ImGui::IsMouseClicked(ImGuiMouseButton_Left))
  {
    SDL_OpenURL(url);
    ImGui::SetClipboardText(url);
    copied_at = ImGui::GetTime();
    copied_url = url;
  }
  const bool just_copied = copied_url == url && ImGui::GetTime() - copied_at < 2.5;
  ImGui::SetTooltip("%s", just_copied ? Tr("Opened in your browser and copied to the clipboard")
                                      : url);
}

// One "name: detail" list of the Credits page, the names in bold.
void DimWrappedText(std::string_view text);  // below, with WrappedText

void DrawCreditsRows(const char* id, std::span<const std::array<const char*, 2>> rows,
                     ImFont* bold)
{
  if (!ImGui::BeginTable(id, 2, ImGuiTableFlags_None))
    return;
  ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthFixed);
  ImGui::TableSetupColumn("detail", ImGuiTableColumnFlags_WidthStretch);
  for (const auto& [name, detail] : rows)
  {
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    ImGui::PushFont(bold, 0.0f);
    ImGui::TextUnformatted(Tr(name));
    ImGui::PopFont();
    ImGui::TableNextColumn();
    // Wrapped as the rest of the launcher's text: Japanese, and names such
    // as stun.dolphin-emu.org, break where they should.
    DimWrappedText(Tr(detail));
  }
  ImGui::EndTable();
}

// Whether font has a glyph for every character of text (UTF-8). The
// launcher's Japanese font has only the characters its own texts use, so a
// Japanese text from outside (a mod's mod.ini, thanks.txt) shows in English
// instead when it has one the font lacks, rather than with boxes.
bool FontDrawsAll(ImFont* font, std::string_view text)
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
    if (character >= 0x80 &&
        (character > IM_UNICODE_CODEPOINT_MAX ||
         !font->IsGlyphInFont(static_cast<ImWchar>(character))))
      return false;
  }
  return true;
}

// A line of a credits file in Resources/title (music.txt, thanks.txt):
// "name | what they did", or just the name. What they did may follow in
// Spanish and Japanese too: "name | English | Español | 日本語".
struct CreditLine
{
  std::string name;
  std::vector<std::string> details;  // English, then Spanish and Japanese when there

  // What they did in the launcher's language, or else in English (also for
  // Japanese the font can't draw, FontDrawsAll).
  const std::string& Detail() const
  {
    static const std::string none;
    if (details.empty())
      return none;
    std::size_t index = 0;
    switch (moderngekko::frontend::ActiveLanguage().load())
    {
    case moderngekko::frontend::Language::Spanish:
      index = 1;
      break;
    case moderngekko::frontend::Language::Japanese:
      index = 2;
      break;
    case moderngekko::frontend::Language::English:
      break;
    }
    if (index == 2 && index < details.size() &&
        (!ImGui::GetCurrentContext() || !FontDrawsAll(ImGui::GetFont(), details[index])))
      index = 0;
    return index < details.size() && !details[index].empty() ? details[index] : details.front();
  }
};

// A credits file's lines; "#" starts a comment.
std::vector<CreditLine> ReadCreditLines(const fs::path& path)
{
  std::vector<CreditLine> lines;
  std::ifstream file(path);
  const auto trim = [](std::string text) {
    const auto first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos)
      return std::string();
    return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
  };
  std::string line;
  while (std::getline(file, line))
  {
    line = trim(line);
    if (line.empty() || line.front() == '#')
      continue;
    CreditLine credit;
    std::size_t start = 0;
    while (true)
    {
      const std::size_t bar = line.find('|', start);
      std::string part = trim(line.substr(start, bar == std::string::npos ? std::string::npos
                                                                         : bar - start));
      if (start == 0)
        credit.name = std::move(part);
      else
        credit.details.push_back(std::move(part));
      if (bar == std::string::npos)
        break;
      start = bar + 1;
    }
    lines.push_back(std::move(credit));
  }
  return lines;
}

// The launcher's music (music.txt's line, which NOW PLAYING shows) and the
// people the Credits page thanks (thanks.txt).
struct CreditsThanks
{
  std::string music;
  std::vector<CreditLine> people;
};

// Who made Sonic Riders: Source and what it is built on, credited as each
// project credits itself (the READMEs of SR-Source and ModernGekko): the author and the version
// side by side, then the people thanked (SPECIAL THANKS), then the projects and
// their licenses. version_section, when set, draws the VERSION panel beside
// CREATED BY (DrawVersionSection).
void DrawCreditsPage(ImFont* bold, const CreditsThanks& thanks,
                     const std::function<void()>& version_section = {})
{
  DrawPageHeader(Tr("Credits"),
                 Tr("Sonic Riders: Source is an independent fan project. It is not affiliated "
                    "with or endorsed by SEGA."),
                 bold);
  const bool top_columns = version_section && BeginPageColumns("##credits_top");
  BeginSection("##credits_author", Tr("CREATED BY"));
  // Naizu Akumateki, written in Japanese.
  ImGui::PushFont(bold, ImGui::GetStyle().FontSizeBase * 1.35f);
  ImGui::TextUnformatted("\xE5\xA5\x88\xE4\xBE\x9D\xE8\x8C\xB2\xE3\x83\xBB\xE6\x82\xAA\xE9\xAD\x94"
                         "\xE7\x9A\x84");
  ImGui::PopFont();
  ImGui::TextDisabled("JP: Naizu Akumateki \xC2\xB7 EN: KnivesDevilish");
  DrawWebLink("github.com/KnivesDevilish/SR-Source",
              "https://github.com/KnivesDevilish/SR-Source");
  ImGui::Spacing();
  ImGui::PushTextWrapPos(0.0f);
  ImGui::TextDisabled("%s", Tr("With the contributors and testers of Sonic Riders: Source, "
                               "for research, development and testing."));
  ImGui::PopTextWrapPos();
  EndSection();
  if (top_columns)
    NextPageColumn();
  if (version_section)
    version_section();
  if (top_columns)
    EndPageColumns();

  // Everyone thanked: what they did, then their name (thanks.txt).
  if (!thanks.people.empty())
  {
    BeginSection("##credits_thanks", Tr("SPECIAL THANKS"));
    if (ImGui::BeginTable("##credits_thanks_rows", 2, ImGuiTableFlags_None))
    {
      ImGui::TableSetupColumn("what", ImGuiTableColumnFlags_WidthFixed);
      ImGui::TableSetupColumn("who", ImGuiTableColumnFlags_WidthStretch);
      for (const CreditLine& person : thanks.people)
      {
        // "Launcher Music   SimplyChris"; just the name when the line says
        // nothing else.
        const std::string& what = person.Detail();
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::PushFont(bold, 0.0f);
        ImGui::TextUnformatted(what.empty() ? person.name.c_str() : what.c_str());
        ImGui::PopFont();
        ImGui::TableNextColumn();
        if (!what.empty())
          DimWrappedText(person.name);
      }
      ImGui::EndTable();
    }
    EndSection();
  }

  static constexpr std::array<std::array<const char*, 2>, 6> BUILT_ON = {{
      {"DolRecomp", MODERNGEKKO_UI_TEXT("Static recompilation framework")},
      {"ModernGekko", MODERNGEKKO_UI_TEXT("Runtime for GameCube/Wii recomps, by Hyperway")},
      {"RecompCore", "SpecialK / aharonahdoot"},
      {MODERNGEKKO_UI_TEXT("Recomp template"),
       MODERNGEKKO_UI_TEXT("Literally God / MrPoloGit, who also added macOS support")},
      {"Dolphin", MODERNGEKKO_UI_TEXT("The Dolphin Team and its contributors")},
      // Netplay's invite codes come from Dolphin's traversal server.
      {MODERNGEKKO_UI_TEXT("Invite codes"),
       MODERNGEKKO_UI_TEXT("Dolphin's public server (stun.dolphin-emu.org)")},
  }};
  // The projects get the wider column: their names come with a line each.
  const bool bottom_columns = BeginPageColumns("##credits_bottom", 0.6f);
  BeginSection("##credits_built_on", Tr("BUILT ON"));
  DrawCreditsRows("##credits_built_on_rows", BUILT_ON, bold);
  EndSection();

  static constexpr std::array<std::array<const char*, 2>, 6> LICENSES = {{
      {"Sonic Riders: Source", "GNU GPL v3"},
      {"ModernGekko", "GNU GPL v3"},
      {"Dolphin", MODERNGEKKO_UI_TEXT("GNU GPL v2 or later")},
      {"SDL 3", MODERNGEKKO_UI_TEXT("zlib License")},
      {"Dear ImGui, pl_mpeg, stb_vorbis", MODERNGEKKO_UI_TEXT("MIT License")},
      {"Noto Sans CJK, Teko", "SIL Open Font License 1.1"},
  }};
  if (bottom_columns)
    NextPageColumn();
  BeginSection("##credits_licenses", Tr("LICENSES"));
  DrawCreditsRows("##credits_license_rows", LICENSES, bold);
  EndSection();
  if (bottom_columns)
    EndPageColumns();

  ImGui::PushTextWrapPos(0.0f);
  if (moderngekko::frontend::PlaysSeveralGames())
    ImGui::TextDisabled("%s", Tr("Sonic Riders, Sonic Riders: Zero Gravity and their characters "
                                 "are trademarks of SEGA. Play with your own legally obtained "
                                 "copies of the games."));
  else
    ImGui::TextDisabled("%s", Tr("Sonic Riders: Zero Gravity and its characters are trademarks "
                                 "of SEGA. Play with your own legally obtained copy of the game."));
  ImGui::PopTextWrapPos();
}

#if defined(MODERNGEKKO_FRONTEND_VERSION) && defined(MODERNGEKKO_UPDATE_REPOSITORY)
// GitHub's page with the newest release. Opened in the browser and also
// copied, like DrawWebLink's links, since a container such as Distrobox may
// have no browser to open.
const char* DownloadPage()
{
  static const std::string page = moderngekko::frontend::ReleasesPage(MODERNGEKKO_UPDATE_REPOSITORY);
  return page.c_str();
}

// The top bar's notice of a newer version, next to the launcher's name: a lime pill
// that opens the download page.
void DrawNewVersionNotice(const std::string& version, float scale)
{
  static double opened_at = -10.0;
  const std::string text = Format(Tr("NEW VERSION \xC2\xB7 %s"), version.c_str());
  const ImVec2 padding(10.0f * scale, 3.0f * scale);
  const ImVec2 text_size = ImGui::CalcTextSize(text.c_str());
  const ImVec2 pill(text_size.x + padding.x * 2.0f, text_size.y + padding.y * 2.0f);
  // As high as the line, so the CPU core's pill after it stays level.
  const ImVec2 position = ImGui::GetCursorScreenPos();
  const float line_height = std::max(ImGui::GetFrameHeight(), pill.y);
  if (ImGui::InvisibleButton("##new_version", ImVec2(pill.x, line_height),
                             ImGuiButtonFlags_EnableNav))
  {
    SDL_OpenURL(DownloadPage());
    ImGui::SetClipboardText(DownloadPage());
    opened_at = ImGui::GetTime();
  }
  const bool hovered = ImGui::IsItemHovered();
  const ImVec2 top_left(position.x, position.y + (line_height - pill.y) * 0.5f);
  const ImVec2 bottom_right(top_left.x + pill.x, top_left.y + pill.y);
  ImVec4 background = LAUNCHER_ACCENT;
  background.w = hovered ? 0.30f : 0.18f;
  ImDrawList* draw_list = ImGui::GetWindowDrawList();
  draw_list->AddRectFilled(top_left, bottom_right, ImGui::GetColorU32(background), pill.y * 0.5f);
  draw_list->AddRect(top_left, bottom_right, ImGui::GetColorU32(LAUNCHER_ACCENT), pill.y * 0.5f);
  draw_list->AddText(ImVec2(top_left.x + padding.x, top_left.y + padding.y),
                     ImGui::GetColorU32(LAUNCHER_ACCENT), text.c_str());
  if (hovered)
  {
    ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    ImGui::SetTooltip("%s", ImGui::GetTime() - opened_at < 2.5 ?
                                Tr("Opened in your browser and copied to the clipboard") :
                                Tr("Open the download page"));
  }
}

// The Credits page's VERSION panel: this build's version, what GitHub says
// about the newest one, the button that asks again, and whether to ask each
// time the launcher opens. Returns true when that last choice changes
// (config.ini's check_for_updates).
bool DrawVersionSection(moderngekko::frontend::UpdateCheck& updates, bool& check_on_open,
                        ImFont* bold)
{
  using State = moderngekko::frontend::UpdateCheck::State;
  const moderngekko::frontend::UpdateCheck::Status status = updates.Get();
  BeginSection("##credits_version", Tr("VERSION"));
  ImGui::PushFont(bold, 0.0f);
  ImGui::AlignTextToFramePadding();
  ImGui::TextUnformatted(Format(Tr("Version %s"), updates.CurrentVersion().c_str()).c_str());
  ImGui::PopFont();
  // The button at the right end of the same line.
  const char* label = Tr("Check for updates");
  const float button_width =
      ImGui::CalcTextSize(label).x + ImGui::GetStyle().FramePadding.x * 2.0f;
  ImGui::SameLine();
  const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
  ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), right - button_width));
  ImGui::BeginDisabled(status.state == State::Checking);
  if (ImGui::Button(label))
    updates.Start();
  ImGui::EndDisabled();
  ImGui::PushTextWrapPos(0.0f);
  switch (status.state)
  {
  case State::Idle:
    break;
  case State::Checking:
    ImGui::TextDisabled("%s", Tr("Looking on GitHub..."));
    break;
  case State::UpToDate:
    ImGui::TextColored(LAUNCHER_ACCENT, "%s", Tr("You have the latest version."));
    break;
  case State::Available:
    ImGui::TextColored(LAUNCHER_ACCENT, "%s",
                       Format(Tr("A new version is available: %s"), status.latest.c_str()).c_str());
    DrawWebLink(Tr("Open the download page"), DownloadPage());
    break;
  case State::NoReleases:
    ImGui::TextDisabled("%s", Tr("No version has been published on GitHub yet."));
    break;
  case State::Failed:
    ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s",
                       Tr("Couldn't check. Check your internet connection."));
    break;
  }
  ImGui::PopTextWrapPos();
  const bool toggled = arcade::Switch(Tr("Check for updates when the launcher opens"),
                                       &check_on_open);
  EndSection();
  return toggled;
}
#endif

// Resources/patch-notes.txt, read once when the launcher opens; the PLAY
// page shows the part in its language (see launcher_patch_notes.hpp). No
// file, no panel.
std::string ReadPatchNotes(const fs::path& path)
{
  std::ifstream file(path, std::ios::binary);
  if (!file)
    return {};
  // Notes for players, not a book: the first 64 KB are plenty.
  std::string text(64 * 1024, '\0');
  file.read(text.data(), static_cast<std::streamsize>(text.size()));
  text.resize(static_cast<std::size_t>(file.gcount()));
  return text;
}

// Whether `text` has a file name such as patches.ini: a '.' with a letter or
// digit right after it. Dear ImGui may cut a line after that '.'.
bool HasDottedName(std::string_view text)
{
  for (std::size_t i = 0; i + 1 < text.size(); ++i)
    if (text[i] == '.' && std::isalnum(static_cast<unsigned char>(text[i + 1])))
      return true;
  return false;
}

// Text at the cursor, wrapped to the room left: one with Japanese, or with a
// file name, by BreakLines (launcher_line_break.hpp), as Dear ImGui would cut
// it anywhere, even inside a name ("patches." on one line, "ini" on the
// next); the rest by Dear ImGui. The patch notes' lines, and the choices'
// descriptions in Settings.
void WrappedText(std::string_view text)
{
  if (!moderngekko::frontend::HasJapanese(text) && !HasDottedName(text))
  {
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
    return;
  }
  ImFont* const font = ImGui::GetFont();
  const float size = ImGui::GetFontSize();
  const std::string lines = moderngekko::frontend::BreakLines(
      text, ImGui::GetContentRegionAvail().x, [&](std::string_view piece) {
        return font->CalcTextSizeA(size, FLT_MAX, 0.0f, piece.data(), piece.data() + piece.size())
            .x;
      });
  ImGui::PushTextWrapPos(-1.0f);
  ImGui::TextUnformatted(lines.c_str());
  ImGui::PopTextWrapPos();
}

// A choice's description in a Settings list: dimmed and wrapped.
void DimWrappedText(std::string_view text)
{
  ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
  ImGui::PushTextWrapPos(0.0f);
  WrappedText(text);
  ImGui::PopTextWrapPos();
  ImGui::PopStyleColor();
}

// The PLAY page's PATCH NOTES panel, at the given size: its heading stays put
// and the notes scroll under it when they don't fit.
// pad_scroll scrolls the notes (a gamepad's right stick).
void DrawPatchNotes(const std::vector<moderngekko::frontend::PatchNoteLine>& notes, ImFont* bold,
                    ImVec2 size, float pad_scroll)
{
  using Kind = moderngekko::frontend::PatchNoteLine::Kind;
  ImGui::BeginChild("##patch_notes", size, ImGuiChildFlags_Borders,
                    ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
  ImGui::TextDisabled("%s", Tr("PATCH NOTES"));
  ImGui::BeginChild("##patch_notes_text");
  if (pad_scroll != 0.0f)
    ImGui::SetScrollY(ImGui::GetScrollY() + pad_scroll);
  ImGui::PushTextWrapPos(0.0f);
  for (const moderngekko::frontend::PatchNoteLine& line : notes)
  {
    switch (line.kind)
    {
    case Kind::Heading:
      ImGui::PushFont(bold, 0.0f);
      ImGui::PushStyleColor(ImGuiCol_Text, LAUNCHER_ACCENT);
      ImGui::TextUnformatted(line.text.c_str());
      ImGui::PopStyleColor();
      ImGui::PopFont();
      break;
    case Kind::Point:
      // A hanging indent: the wrapped lines start under the text, not the dot.
      ImGui::Bullet();
      ImGui::SameLine();
      WrappedText(line.text);
      break;
    case Kind::Paragraph:
      WrappedText(line.text);
      break;
    case Kind::Gap:
      ImGui::Spacing();
      break;
    }
  }
  ImGui::PopTextWrapPos();
  ImGui::EndChild();
  ImGui::EndChild();
}

// The size the launcher's pages are laid out for, before the display's scale.
// The window is this shape and can't be resized: it opens a third bigger
// (LAUNCHER_ZOOM, 1280x720 at 100%), everything in it scaled alike, or as
// big as fits the screen when that is less (never under this size).
constexpr int LAUNCHER_WIDTH = 960;
constexpr int LAUNCHER_HEIGHT = 540;
constexpr float LAUNCHER_ZOOM = 4.0f / 3.0f;

// How much bigger than LAUNCHER_WIDTH x LAUNCHER_HEIGHT the window opens on
// a display with this content scale and usable area (the screen without its
// panels), leaving room for the window's title bar and borders.
float LauncherZoom(float display_scale, const SDL_Rect& usable)
{
  if (usable.w <= 0 || usable.h <= 0 || display_scale <= 0.0f)
    return 1.0f;
  const float fits_width = (usable.w - 16.0f) / (LAUNCHER_WIDTH * display_scale);
  const float fits_height = (usable.h - 48.0f) / (LAUNCHER_HEIGHT * display_scale);
  return std::clamp(std::min(fits_width, fits_height), 1.0f, LAUNCHER_ZOOM);
}

std::string_view TrimView(std::string_view text)
{
  const std::size_t first = text.find_first_not_of(" \t\r\n");
  if (first == std::string_view::npos)
    return {};
  const std::size_t last = text.find_last_not_of(" \t\r\n");
  return text.substr(first, last - first + 1);
}

// Inside a container (Distrobox, Toolbx, Docker) udev's hotplug events don't
// reach SDL, so a controller plugged in after start goes unnoticed. SDL then
// has to watch /dev/input itself; it does so on its own in Flatpak and Snap,
// but it doesn't recognise these containers.
bool RunningInContainer()
{
#if defined(__linux__)
  std::error_code ec;
  return fs::exists("/run/.containerenv", ec) || fs::exists("/.dockerenv", ec) ||
         std::getenv("CONTAINER_ID") != nullptr;
#else
  return false;
#endif
}

// Points the first slot of an existing controller profile at another pad and
// keeps every binding. The same pad can show up under another name depending
// on how it's connected (one may be a "PS3 Controller" over USB and an "Xbox
// One S Controller" over Bluetooth); SDL gives both the same button layout,
// so the mapping still applies. The previous file is kept as <profile>.bak.
bool RetargetControllerProfile(const fs::path& profile, std::string_view device,
                               std::string* error)
{
  if (device.empty() || device.find_first_of("\r\n") != std::string_view::npos)
  {
    *error = "invalid controller device";
    return false;
  }
  std::vector<std::string> lines;
  {
    std::ifstream input(profile);
    if (!input)
    {
      *error = "can't read " + PathText(profile);
      return false;
    }
    for (std::string line; std::getline(input, line);)
      lines.push_back(std::move(line));
  }
  const std::string device_line = "Device = " + std::string(device);
  std::optional<std::size_t> section_line;
  bool replaced = false;
  for (std::size_t i = 0; i < lines.size() && !replaced; ++i)
  {
    const std::string_view trimmed = TrimView(lines[i]);
    if (trimmed.starts_with('['))
    {
      if (section_line)
        break;  // the slot ended without a Device line
      if (trimmed == CONTROLLER_PROFILE_SECTION)
        section_line = i;
      continue;
    }
    const std::size_t separator = trimmed.find('=');
    if (section_line && separator != std::string_view::npos &&
        TrimView(trimmed.substr(0, separator)) == "Device")
    {
      lines[i] = device_line;
      replaced = true;
    }
  }
  if (!section_line)
  {
    *error = PathText(profile.filename()) + " has no " + std::string(CONTROLLER_PROFILE_SECTION) +
             " section";
    return false;
  }
  if (!replaced)
    lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(*section_line + 1), device_line);

  std::error_code ec;
  fs::path backup = profile;
  backup += ".bak";
  fs::copy_file(profile, backup, fs::copy_options::overwrite_existing, ec);
  if (ec)
  {
    *error = "can't back up " + PathText(profile) + ": " + ec.message();
    return false;
  }
  fs::path temporary = profile;
  temporary += ".tmp";
  {
    std::ofstream output(temporary, std::ios::trunc);
    for (const std::string& line : lines)
      output << line << '\n';
    if (!output)
    {
      *error = "can't write " + PathText(temporary);
      return false;
    }
  }
  fs::rename(temporary, profile, ec);
  if (ec)
  {
    *error = "can't replace " + PathText(profile) + ": " + ec.message();
    return false;
  }
  return true;
}

// ---- Controller tester (Controls page) -------------------------------------
// Reads the first slot of the controller profile ([GCPad1] or [Wiimote1]) and
// lights up, on drawings of the controller and of the keyboard, the inputs
// the player presses. It only reads: neither the profile nor the pad
// settings are changed here.

// Names that Dolphin's SDL backend gives to SDL3 gamepad buttons, in
// SDL_GamepadButton order (InputCommon/ControllerInterface/SDL/SDLGamepad.h).
constexpr std::array<std::string_view, 21> DOLPHIN_SDL_BUTTON_NAMES = {
    "Button S", "Button E",   "Button W",   "Button N", "Back",     "Guide",    "Start",
    "Thumb L",  "Thumb R",    "Shoulder L", "Shoulder R", "Pad N",  "Pad S",    "Pad W",
    "Pad E",    "Misc 1",     "Paddle 1",   "Paddle 2", "Paddle 3", "Paddle 4", "Touchpad"};

// One physical input: a gamepad button, one direction of a gamepad axis, or a
// keyboard key.
struct InputSource
{
  int button = -1;    // SDL_GamepadButton
  int axis = -1;      // SDL_GamepadAxis
  int direction = 1;  // +1 or -1: the side of the axis that presses
  int key = -1;       // SDL_Scancode

  bool IsKey() const { return key >= 0; }
};

std::optional<InputSource> ParseDolphinPadInput(std::string_view name)
{
  for (std::size_t i = 0; i < DOLPHIN_SDL_BUTTON_NAMES.size(); ++i)
  {
    if (name == DOLPHIN_SDL_BUTTON_NAMES[i])
      return InputSource{.button = static_cast<int>(i)};
  }
  // Dolphin also matches the face buttons by their XInput position names.
  constexpr std::array<std::pair<std::string_view, SDL_GamepadButton>, 4> face_aliases = {{
      {"Button A", SDL_GAMEPAD_BUTTON_SOUTH},
      {"Button B", SDL_GAMEPAD_BUTTON_EAST},
      {"Button X", SDL_GAMEPAD_BUTTON_WEST},
      {"Button Y", SDL_GAMEPAD_BUTTON_NORTH},
  }};
  for (const auto& [alias, button] : face_aliases)
  {
    if (name == alias)
      return InputSource{.button = static_cast<int>(button)};
  }
  if (name == "Trigger L")
    return InputSource{.axis = SDL_GAMEPAD_AXIS_LEFT_TRIGGER};
  if (name == "Trigger R")
    return InputSource{.axis = SDL_GAMEPAD_AXIS_RIGHT_TRIGGER};
  constexpr std::array<std::string_view, 4> stick_axes = {"Left X", "Left Y", "Right X",
                                                          "Right Y"};
  for (std::size_t i = 0; i < stick_axes.size(); ++i)
  {
    if (name.size() != stick_axes[i].size() + 1 || !name.starts_with(stick_axes[i]))
      continue;
    const char sign = name.back();
    if (sign != '+' && sign != '-')
      continue;
    int direction = sign == '+' ? 1 : -1;
    // Dolphin names the vertical axes the XInput way: "Y+" is up, which SDL
    // reports as a negative value.
    if (i % 2 == 1)
      direction = -direction;
    return InputSource{.axis = static_cast<int>(i), .direction = direction};
  }
  return std::nullopt;
}

// Keyboard keys as Dolphin's backends name them: X11's (Linux), DirectInput's
// (Windows) and macOS'. Letters and digits are their own names. The
// Controls page writes the names of this system's backend; the tester reads
// any of them.
struct DolphinKeyName
{
  SDL_Scancode key;
  std::string_view x11;
  std::string_view windows;
  std::string_view mac;
};
constexpr std::array<DolphinKeyName, 32> DOLPHIN_KEY_NAMES = {{
    {SDL_SCANCODE_RETURN, "Return", "RETURN", "Return"},
    {SDL_SCANCODE_ESCAPE, "Escape", "ESCAPE", "Escape"},
    {SDL_SCANCODE_BACKSPACE, "BackSpace", "BACK", "Backspace"},
    {SDL_SCANCODE_TAB, "Tab", "TAB", "Tab"},
    {SDL_SCANCODE_SPACE, "space", "SPACE", "Space"},
    {SDL_SCANCODE_LSHIFT, "Shift_L", "LSHIFT", "Left Shift"},
    {SDL_SCANCODE_RSHIFT, "Shift_R", "RSHIFT", "Right Shift"},
    {SDL_SCANCODE_LCTRL, "Control_L", "LCONTROL", "Left Control"},
    {SDL_SCANCODE_RCTRL, "Control_R", "RCONTROL", "Right Control"},
    {SDL_SCANCODE_LALT, "Alt_L", "LMENU", "Left Option"},
    {SDL_SCANCODE_UP, "Up", "UP", "Up Arrow"},
    {SDL_SCANCODE_DOWN, "Down", "DOWN", "Down Arrow"},
    {SDL_SCANCODE_LEFT, "Left", "LEFT", "Left Arrow"},
    {SDL_SCANCODE_RIGHT, "Right", "RIGHT", "Right Arrow"},
    {SDL_SCANCODE_HOME, "Home", "HOME", "Home"},
    {SDL_SCANCODE_END, "End", "END", "End"},
    {SDL_SCANCODE_PAGEUP, "Prior", "PRIOR", "Page Up"},
    {SDL_SCANCODE_PAGEDOWN, "Next", "NEXT", "Page Down"},
    {SDL_SCANCODE_INSERT, "Insert", "INSERT", ""},
    {SDL_SCANCODE_DELETE, "Delete", "DELETE", "Forward Delete"},
    {SDL_SCANCODE_F1, "F1", "F1", "F1"},
    {SDL_SCANCODE_F2, "F2", "F2", "F2"},
    {SDL_SCANCODE_F3, "F3", "F3", "F3"},
    {SDL_SCANCODE_F4, "F4", "F4", "F4"},
    {SDL_SCANCODE_F5, "F5", "F5", "F5"},
    {SDL_SCANCODE_F6, "F6", "F6", "F6"},
    {SDL_SCANCODE_F7, "F7", "F7", "F7"},
    {SDL_SCANCODE_F8, "F8", "F8", "F8"},
    {SDL_SCANCODE_F9, "F9", "F9", "F9"},
    {SDL_SCANCODE_F10, "F10", "F10", "F10"},
    {SDL_SCANCODE_F11, "F11", "F11", "F11"},
    {SDL_SCANCODE_F12, "F12", "F12", "F12"},
}};

std::optional<SDL_Scancode> ParseDolphinKey(std::string_view name)
{
  if (name.size() == 1)
  {
    const char c = static_cast<char>(std::toupper(static_cast<unsigned char>(name[0])));
    if (c >= 'A' && c <= 'Z')
      return static_cast<SDL_Scancode>(SDL_SCANCODE_A + (c - 'A'));
    if (c >= '1' && c <= '9')
      return static_cast<SDL_Scancode>(SDL_SCANCODE_1 + (c - '1'));
    if (c == '0')
      return SDL_SCANCODE_0;
  }
  for (const DolphinKeyName& key : DOLPHIN_KEY_NAMES)
  {
    if (name == key.x11 || name == key.windows || (!key.mac.empty() && name == key.mac))
      return key.key;
  }
  return std::nullopt;
}

// The name this system's Dolphin keyboard backend gives a key, for the
// profile; empty for a key the Controls page doesn't write (Escape, which
// cancels, and punctuation or the keypad, whose names depend on the
// keyboard's layout). On Linux a letter or digit is the one the layout puts
// on that key, as X11 names it.
std::string DolphinKeyTerm(SDL_Scancode key)
{
  char letter = 0;
#if defined(_WIN32) || defined(__APPLE__)
  if (key >= SDL_SCANCODE_A && key <= SDL_SCANCODE_Z)
    letter = static_cast<char>('A' + (key - SDL_SCANCODE_A));
  else if (key >= SDL_SCANCODE_1 && key <= SDL_SCANCODE_9)
    letter = static_cast<char>('1' + (key - SDL_SCANCODE_1));
  else if (key == SDL_SCANCODE_0)
    letter = '0';
#else
  if ((key >= SDL_SCANCODE_A && key <= SDL_SCANCODE_Z) ||
      (key >= SDL_SCANCODE_1 && key <= SDL_SCANCODE_0))
  {
    const SDL_Keycode code = SDL_GetKeyFromScancode(key, SDL_KMOD_NONE, false);
    if (code >= 'a' && code <= 'z')
      letter = static_cast<char>(code - 'a' + 'A');
    else if (code >= '0' && code <= '9')
      letter = static_cast<char>(code);
  }
#endif
  if (letter != 0)
    return std::string(1, letter);
  for (const DolphinKeyName& name : DOLPHIN_KEY_NAMES)
  {
    if (name.key != key || key == SDL_SCANCODE_ESCAPE)
      continue;
#if defined(_WIN32)
    return std::string(name.windows);
#elif defined(__APPLE__)
    return std::string(name.mac);
#else
    return std::string(name.x11);
#endif
  }
  return {};
}

// The tester understands the bindings the launcher writes: input names joined
// by "|", such as "`Pad N` | `Left Y+`". A name may carry its device, as in
// "`XInput2/0/Virtual core pointer:A`"; names without one belong to the
// profile's Device. Anything else (Dolphin's "&", "!", functions...) is
// reported as custom and not tested.
struct ProfileBinding
{
  std::vector<InputSource> sources;
  bool custom = false;
};

void ParseBindingExpression(std::string_view expression, bool device_is_pad,
                            ProfileBinding& binding)
{
  std::string term;
  bool quoted = false;
  const auto finish_term = [&]
  {
    std::string_view name = TrimView(term);
    bool pad = device_is_pad;
    if (const std::size_t colon = name.rfind(':'); colon != std::string_view::npos)
    {
      pad = TrimView(name.substr(0, colon)).starts_with("SDL/");
      name = TrimView(name.substr(colon + 1));
    }
    // Inputs that are neither pad buttons, pad axes nor known keys (motors,
    // IR, motion sensors) are skipped.
    if (pad)
    {
      if (const std::optional<InputSource> source = ParseDolphinPadInput(name))
        binding.sources.push_back(*source);
    }
    else if (const std::optional<SDL_Scancode> key = ParseDolphinKey(name))
    {
      binding.sources.push_back(InputSource{.key = *key});
    }
    term.clear();
  };
  for (const char c : expression)
  {
    if (c == '`')
    {
      quoted = !quoted;
      continue;
    }
    if (quoted || std::isalnum(static_cast<unsigned char>(c)) || c == ' ' || c == '\t')
    {
      term += c;
      continue;
    }
    if (c == '|')
    {
      finish_term();
      continue;
    }
    binding.custom = true;
    return;
  }
  if (quoted)
  {
    binding.custom = true;
    return;
  }
  finish_term();
}

// One row of the Controls page's list: a button of the emulated controller,
// which CHANGE moves to another of the gamepad's buttons or another key. The
// stick's directions are rows of the keyboard's sub-page only (an arrow for
// their name): on a gamepad the stick is the stick.
struct RemapRow
{
  const char* label;
  std::size_t input;  // ProfileInput
  int arrow = 0;  // 1 up, 2 down, 3 left, 4 right (DrawArrowGlyph): a direction's row
  int group = 0;  // 0 the buttons, 1 the stick, 2 the C-stick, 3 the D-pad
};

#ifdef MODERNGEKKO_GAMECUBE_CONTROLLERS
// The GameCube controller inputs the tester shows, with the profile keys
// behind each one.
enum ProfileInput : std::size_t
{
  INPUT_A,
  INPUT_B,
  INPUT_X,
  INPUT_Y,
  INPUT_Z,
  INPUT_L,
  INPUT_R,
  INPUT_START,
  INPUT_C,  // the drawing's extra button, kept for mods; not a GameCube input
  INPUT_SELECT,  // the drawing's − and triangle buttons, kept for mods the
  INPUT_MENU,    // same way: the game itself has no Select or menu button
  INPUT_STICK_UP,
  INPUT_STICK_DOWN,
  INPUT_STICK_LEFT,
  INPUT_STICK_RIGHT,
  INPUT_DPAD_UP,
  INPUT_DPAD_DOWN,
  INPUT_DPAD_LEFT,
  INPUT_DPAD_RIGHT,
  INPUT_CSTICK_UP,
  INPUT_CSTICK_DOWN,
  INPUT_CSTICK_LEFT,
  INPUT_CSTICK_RIGHT,
  INPUT_COUNT,
};

constexpr std::array<std::array<std::string_view, 3>, INPUT_COUNT> PROFILE_INPUT_KEYS = {{
    {"Buttons/A"},
    {"Buttons/B"},
    {"Buttons/X"},
    {"Buttons/Y"},
    {"Buttons/Z"},
    {"Triggers/L", "Triggers/L-Analog"},
    {"Triggers/R", "Triggers/R-Analog"},
    {"Buttons/Start"},
    {"Extra/C"},
    {"Extra/Select"},
    {"Extra/Menu"},
    {"Main Stick/Up"},
    {"Main Stick/Down"},
    {"Main Stick/Left"},
    {"Main Stick/Right"},
    {"D-Pad/Up"},
    {"D-Pad/Down"},
    {"D-Pad/Left"},
    {"D-Pad/Right"},
    {"C-Stick/Up"},
    {"C-Stick/Down"},
    {"C-Stick/Left"},
    {"C-Stick/Right"},
}};

// What a keyboard key shows on the keyboard drawing: the button's name, or
// an arrow (1 up, 2 down, 3 left, 4 right) for the stick, the D-pad and the
// C-stick (yellow, like the GameCube's).
constexpr std::array<const char*, INPUT_COUNT> INPUT_KEY_LABELS = {
    "A", "B", "X", "Y", "Z", "L", "R", "START", "C", "SELECT", "MENU",
    "",  "",  "",  "",  "",  "",  "",  "",  "",  "",  "",  ""};
constexpr std::array<int, INPUT_COUNT> INPUT_KEY_ARROWS = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                                           1, 2, 3, 4, 1, 2, 3, 4, 1, 2, 3, 4};
constexpr bool IsCStickInput(std::size_t input)
{
  return input >= INPUT_CSTICK_UP && input <= INPUT_CSTICK_RIGHT;
}

// Every input of the GameCube controller, on both sub-pages: the buttons,
// then the stick, the C-stick and the D-pad, each by its four directions.
constexpr std::array<RemapRow, 20> REMAP_ROWS = {{
    {"A", INPUT_A},
    {"B", INPUT_B},
    {"X", INPUT_X},
    {"Y", INPUT_Y},
    {"Z", INPUT_Z},
    {"L", INPUT_L},
    {"R", INPUT_R},
    {"START", INPUT_START},
    {"", INPUT_STICK_UP, 1, 1},
    {"", INPUT_STICK_DOWN, 2, 1},
    {"", INPUT_STICK_LEFT, 3, 1},
    {"", INPUT_STICK_RIGHT, 4, 1},
    {"", INPUT_CSTICK_UP, 1, 2},
    {"", INPUT_CSTICK_DOWN, 2, 2},
    {"", INPUT_CSTICK_LEFT, 3, 2},
    {"", INPUT_CSTICK_RIGHT, 4, 2},
    {"", INPUT_DPAD_UP, 1, 3},
    {"", INPUT_DPAD_DOWN, 2, 3},
    {"", INPUT_DPAD_LEFT, 3, 3},
    {"", INPUT_DPAD_RIGHT, 4, 3},
}};
#else
// The Wii Remote inputs the tester shows, with the profile keys behind each one.
enum ProfileInput : std::size_t
{
  INPUT_A,
  INPUT_B,
  INPUT_1,
  INPUT_2,
  INPUT_MINUS,
  INPUT_PLUS,
  INPUT_HOME,
  INPUT_UP,
  INPUT_DOWN,
  INPUT_LEFT,
  INPUT_RIGHT,
  INPUT_SHAKE,
  INPUT_COUNT,
};

constexpr std::array<std::array<std::string_view, 3>, INPUT_COUNT> PROFILE_INPUT_KEYS = {{
    {"Buttons/A"},
    {"Buttons/B"},
    {"Buttons/1"},
    {"Buttons/2"},
    {"Buttons/-"},
    {"Buttons/+"},
    {"Buttons/Home"},
    {"D-Pad/Up"},
    {"D-Pad/Down"},
    {"D-Pad/Left"},
    {"D-Pad/Right"},
    {"Shake/X", "Shake/Y", "Shake/Z"},
}};

constexpr std::array<const char*, INPUT_COUNT> INPUT_KEY_LABELS = {
    "A", "B", "1", "2", "\xE2\x88\x92", "+", "HOME", "", "", "", "", "SHAKE"};
constexpr std::array<int, INPUT_COUNT> INPUT_KEY_ARROWS = {0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 0};
constexpr bool IsCStickInput(std::size_t) { return false; }

constexpr std::array<RemapRow, 7> REMAP_ROWS = {{
    {"A", INPUT_A},
    {"B", INPUT_B},
    {"1", INPUT_1},
    {"2", INPUT_2},
    {"\xE2\x88\x92", INPUT_MINUS},
    {"+", INPUT_PLUS},
    {"HOME", INPUT_HOME},
}};
#endif

// The GameCube's C-stick is yellow: its rows and keys are drawn in it.
constexpr ImU32 C_STICK_YELLOW = IM_COL32(246, 196, 32, 255);

// The Controls page's drawings (Resources/controls,
// MODERNGEKKO_LAUNCHER_CONTROLS_ART): a gamepad with Xbox's layout
// (pad-xbox.png), one with PlayStation's (pad-playstation.png) and a keyboard
// (keyboard.png). The positions below belong to those drawings, in the units
// of their SVG: 1000 x 660 for the gamepads, 1864 x 658 for the keyboard (a
// PNG may be any size of the same shape).
constexpr ImVec2 PAD_ART_SIZE(1000.0f, 660.0f);
constexpr ImVec2 KEYBOARD_ART_SIZE(1864.0f, 658.0f);

// Where a gamepad button or trigger is on a gamepad drawing: a circle round
// `min` (radius > 0), or the box from min to max.
struct PadArtSpot
{
  int button;  // SDL_GamepadButton, or -1
  int axis;    // SDL_GamepadAxis (a trigger), or -1
  ImVec2 min;
  ImVec2 max;
  float radius;
};

// Where a key is on the keyboard drawing.
struct KeyboardArtKey
{
  SDL_Scancode key;
  ImVec2 min;
  ImVec2 max;
};

constexpr std::array<PadArtSpot, 17> XBOX_SPOTS = {{
    {SDL_GAMEPAD_BUTTON_SOUTH, -1, {702.0f, 324.0f}, {0.0f, 0.0f}, 33.0f},
    {SDL_GAMEPAD_BUTTON_EAST, -1, {762.0f, 262.0f}, {0.0f, 0.0f}, 33.0f},
    {SDL_GAMEPAD_BUTTON_WEST, -1, {642.0f, 262.0f}, {0.0f, 0.0f}, 33.0f},
    {SDL_GAMEPAD_BUTTON_NORTH, -1, {702.0f, 200.0f}, {0.0f, 0.0f}, 33.0f},
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, -1, {160.0f, 96.0f}, {390.0f, 154.0f}, 0.0f},
    {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, -1, {610.0f, 96.0f}, {840.0f, 154.0f}, 0.0f},
    {-1, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, {196.0f, 58.0f}, {346.0f, 96.0f}, 0.0f},
    {-1, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, {654.0f, 58.0f}, {804.0f, 96.0f}, 0.0f},
    {SDL_GAMEPAD_BUTTON_BACK, -1, {424.0f, 246.0f}, {476.0f, 278.0f}, 0.0f},
    {SDL_GAMEPAD_BUTTON_START, -1, {524.0f, 246.0f}, {576.0f, 278.0f}, 0.0f},
    {SDL_GAMEPAD_BUTTON_GUIDE, -1, {500.0f, 186.0f}, {0.0f, 0.0f}, 30.0f},
    {SDL_GAMEPAD_BUTTON_LEFT_STICK, -1, {298.0f, 262.0f}, {0.0f, 0.0f}, 50.0f},
    {SDL_GAMEPAD_BUTTON_RIGHT_STICK, -1, {606.0f, 384.0f}, {0.0f, 0.0f}, 50.0f},
    {SDL_GAMEPAD_BUTTON_DPAD_UP, -1, {372.0f, 320.0f}, {412.0f, 360.0f}, 0.0f},
    {SDL_GAMEPAD_BUTTON_DPAD_DOWN, -1, {372.0f, 408.0f}, {412.0f, 448.0f}, 0.0f},
    {SDL_GAMEPAD_BUTTON_DPAD_LEFT, -1, {328.0f, 364.0f}, {368.0f, 404.0f}, 0.0f},
    {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, -1, {416.0f, 364.0f}, {456.0f, 404.0f}, 0.0f},
}};
constexpr std::array<PadArtSpot, 17> PLAYSTATION_SPOTS = {{
    {SDL_GAMEPAD_BUTTON_SOUTH, -1, {702.0f, 324.0f}, {0.0f, 0.0f}, 33.0f},
    {SDL_GAMEPAD_BUTTON_EAST, -1, {762.0f, 262.0f}, {0.0f, 0.0f}, 33.0f},
    {SDL_GAMEPAD_BUTTON_WEST, -1, {642.0f, 262.0f}, {0.0f, 0.0f}, 33.0f},
    {SDL_GAMEPAD_BUTTON_NORTH, -1, {702.0f, 200.0f}, {0.0f, 0.0f}, 33.0f},
    {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, -1, {160.0f, 96.0f}, {390.0f, 154.0f}, 0.0f},
    {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, -1, {610.0f, 96.0f}, {840.0f, 154.0f}, 0.0f},
    {-1, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, {196.0f, 58.0f}, {346.0f, 96.0f}, 0.0f},
    {-1, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, {654.0f, 58.0f}, {804.0f, 96.0f}, 0.0f},
    {SDL_GAMEPAD_BUTTON_BACK, -1, {412.0f, 220.0f}, {464.0f, 252.0f}, 0.0f},
    {SDL_GAMEPAD_BUTTON_START, -1, {536.0f, 220.0f}, {588.0f, 252.0f}, 0.0f},
    {SDL_GAMEPAD_BUTTON_GUIDE, -1, {500.0f, 352.0f}, {0.0f, 0.0f}, 22.0f},
    {SDL_GAMEPAD_BUTTON_LEFT_STICK, -1, {392.0f, 392.0f}, {0.0f, 0.0f}, 50.0f},
    {SDL_GAMEPAD_BUTTON_RIGHT_STICK, -1, {608.0f, 392.0f}, {0.0f, 0.0f}, 50.0f},
    {SDL_GAMEPAD_BUTTON_DPAD_UP, -1, {278.0f, 198.0f}, {318.0f, 238.0f}, 0.0f},
    {SDL_GAMEPAD_BUTTON_DPAD_DOWN, -1, {278.0f, 286.0f}, {318.0f, 326.0f}, 0.0f},
    {SDL_GAMEPAD_BUTTON_DPAD_LEFT, -1, {234.0f, 242.0f}, {274.0f, 282.0f}, 0.0f},
    {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, -1, {322.0f, 242.0f}, {362.0f, 282.0f}, 0.0f},
}};
constexpr std::array<KeyboardArtKey, 65> KEYBOARD_ART_KEYS = {{
    {SDL_SCANCODE_ESCAPE, {40.0f, 40.0f}, {128.0f, 120.0f}},
    {SDL_SCANCODE_GRAVE, {40.0f, 138.0f}, {128.0f, 218.0f}},
    {SDL_SCANCODE_1, {138.0f, 138.0f}, {226.0f, 218.0f}},
    {SDL_SCANCODE_2, {236.0f, 138.0f}, {324.0f, 218.0f}},
    {SDL_SCANCODE_3, {334.0f, 138.0f}, {422.0f, 218.0f}},
    {SDL_SCANCODE_4, {432.0f, 138.0f}, {520.0f, 218.0f}},
    {SDL_SCANCODE_5, {530.0f, 138.0f}, {618.0f, 218.0f}},
    {SDL_SCANCODE_6, {628.0f, 138.0f}, {716.0f, 218.0f}},
    {SDL_SCANCODE_7, {726.0f, 138.0f}, {814.0f, 218.0f}},
    {SDL_SCANCODE_8, {824.0f, 138.0f}, {912.0f, 218.0f}},
    {SDL_SCANCODE_9, {922.0f, 138.0f}, {1010.0f, 218.0f}},
    {SDL_SCANCODE_0, {1020.0f, 138.0f}, {1108.0f, 218.0f}},
    {SDL_SCANCODE_MINUS, {1118.0f, 138.0f}, {1206.0f, 218.0f}},
    {SDL_SCANCODE_EQUALS, {1216.0f, 138.0f}, {1304.0f, 218.0f}},
    {SDL_SCANCODE_BACKSPACE, {1314.0f, 138.0f}, {1500.0f, 218.0f}},
    {SDL_SCANCODE_TAB, {40.0f, 236.0f}, {177.0f, 316.0f}},
    {SDL_SCANCODE_Q, {187.0f, 236.0f}, {275.0f, 316.0f}},
    {SDL_SCANCODE_W, {285.0f, 236.0f}, {373.0f, 316.0f}},
    {SDL_SCANCODE_E, {383.0f, 236.0f}, {471.0f, 316.0f}},
    {SDL_SCANCODE_R, {481.0f, 236.0f}, {569.0f, 316.0f}},
    {SDL_SCANCODE_T, {579.0f, 236.0f}, {667.0f, 316.0f}},
    {SDL_SCANCODE_Y, {677.0f, 236.0f}, {765.0f, 316.0f}},
    {SDL_SCANCODE_U, {775.0f, 236.0f}, {863.0f, 316.0f}},
    {SDL_SCANCODE_I, {873.0f, 236.0f}, {961.0f, 316.0f}},
    {SDL_SCANCODE_O, {971.0f, 236.0f}, {1059.0f, 316.0f}},
    {SDL_SCANCODE_P, {1069.0f, 236.0f}, {1157.0f, 316.0f}},
    {SDL_SCANCODE_LEFTBRACKET, {1167.0f, 236.0f}, {1255.0f, 316.0f}},
    {SDL_SCANCODE_RIGHTBRACKET, {1265.0f, 236.0f}, {1353.0f, 316.0f}},
    {SDL_SCANCODE_BACKSLASH, {1363.0f, 236.0f}, {1500.0f, 316.0f}},
    {SDL_SCANCODE_CAPSLOCK, {40.0f, 334.0f}, {201.5f, 414.0f}},
    {SDL_SCANCODE_A, {211.5f, 334.0f}, {299.5f, 414.0f}},
    {SDL_SCANCODE_S, {309.5f, 334.0f}, {397.5f, 414.0f}},
    {SDL_SCANCODE_D, {407.5f, 334.0f}, {495.5f, 414.0f}},
    {SDL_SCANCODE_F, {505.5f, 334.0f}, {593.5f, 414.0f}},
    {SDL_SCANCODE_G, {603.5f, 334.0f}, {691.5f, 414.0f}},
    {SDL_SCANCODE_H, {701.5f, 334.0f}, {789.5f, 414.0f}},
    {SDL_SCANCODE_J, {799.5f, 334.0f}, {887.5f, 414.0f}},
    {SDL_SCANCODE_K, {897.5f, 334.0f}, {985.5f, 414.0f}},
    {SDL_SCANCODE_L, {995.5f, 334.0f}, {1083.5f, 414.0f}},
    {SDL_SCANCODE_SEMICOLON, {1093.5f, 334.0f}, {1181.5f, 414.0f}},
    {SDL_SCANCODE_APOSTROPHE, {1191.5f, 334.0f}, {1279.5f, 414.0f}},
    {SDL_SCANCODE_RETURN, {1289.5f, 334.0f}, {1500.0f, 414.0f}},
    {SDL_SCANCODE_LSHIFT, {40.0f, 432.0f}, {250.5f, 512.0f}},
    {SDL_SCANCODE_Z, {260.5f, 432.0f}, {348.5f, 512.0f}},
    {SDL_SCANCODE_X, {358.5f, 432.0f}, {446.5f, 512.0f}},
    {SDL_SCANCODE_C, {456.5f, 432.0f}, {544.5f, 512.0f}},
    {SDL_SCANCODE_V, {554.5f, 432.0f}, {642.5f, 512.0f}},
    {SDL_SCANCODE_B, {652.5f, 432.0f}, {740.5f, 512.0f}},
    {SDL_SCANCODE_N, {750.5f, 432.0f}, {838.5f, 512.0f}},
    {SDL_SCANCODE_M, {848.5f, 432.0f}, {936.5f, 512.0f}},
    {SDL_SCANCODE_COMMA, {946.5f, 432.0f}, {1034.5f, 512.0f}},
    {SDL_SCANCODE_PERIOD, {1044.5f, 432.0f}, {1132.5f, 512.0f}},
    {SDL_SCANCODE_SLASH, {1142.5f, 432.0f}, {1230.5f, 512.0f}},
    {SDL_SCANCODE_RSHIFT, {1240.5f, 432.0f}, {1500.0f, 512.0f}},
    {SDL_SCANCODE_LCTRL, {40.0f, 530.0f}, {152.5f, 610.0f}},
    {SDL_SCANCODE_LGUI, {162.5f, 530.0f}, {275.0f, 610.0f}},
    {SDL_SCANCODE_LALT, {285.0f, 530.0f}, {397.5f, 610.0f}},
    {SDL_SCANCODE_SPACE, {407.5f, 530.0f}, {1010.0f, 610.0f}},
    {SDL_SCANCODE_RALT, {1020.0f, 530.0f}, {1132.5f, 610.0f}},
    {SDL_SCANCODE_APPLICATION, {1265.0f, 530.0f}, {1377.5f, 610.0f}},
    {SDL_SCANCODE_RCTRL, {1387.5f, 530.0f}, {1500.0f, 610.0f}},
    {SDL_SCANCODE_UP, {1628.0f, 432.0f}, {1716.0f, 512.0f}},
    {SDL_SCANCODE_LEFT, {1530.0f, 530.0f}, {1618.0f, 610.0f}},
    {SDL_SCANCODE_DOWN, {1628.0f, 530.0f}, {1716.0f, 610.0f}},
    {SDL_SCANCODE_RIGHT, {1726.0f, 530.0f}, {1814.0f, 610.0f}},
}};

struct ControllerTester
{
  bool loaded = false;  // the profile was read since the Controls page opened
  std::string device;   // the profile's Device: the pad Dolphin will use
  std::array<ProfileBinding, INPUT_COUNT> bindings;
  bool has_pad_sources = false;
  bool has_key_sources = false;
  bool show_keyboard = false;  // which drawing the page shows
  SDL_JoystickID open_id = 0;
  SDL_Gamepad* gamepad = nullptr;
};

void LoadTesterProfile(ControllerTester& tester, const fs::path& profile)
{
  tester.device.clear();
  tester.bindings = {};
  std::unordered_map<std::string, std::string> values;
  std::ifstream input(profile);
  std::string line;
  bool in_first_slot = false;
  while (std::getline(input, line))
  {
    const std::string_view trimmed = TrimView(line);
    if (trimmed.starts_with('['))
    {
      in_first_slot = trimmed == CONTROLLER_PROFILE_SECTION;
      continue;
    }
    const std::size_t separator = trimmed.find('=');
    if (!in_first_slot || separator == std::string_view::npos)
      continue;
    values[std::string(TrimView(trimmed.substr(0, separator)))] =
        std::string(TrimView(trimmed.substr(separator + 1)));
  }
  if (const auto device = values.find("Device"); device != values.end())
    tester.device = device->second;
  // Names without a device belong to the profile's Device: a gamepad unless
  // the profile points at a keyboard.
  const bool device_is_pad = tester.device.empty() || tester.device.starts_with("SDL/");
  for (std::size_t input_index = 0; input_index < INPUT_COUNT; ++input_index)
  {
    for (const std::string_view key : PROFILE_INPUT_KEYS[input_index])
    {
      if (key.empty())
        continue;
      if (const auto found = values.find(std::string(key)); found != values.end())
        ParseBindingExpression(found->second, device_is_pad, tester.bindings[input_index]);
    }
  }
  tester.has_pad_sources = false;
  tester.has_key_sources = false;
  for (const ProfileBinding& binding : tester.bindings)
  {
    for (const InputSource& source : binding.sources)
    {
      tester.has_pad_sources = tester.has_pad_sources || !source.IsKey();
      tester.has_key_sources = tester.has_key_sources || source.IsKey();
    }
  }
  tester.loaded = true;
}

bool IsSourceDown(SDL_Gamepad* gamepad, const InputSource& source)
{
  if (source.IsKey())
  {
    int key_count = 0;
    const bool* keys = SDL_GetKeyboardState(&key_count);
    return keys && source.key < key_count && keys[source.key];
  }
  if (!gamepad)
    return false;
  if (source.button >= 0)
    return SDL_GetGamepadButton(gamepad, static_cast<SDL_GamepadButton>(source.button));
  const float value =
      static_cast<float>(SDL_GetGamepadAxis(gamepad, static_cast<SDL_GamepadAxis>(source.axis))) /
      32767.0f;
  return value * static_cast<float>(source.direction) > 0.5f;
}

bool IsInputDown(const ControllerTester& tester, std::size_t input)
{
  return std::ranges::any_of(tester.bindings[input].sources, [&](const InputSource& source)
                             { return IsSourceDown(tester.gamepad, source); });
}

// Reads the profile when the Controls page opens, keeps the profile's pad open
// only while the page is shown, and turns to the drawing of the controller or
// of the keyboard, whichever was pressed last.
void UpdateControllerTester(ControllerTester& tester, bool page_visible, const fs::path& profile,
                            const std::vector<ControllerOption>& controllers)
{
  bool just_loaded = false;
  if (!page_visible)
  {
    tester.loaded = false;
  }
  else if (!tester.loaded)
  {
    LoadTesterProfile(tester, profile);
    just_loaded = true;
  }
  SDL_JoystickID wanted = 0;
  if (page_visible)
  {
    if (const int index = FindController(controllers, tester.device); index >= 0)
      wanted = controllers[static_cast<std::size_t>(index)].joystick_id;
  }
  if (wanted != tester.open_id)
  {
    if (tester.gamepad)
      SDL_CloseGamepad(tester.gamepad);
    tester.gamepad = wanted != 0 ? SDL_OpenGamepad(wanted) : nullptr;
    tester.open_id = wanted;
  }
  if (!page_visible)
    return;
  if (just_loaded)
    tester.show_keyboard = !tester.gamepad && tester.has_key_sources;
  bool pad_down = false;
  bool key_down = false;
  for (const ProfileBinding& binding : tester.bindings)
  {
    for (const InputSource& source : binding.sources)
    {
      if (IsSourceDown(tester.gamepad, source))
        (source.IsKey() ? key_down : pad_down) = true;
    }
  }
  if (pad_down != key_down)
    tester.show_keyboard = key_down;
  if (!tester.has_key_sources)
    tester.show_keyboard = false;
  else if (!tester.has_pad_sources)
    tester.show_keyboard = true;
}

// A short, readable name for an input. The face buttons use the label SDL
// knows for this pad (A, Cross...), or their position when it knows none.
std::string SourceName(SDL_Gamepad* gamepad, const InputSource& source)
{
  if (source.IsKey())
    return SDL_GetScancodeName(static_cast<SDL_Scancode>(source.key));
  if (source.button < 0)
  {
    if (source.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER)
      return Tr("L trigger");
    if (source.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)
      return Tr("R trigger");
    // Left stick (axes 0 and 1) or right stick (2 and 3), then the direction.
    constexpr std::array<std::array<const char*, 4>, 2> directions = {{
        {MODERNGEKKO_UI_TEXT("Left stick left"), MODERNGEKKO_UI_TEXT("Left stick right"),
         MODERNGEKKO_UI_TEXT("Left stick up"), MODERNGEKKO_UI_TEXT("Left stick down")},
        {MODERNGEKKO_UI_TEXT("Right stick left"), MODERNGEKKO_UI_TEXT("Right stick right"),
         MODERNGEKKO_UI_TEXT("Right stick up"), MODERNGEKKO_UI_TEXT("Right stick down")},
    }};
    const bool horizontal = source.axis % 2 == 0;
    const std::size_t direction =
        (horizontal ? 0 : 2) + (source.direction > 0 ? 1 : 0);
    return Tr(directions[source.axis < 2 ? 0 : 1][direction]);
  }
  const auto button = static_cast<SDL_GamepadButton>(source.button);
  if (source.button <= SDL_GAMEPAD_BUTTON_NORTH)
  {
    switch (gamepad ? SDL_GetGamepadButtonLabel(gamepad, button) :
                      SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN)
    {
    case SDL_GAMEPAD_BUTTON_LABEL_A:
      return "A";
    case SDL_GAMEPAD_BUTTON_LABEL_B:
      return "B";
    case SDL_GAMEPAD_BUTTON_LABEL_X:
      return "X";
    case SDL_GAMEPAD_BUTTON_LABEL_Y:
      return "Y";
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS:
      return Tr("Cross");
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE:
      return Tr("Circle");
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE:
      return Tr("Square");
    case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE:
      return Tr("Triangle");
    default:
      break;
    }
    constexpr std::array<const char*, 4> positions = {
        MODERNGEKKO_UI_TEXT("South button"), MODERNGEKKO_UI_TEXT("East button"),
        MODERNGEKKO_UI_TEXT("West button"), MODERNGEKKO_UI_TEXT("North button")};
    return Tr(positions[static_cast<std::size_t>(source.button)]);
  }
  switch (button)
  {
  case SDL_GAMEPAD_BUTTON_BACK:
    return Tr("Back");
  case SDL_GAMEPAD_BUTTON_GUIDE:
    return "Home";
  case SDL_GAMEPAD_BUTTON_START:
    return "Start";
  case SDL_GAMEPAD_BUTTON_LEFT_STICK:
    return Tr("L stick press");
  case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
    return Tr("R stick press");
  case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
    return Tr("L shoulder");
  case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
    return Tr("R shoulder");
  case SDL_GAMEPAD_BUTTON_DPAD_UP:
    return Tr("D-pad up");
  case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
    return Tr("D-pad down");
  case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
    return Tr("D-pad left");
  case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
    return Tr("D-pad right");
  default:
    return std::string(DOLPHIN_SDL_BUTTON_NAMES[static_cast<std::size_t>(source.button)]);
  }
}

ImU32 HighlightFill()
{
  return ImGui::GetColorU32(
      ImVec4(LAUNCHER_ACCENT.x, LAUNCHER_ACCENT.y, LAUNCHER_ACCENT.z, 0.45f));
}

// A small filled triangle pointing up (1), down (2), left (3) or right (4).
void DrawArrowGlyph(ImDrawList* draw_list, ImVec2 center, float half, int direction, ImU32 color)
{
  const float x = center.x;
  const float y = center.y;
  switch (direction)
  {
  case 1:
    draw_list->AddTriangleFilled({x, y - half}, {x + half, y + half * 0.7f},
                                 {x - half, y + half * 0.7f}, color);
    break;
  case 2:
    draw_list->AddTriangleFilled({x - half, y - half * 0.7f}, {x + half, y - half * 0.7f},
                                 {x, y + half}, color);
    break;
  case 3:
    draw_list->AddTriangleFilled({x - half, y}, {x + half * 0.7f, y - half},
                                 {x + half * 0.7f, y + half}, color);
    break;
  case 4:
    draw_list->AddTriangleFilled({x - half * 0.7f, y - half}, {x + half, y},
                                 {x - half * 0.7f, y + half}, color);
    break;
  default:
    break;
  }
}

// ---- Controls page: changing the buttons -----------------------------------
// CHANGE on a row waits for the next button or trigger of the gamepad (or the
// next key, on the Keyboard sub-page) and writes it to the profile in place
// of the row's (launcher_controls.hpp). The drawings light up what is held.

// A gamepad input as the profile names it (Dolphin's SDL backend): the face
// buttons by their XInput names, as the generated profile writes them.
std::string DolphinPadTerm(const InputSource& source)
{
  constexpr std::array<std::string_view, 4> face = {"Button A", "Button B", "Button X",
                                                    "Button Y"};
  if (source.button >= 0 && static_cast<std::size_t>(source.button) < face.size())
    return std::string(face[static_cast<std::size_t>(source.button)]);
  if (source.button >= 0 &&
      static_cast<std::size_t>(source.button) < DOLPHIN_SDL_BUTTON_NAMES.size())
    return std::string(DOLPHIN_SDL_BUTTON_NAMES[static_cast<std::size_t>(source.button)]);
  if (source.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER)
    return "Trigger L";
  if (source.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)
    return "Trigger R";
  // A stick's direction: "Left X+", "Right Y-"... Dolphin's "Y+" is up,
  // which SDL reports as a negative value (ParseDolphinPadInput).
  if (source.axis >= SDL_GAMEPAD_AXIS_LEFTX && source.axis <= SDL_GAMEPAD_AXIS_RIGHTY)
  {
    constexpr std::array<std::string_view, 4> axes = {"Left X", "Left Y", "Right X", "Right Y"};
    const bool vertical = source.axis % 2 == 1;
    const bool plus = vertical ? source.direction < 0 : source.direction > 0;
    return std::string(axes[static_cast<std::size_t>(source.axis)]) + (plus ? '+' : '-');
  }
  return {};
}

// The wait after CHANGE. What is held as it starts must be let go and
// pressed again to count, so the button or key that chose CHANGE isn't taken.
struct InputCapture
{
  bool active = false;
  bool keyboard = false;  // a key, instead of a gamepad button
  std::size_t row = 0;    // in REMAP_ROWS
  double started = 0.0;
  std::array<bool, SDL_GAMEPAD_BUTTON_COUNT> buttons{};
  std::array<bool, 2> triggers{};
  std::array<bool, 8> sticks{};  // the two sticks' axes (SDL's order), each way: - then +
  std::vector<bool> keys;
  std::string refused;  // a key pressed that has no name in the profile
};
constexpr double CAPTURE_SECONDS = 8.0;
constexpr Sint16 TRIGGER_PRESSED = 16384;
// A stick counts as pushed one way past this (a bit more than half), so
// that its rest, or a worn stick, isn't taken.
constexpr Sint16 STICK_PUSHED = 20000;

// Whether the stick axis `axis` (SDL_GAMEPAD_AXIS_LEFTX to RIGHTY) is pushed
// the `direction` way (+1 or -1).
bool StickPushed(SDL_Gamepad* gamepad, int axis, int direction)
{
  if (!gamepad)
    return false;
  const int value = SDL_GetGamepadAxis(gamepad, static_cast<SDL_GamepadAxis>(axis));
  return direction > 0 ? value > STICK_PUSHED : value < -STICK_PUSHED;
}

void ReadCaptureInputs(InputCapture& capture, SDL_Gamepad* gamepad)
{
  for (std::size_t b = 0; b < capture.buttons.size(); ++b)
    capture.buttons[b] =
        gamepad && SDL_GetGamepadButton(gamepad, static_cast<SDL_GamepadButton>(b));
  capture.triggers[0] =
      gamepad && SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > TRIGGER_PRESSED;
  capture.triggers[1] =
      gamepad && SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > TRIGGER_PRESSED;
  for (int axis = SDL_GAMEPAD_AXIS_LEFTX; axis <= SDL_GAMEPAD_AXIS_RIGHTY; ++axis)
  {
    capture.sticks[static_cast<std::size_t>(axis) * 2] = StickPushed(gamepad, axis, -1);
    capture.sticks[static_cast<std::size_t>(axis) * 2 + 1] = StickPushed(gamepad, axis, 1);
  }
  int count = 0;
  const bool* keys = SDL_GetKeyboardState(&count);
  capture.keys.assign(keys ? keys : nullptr, keys ? keys + count : nullptr);
}

void StartCapture(InputCapture& capture, std::size_t row, bool keyboard, SDL_Gamepad* gamepad,
                  double now)
{
  capture.active = true;
  capture.keyboard = keyboard;
  capture.row = row;
  capture.started = now;
  capture.refused.clear();
  ReadCaptureInputs(capture, gamepad);
}

enum class CaptureEvent
{
  Waiting,
  Cancelled,
  Pressed,
};

// One frame of the wait: Escape, or the time running out, cancels it (and,
// while it waits for a key, the gamepad's B); the first gamepad button,
// trigger or stick direction (or key) pressed ends it, as the profile's
// `input` and the tester's `source`.
CaptureEvent PollCapture(InputCapture& capture, SDL_Gamepad* gamepad,
                         std::string_view keyboard_device, double now,
                         moderngekko::frontend::controls::BindingTerm* input,
                         InputSource* source)
{
  int count = 0;
  const bool* keys = SDL_GetKeyboardState(&count);
  const auto key_pressed = [&](int key) {
    const bool was = static_cast<std::size_t>(key) < capture.keys.size() &&
                     capture.keys[static_cast<std::size_t>(key)];
    return keys && key < count && keys[key] && !was;
  };
  const bool pad_back = capture.keyboard && gamepad &&
                        SDL_GetGamepadButton(gamepad, SDL_GAMEPAD_BUTTON_EAST) &&
                        !capture.buttons[SDL_GAMEPAD_BUTTON_EAST];
  CaptureEvent event = CaptureEvent::Waiting;
  if (key_pressed(SDL_SCANCODE_ESCAPE) || pad_back || now - capture.started > CAPTURE_SECONDS)
  {
    event = CaptureEvent::Cancelled;
  }
  else if (capture.keyboard)
  {
    for (int key = SDL_SCANCODE_A; key < count && event == CaptureEvent::Waiting; ++key)
    {
      if (!key_pressed(key))
        continue;
      const std::string name = DolphinKeyTerm(static_cast<SDL_Scancode>(key));
      if (name.empty())
      {
        capture.refused = SDL_GetScancodeName(static_cast<SDL_Scancode>(key));
        continue;
      }
      *input = {std::string(keyboard_device), name};
      *source = InputSource{.key = key};
      event = CaptureEvent::Pressed;
    }
  }
  else if (gamepad)
  {
    for (std::size_t b = 0; b < capture.buttons.size() && event == CaptureEvent::Waiting; ++b)
    {
      if (!SDL_GetGamepadButton(gamepad, static_cast<SDL_GamepadButton>(b)) ||
          capture.buttons[b])
        continue;
      *source = InputSource{.button = static_cast<int>(b)};
      *input = {"", DolphinPadTerm(*source)};
      event = input->name.empty() ? CaptureEvent::Waiting : CaptureEvent::Pressed;
    }
    constexpr std::array<SDL_GamepadAxis, 2> triggers = {SDL_GAMEPAD_AXIS_LEFT_TRIGGER,
                                                         SDL_GAMEPAD_AXIS_RIGHT_TRIGGER};
    for (std::size_t t = 0; t < triggers.size() && event == CaptureEvent::Waiting; ++t)
    {
      if (SDL_GetGamepadAxis(gamepad, triggers[t]) <= TRIGGER_PRESSED || capture.triggers[t])
        continue;
      *source = InputSource{.axis = triggers[t]};
      *input = {"", DolphinPadTerm(*source)};
      event = CaptureEvent::Pressed;
    }
    for (int axis = SDL_GAMEPAD_AXIS_LEFTX;
         axis <= SDL_GAMEPAD_AXIS_RIGHTY && event == CaptureEvent::Waiting; ++axis)
    {
      for (const int direction : {-1, 1})
      {
        const std::size_t slot = static_cast<std::size_t>(axis) * 2 + (direction > 0 ? 1 : 0);
        if (event != CaptureEvent::Waiting || capture.sticks[slot] ||
            !StickPushed(gamepad, axis, direction))
          continue;
        *source = InputSource{.axis = axis, .direction = direction};
        *input = {"", DolphinPadTerm(*source)};
        event = CaptureEvent::Pressed;
      }
    }
  }
  ReadCaptureInputs(capture, gamepad);
  if (event != CaptureEvent::Waiting)
    capture.active = false;
  return event;
}

// The gamepad drawing for a pad: PlayStation's layout for theirs, Xbox's for
// the others.
bool UsesPlayStationArt(SDL_Gamepad* gamepad)
{
  return gamepad && PadStyleOf(SDL_GetGamepadType(gamepad)) == PadStyle::PlayStation;
}

bool IsSpotDown(SDL_Gamepad* gamepad, const PadArtSpot& spot)
{
  if (!gamepad)
    return false;
  if (spot.axis >= 0)
    return SDL_GetGamepadAxis(gamepad, static_cast<SDL_GamepadAxis>(spot.axis)) >
           TRIGGER_PRESSED;
  if (SDL_GetGamepadButton(gamepad, static_cast<SDL_GamepadButton>(spot.button)))
    return true;
  // A stick lights up while it is pushed too.
  const auto pushed = [&](SDL_GamepadAxis x_axis, SDL_GamepadAxis y_axis) {
    const float x = static_cast<float>(SDL_GetGamepadAxis(gamepad, x_axis)) / 32767.0f;
    const float y = static_cast<float>(SDL_GetGamepadAxis(gamepad, y_axis)) / 32767.0f;
    return x * x + y * y > 0.25f;
  };
  if (spot.button == SDL_GAMEPAD_BUTTON_LEFT_STICK)
    return pushed(SDL_GAMEPAD_AXIS_LEFTX, SDL_GAMEPAD_AXIS_LEFTY);
  if (spot.button == SDL_GAMEPAD_BUTTON_RIGHT_STICK)
    return pushed(SDL_GAMEPAD_AXIS_RIGHTX, SDL_GAMEPAD_AXIS_RIGHTY);
  return false;
}

bool SpotIsSource(const PadArtSpot& spot, const InputSource& source)
{
  if (source.IsKey())
    return false;
  if (source.button >= 0)
    return source.button == spot.button;
  if (spot.axis >= 0)
    return source.axis == spot.axis;
  if (source.axis == SDL_GAMEPAD_AXIS_LEFTX || source.axis == SDL_GAMEPAD_AXIS_LEFTY)
    return spot.button == SDL_GAMEPAD_BUTTON_LEFT_STICK;
  if (source.axis == SDL_GAMEPAD_AXIS_RIGHTX || source.axis == SDL_GAMEPAD_AXIS_RIGHTY)
    return spot.button == SDL_GAMEPAD_BUTTON_RIGHT_STICK;
  return false;
}

// A spot of a drawing: lit while held, outlined when it is the row's.
void DrawArtMark(ImDrawList* list, ImVec2 min, ImVec2 max, float radius, bool down, bool marked,
                 float scale)
{
  (void)marked;  // marked or held: the same mark, lighter when only marked
  const ImU32 edge = ImGui::GetColorU32(LAUNCHER_ACCENT);
  const ImU32 fill =
      down ? HighlightFill()
           : ImGui::GetColorU32(
                 ImVec4(LAUNCHER_ACCENT.x, LAUNCHER_ACCENT.y, LAUNCHER_ACCENT.z, 0.16f));
  const float thickness = (down ? 3.0f : 2.0f) * scale;
  if (radius > 0.0f)
  {
    list->AddCircleFilled(min, radius, fill);
    list->AddCircle(min, radius + thickness * 0.5f, edge, 0, thickness);
  }
  else
  {
    const float rounding = std::min(max.y - min.y, max.x - min.x) * 0.3f;
    list->AddRectFilled(min, max, fill, rounding);
    list->AddRect(min, max, edge, rounding, 0, thickness);
  }
}

// Where a stick of a gamepad drawing is pushed now, in the drawing's units
// (its cap moves up to 18 of them, as far as the real stick goes).
ImVec2 StickOffset(SDL_Gamepad* gamepad, int button)
{
  if (!gamepad || (button != SDL_GAMEPAD_BUTTON_LEFT_STICK &&
                   button != SDL_GAMEPAD_BUTTON_RIGHT_STICK))
    return ImVec2(0.0f, 0.0f);
  const bool left = button == SDL_GAMEPAD_BUTTON_LEFT_STICK;
  float x = static_cast<float>(
                SDL_GetGamepadAxis(gamepad, left ? SDL_GAMEPAD_AXIS_LEFTX : SDL_GAMEPAD_AXIS_RIGHTX)) /
            32767.0f;
  float y = static_cast<float>(
                SDL_GetGamepadAxis(gamepad, left ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_RIGHTY)) /
            32767.0f;
  const float length = std::sqrt(x * x + y * y);
  if (length < 0.12f)
    return ImVec2(0.0f, 0.0f);  // resting: a worn stick never sits at 0
  if (length > 1.0f)
  {
    x /= length;
    y /= length;
  }
  return ImVec2(x * 18.0f, y * 18.0f);
}

// A stick's cap drawn again, `offset` from its place, over the well it sits
// in: the drawing's own colours (art59's make_art.py), its light from the
// upper left.
void DrawMovedStick(ImDrawList* list, ImVec2 centre, ImVec2 offset, float zoom, bool playstation)
{
  const ImVec4 well = playstation ? ImVec4(0.067f, 0.078f, 0.090f, 1.0f)
                                  : ImVec4(0.588f, 0.631f, 0.655f, 1.0f);
  const ImVec4 part = playstation ? ImVec4(0.063f, 0.075f, 0.086f, 1.0f)
                                  : ImVec4(0.557f, 0.604f, 0.627f, 1.0f);
  const ImVec4 cap = playstation ? ImVec4(0.173f, 0.196f, 0.220f, 1.0f)
                                 : ImVec4(0.357f, 0.400f, 0.424f, 1.0f);
  list->AddCircleFilled(centre, 49.0f * zoom, ImGui::ColorConvertFloat4ToU32(well), 40);
  const ImVec2 at(centre.x + offset.x * zoom, centre.y + offset.y * zoom);
  constexpr int RINGS = 6;
  for (int k = 0; k < RINGS; ++k)
  {
    const float t = static_cast<float>(k) / static_cast<float>(RINGS - 1);
    const ImVec4 colour(part.x + (cap.x - part.x) * t, part.y + (cap.y - part.y) * t,
                        part.z + (cap.z - part.z) * t, 1.0f);
    list->AddCircleFilled(ImVec2(at.x - 5.0f * t * zoom, at.y - 4.0f * t * zoom),
                          47.0f * (1.0f - 0.55f * t) * zoom, ImGui::ColorConvertFloat4ToU32(colour),
                          40);
  }
  list->AddCircle(at, 47.0f * zoom, IM_COL32(0, 0, 0, 90), 40, 3.0f * zoom);
  list->AddCircle(at, 33.0f * zoom, IM_COL32(255, 255, 255, 20), 40, 6.0f * zoom);
}

// The gamepad drawing with its top left corner at `origin`, `width` wide: the
// sticks pushed where the real ones are, the buttons held now lit, the ones
// behind input `marked` (the row pointed at) outlined.
void DrawPadArt(const ControllerTester& tester, const LauncherImage& art, bool playstation,
                ImVec2 origin, float width, std::optional<std::size_t> marked, float scale)
{
  const float zoom = width / PAD_ART_SIZE.x;
  ImDrawList* list = ImGui::GetWindowDrawList();
  list->AddImage(
      ImTextureRef(static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(art.texture))),
      origin, ImVec2(origin.x + PAD_ART_SIZE.x * zoom, origin.y + PAD_ART_SIZE.y * zoom));
  const auto to_screen = [&](ImVec2 point) {
    return ImVec2(origin.x + point.x * zoom, origin.y + point.y * zoom);
  };
  for (const PadArtSpot& spot : playstation ? PLAYSTATION_SPOTS : XBOX_SPOTS)
  {
    const ImVec2 offset = StickOffset(tester.gamepad, spot.button);
    ImVec2 min = spot.min;
    ImVec2 max = spot.max;
    if (offset.x != 0.0f || offset.y != 0.0f)
    {
      DrawMovedStick(list, to_screen(spot.min), offset, zoom, playstation);
      min = ImVec2(min.x + offset.x, min.y + offset.y);
    }
    bool down = IsSpotDown(tester.gamepad, spot);
    bool is_marked = false;
    if (marked)
    {
      for (const InputSource& source : tester.bindings[*marked].sources)
        is_marked = is_marked || SpotIsSource(spot, source);
    }
    // A stick only pushed (not pressed in) is outlined, so its cap shows.
    if ((offset.x != 0.0f || offset.y != 0.0f) &&
        !SDL_GetGamepadButton(tester.gamepad, static_cast<SDL_GamepadButton>(spot.button)))
    {
      is_marked = is_marked || down;
      down = false;
    }
    if (down || is_marked)
      DrawArtMark(list, to_screen(min), to_screen(max), spot.radius * zoom, down, is_marked,
                  scale);
  }
}

// The keyboard drawing with its top left corner at `origin`, `width` wide:
// the keys held now lit, and on every key the profile uses, what it presses
// (outlined for input `marked`, the row pointed at).
void DrawKeyboardArt(const ControllerTester& tester, const LauncherImage& art, ImVec2 origin,
                     float width, std::optional<std::size_t> marked, ImFont* bold, float scale)
{
  const float zoom = width / KEYBOARD_ART_SIZE.x;
  ImDrawList* list = ImGui::GetWindowDrawList();
  list->AddImage(
      ImTextureRef(static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(art.texture))),
      origin,
      ImVec2(origin.x + KEYBOARD_ART_SIZE.x * zoom, origin.y + KEYBOARD_ART_SIZE.y * zoom));
  const auto to_screen = [&](ImVec2 point) {
    return ImVec2(origin.x + point.x * zoom, origin.y + point.y * zoom);
  };
  int key_count = 0;
  const bool* keys = SDL_GetKeyboardState(&key_count);
  for (const KeyboardArtKey& key : KEYBOARD_ART_KEYS)
  {
    if (keys && key.key < key_count && keys[key.key])
      DrawArtMark(list, to_screen(key.min), to_screen(key.max), 0.0f, true, false, scale);
  }
  const ImU32 accent = ImGui::GetColorU32(LAUNCHER_ACCENT);
  const ImU32 label_background = IM_COL32(8, 16, 10, 215);
  const float size = std::max(9.0f * scale, ImGui::GetFontSize() * 0.6f);
  std::vector<std::pair<int, std::size_t>> drawn;  // L and L-Analog share a key
  for (std::size_t input = 0; input < INPUT_COUNT; ++input)
  {
    for (const InputSource& source : tester.bindings[input].sources)
    {
      if (!source.IsKey() ||
          std::ranges::find(drawn, std::pair{source.key, input}) != drawn.end())
        continue;
      const auto spot = std::ranges::find(KEYBOARD_ART_KEYS,
                                          static_cast<SDL_Scancode>(source.key),
                                          &KeyboardArtKey::key);
      if (spot == KEYBOARD_ART_KEYS.end())
        continue;
      drawn.emplace_back(source.key, input);
      const ImVec2 min = to_screen(spot->min);
      const ImVec2 max = to_screen(spot->max);
      const bool is_marked = marked && *marked == input;
      const float rounding = 3.0f * scale;
      list->AddRect(min, max,
                    is_marked ? accent
                              : ImGui::GetColorU32(ImVec4(LAUNCHER_ACCENT.x, LAUNCHER_ACCENT.y,
                                                          LAUNCHER_ACCENT.z, 0.55f)),
                    rounding, 0, (is_marked ? 2.5f : 1.3f) * scale);
      const ImVec2 centre((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
      if (INPUT_KEY_ARROWS[input] != 0)
      {
        const float half = size * 0.5f;
        list->AddRectFilled(ImVec2(centre.x - half - 2.0f * scale, centre.y - half - 2.0f * scale),
                            ImVec2(centre.x + half + 2.0f * scale, centre.y + half + 2.0f * scale),
                            label_background, rounding);
        DrawArrowGlyph(list, centre, half * 0.7f, INPUT_KEY_ARROWS[input],
                       is_marked             ? accent
                       : IsCStickInput(input) ? C_STICK_YELLOW
                                              : IM_COL32_WHITE);
        continue;
      }
      const char* label = INPUT_KEY_LABELS[input];
      const ImVec2 text = bold->CalcTextSizeA(size, FLT_MAX, 0.0f, label);
      const ImVec2 padding(3.0f * scale, 1.0f * scale);
      list->AddRectFilled(
          ImVec2(centre.x - text.x * 0.5f - padding.x, centre.y - text.y * 0.5f - padding.y),
          ImVec2(centre.x + text.x * 0.5f + padding.x, centre.y + text.y * 0.5f + padding.y),
          label_background, rounding);
      list->AddText(bold, size,
                    ImVec2(std::floor(centre.x - text.x * 0.5f), std::floor(centre.y - text.y * 0.5f)),
                    is_marked ? accent : IM_COL32_WHITE, label);
    }
  }
}

// A small picture of an input, `height` tall with its top left corner at
// `at`: a key cap, a face button or shoulder as this pad shows it, or
// another button or trigger by its short name. Returns its width.
float DrawSourceCap(ImDrawList* list, ImFont* bold, ImVec2 at, float height, PadStyle style,
                    const InputSource& source)
{
  // Arrows: 1 up, 2 down, 3 left, 4 right (DrawArrowGlyph).
  const auto key_arrow = [](int key) {
    return key == SDL_SCANCODE_UP     ? 1
           : key == SDL_SCANCODE_DOWN ? 2
           : key == SDL_SCANCODE_LEFT ? 3
           : key == SDL_SCANCODE_RIGHT ? 4
                                       : 0;
  };
  const auto pad_arrow = [](int button) {
    return button == SDL_GAMEPAD_BUTTON_DPAD_UP     ? 1
           : button == SDL_GAMEPAD_BUTTON_DPAD_DOWN ? 2
           : button == SDL_GAMEPAD_BUTTON_DPAD_LEFT ? 3
           : button == SDL_GAMEPAD_BUTTON_DPAD_RIGHT ? 4
                                                     : 0;
  };
  const auto arrow_cap = [&](int arrow, bool key) {
    const float width = key ? DrawKeyCap(list, bold, at, height, " ")
                            : DrawPadLabel(list, bold, at, height, " ");
    DrawArrowGlyph(list, ImVec2(at.x + width * 0.5f, at.y + height * 0.5f), height * 0.22f,
                   arrow, IM_COL32_WHITE);
    return width;
  };
  if (source.IsKey())
  {
    if (const int arrow = key_arrow(source.key); arrow != 0)
      return arrow_cap(arrow, true);
    return DrawKeyCap(list, bold, at, height,
                      SDL_GetScancodeName(static_cast<SDL_Scancode>(source.key)));
  }
  if (source.button >= 0 && source.button <= SDL_GAMEPAD_BUTTON_NORTH)
    return DrawPadButton(list, bold, at, height, style, static_cast<PadButton>(source.button));
  if (source.button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)
    return DrawPadButton(list, bold, at, height, style, PadButton::LeftShoulder);
  if (source.button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)
    return DrawPadButton(list, bold, at, height, style, PadButton::RightShoulder);
  if (const int arrow = pad_arrow(source.button); arrow != 0)
    return arrow_cap(arrow, false);
  const bool playstation = style == PadStyle::PlayStation;
  const bool nintendo = style == PadStyle::Nintendo;
  std::string label;
  switch (source.button)
  {
  case SDL_GAMEPAD_BUTTON_START:
    label = playstation ? "OPTIONS" : nintendo ? "+" : "START";
    break;
  case SDL_GAMEPAD_BUTTON_BACK:
    label = playstation ? "SHARE" : nintendo ? "\xE2\x88\x92" : "BACK";
    break;
  case SDL_GAMEPAD_BUTTON_GUIDE:
    label = playstation ? "PS" : "HOME";
    break;
  case SDL_GAMEPAD_BUTTON_LEFT_STICK:
    label = playstation ? "L3" : "LS";
    break;
  case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
    label = playstation ? "R3" : "RS";
    break;
  case -1:
    if (source.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER)
      label = playstation ? "L2" : nintendo ? "ZL" : "LT";
    else if (source.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)
      label = playstation ? "R2" : nintendo ? "ZR" : "RT";
    else if (source.axis <= SDL_GAMEPAD_AXIS_LEFTY)
      label = "LS";
    else
      label = "RS";
    break;
  default:
    label = std::string(DOLPHIN_SDL_BUTTON_NAMES[static_cast<std::size_t>(source.button)]);
    break;
  }
  return DrawPadLabel(list, bold, at, height, label.c_str());
}

// The inputs of one kind (keys, or the gamepad's) behind an input of the
// emulated controller, each once.
std::vector<InputSource> SourcesOfKind(const ControllerTester& tester, std::size_t input,
                                       bool keys)
{
  std::vector<InputSource> sources;
  for (const InputSource& source : tester.bindings[input].sources)
  {
    if (source.IsKey() != keys)
      continue;
    const bool seen = std::ranges::any_of(sources, [&](const InputSource& other) {
      return other.button == source.button && other.axis == source.axis &&
             other.direction == source.direction && other.key == source.key;
    });
    if (!seen)
      sources.push_back(source);
  }
  return sources;
}

// The profile keys of the rows, as launcher_controls.hpp takes them.
std::vector<moderngekko::frontend::controls::ButtonKeys> RemapButtonKeys()
{
  std::vector<moderngekko::frontend::controls::ButtonKeys> buttons;
  for (const RemapRow& row : REMAP_ROWS)
  {
    moderngekko::frontend::controls::ButtonKeys keys;
    for (const std::string_view key : PROFILE_INPUT_KEYS[row.input])
    {
      if (!key.empty())
        keys.push_back(key);
    }
    buttons.push_back(std::move(keys));
  }
  return buttons;
}
} // namespace

int main(int argc, char** argv)
{
  // UTF-8 arguments on every system (text_paths.hpp): on Windows, main() gets
  // them in the system's code page.
  moderngekko::text::Utf8Arguments utf8_arguments(argc, argv);
  argc = utf8_arguments.Count();
  argv = utf8_arguments.Values();
  bool use_wayland = false;
  std::optional<fs::path> extract_only;
  for (int i = 1; i < argc; ++i)
  {
    if (std::string_view(argv[i]) == "-X11" || std::string_view(argv[i]) == "--x11")
      use_wayland = false;
    else if (std::string_view(argv[i]) == "--wayland")
      use_wayland = true;
    else if (std::string_view(argv[i]) == "--extract" && i + 1 < argc)
      extract_only = TextPath(argv[++i]);
  }

  // A renamed project's players keep their folder: the one of the earlier
  // name is moved to the new one the first time.
  const fs::path user_directory = [] {
    const moderngekko::frontend::SettledUserFolder settled =
        moderngekko::frontend::SettleUserFolder(
            DefaultUserDirectory(),
            moderngekko::frontend::SplitFolderNames(MODERNGEKKO_PREVIOUS_USER_DIRECTORY_NAMES));
    if (!settled.moved_from.empty())
      std::cout << "user folder: moved " << PathText(settled.moved_from) << " to "
                << PathText(settled.folder) << '\n';
    if (!settled.error.empty())
      std::cerr << "user folder: can't move " << PathText(settled.folder) << " to its new name ("
                << settled.error << "); using it where it is\n";
    return settled.folder;
  }();
  const fs::path release_directory = ExecutableDirectory(argv[0]);
  if (extract_only)
  {
    ExtractionState extraction;
    extraction.running = true;
    const bool success =
        ExtractDisc(*extract_only, user_directory, release_directory, &extraction);
    std::lock_guard lock(extraction.mutex);
    if (!success)
      std::cerr << "extraction failed: " << extraction.error << '\n';
    else
      std::cout << extraction.status << ": " << std::quoted(PathText(*extraction.finished_game)) << '\n';
    return success ? 0 : 1;
  }

  auto config = moderngekko::frontend::LoadConfig(user_directory, true);
  if (!config)
  {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,
                             "Invalid " MODERNGEKKO_FRONTEND_NAME " config.ini",
                             config.error.c_str(), nullptr);
    return 2;
  }

#if defined(__linux__)
  SDL_SetHint(SDL_HINT_VIDEO_DRIVER, use_wayland ? "wayland" : "x11");
#endif
  SDL_setenv_unsafe("SDL_GAMECONTROLLER_ALLOW_STEAM_VIRTUAL_GAMEPAD", "1", 0);
  // The game process inherits this too, so it also notices a reconnected pad.
  // A value already set in the environment wins (0 = don't overwrite).
  if (RunningInContainer())
    SDL_setenv_unsafe("SDL_JOYSTICK_DISABLE_UDEV", "1", 0);
  if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
    return 1;
  // Interface language: config.ini's choice, or the system's one on "auto".
  const std::string system_language = SystemLanguageCode();
  moderngekko::frontend::ActiveLanguage() =
      moderngekko::frontend::ResolveLanguage(config.language, system_language);

  // One size that can't be changed, so every page is laid out for it: the
  // design's (LAUNCHER_WIDTH x LAUNCHER_HEIGHT) at the display's scale, made
  // a third bigger when the screen has room. `scale` sizes everything drawn.
  const SDL_DisplayID display = SDL_GetPrimaryDisplay();
  const float display_scale = SDL_GetDisplayContentScale(display);
  SDL_Rect usable{};
  if (!SDL_GetDisplayUsableBounds(display, &usable))
    usable = {};
  const float scale = display_scale * LauncherZoom(display_scale, usable);
  SDL_Window* window = SDL_CreateWindow(
      MODERNGEKKO_LAUNCHER_TITLE, static_cast<int>(LAUNCHER_WIDTH * scale),
      static_cast<int>(LAUNCHER_HEIGHT * scale), SDL_WINDOW_HIGH_PIXEL_DENSITY);
  if (!window)
  {
    SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
    SDL_Quit();
    return 1;
  }
  SetWindowIcon(window, release_directory);
  SDL_Renderer* renderer = CreateLauncherRenderer(window);
  if (!renderer)
  {
    SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 1;
  }
  SDL_SetRenderVSync(renderer, 1);
  // The launcher's opening (launcher_splash.hpp): the window shows its colour
  // at once, and the rest from the launcher's first frame.
  const SplashArt splash_art = LoadSplashArt(renderer, release_directory);
  // With a title screen (Resources/title, launcher_title.hpp) it opens from
  // black instead.
  std::error_code title_error;
  if (std::filesystem::is_regular_file(
          release_directory / "Resources" / "title" / "layout.txt", title_error))
  {
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    SDL_RenderPresent(renderer);
  }
  else
  {
    ClearToSplash(renderer, splash_art);
  }
  LauncherSplash splash;
#if defined(MODERNGEKKO_PUBLISHER)
  const std::string splash_credit = Format(Tr("Developed by %s"), MODERNGEKKO_PUBLISHER);
#else
  const std::string splash_credit;
#endif

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO();
  // The keyboard and any gamepad move through the launcher: the arrows, the
  // D-pad or the left stick move, Enter or A chooses, and Escape or B goes back
  // to the bar of pages; LB and RB change the page (see the main loop).
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
  io.IniFilename = nullptr;
  ImGui::StyleColorsDark();
  ApplyLauncherTheme(ImGui::GetStyle());
  ImGui::GetStyle().ScaleAllSizes(scale);
  ImGui::GetStyle().FontScaleDpi = scale;
  // ImGui sizes a font by its full line height. 18 px gives Noto Sans and Segoe
  // UI a comfortable reading size while the Play page still fits the window.
  const LauncherFonts fonts = LoadInterfaceFont(release_directory, 18.0f);
  // The game selection screen's art and font (Resources/game-select), for a
  // build that plays more than one game; its pictures load the first time
  // PLAY opens it.
  const fs::path game_select_folder = release_directory / "Resources" / "game-select";
  ImFont* const game_select_font = moderngekko::frontend::PlaysSeveralGames() ?
                                       LoadGameSelectFont(game_select_folder) :
                                       nullptr;
  GameSelectScreen game_select;
  ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
  ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_AutoAll);
  ImGui_ImplSDLRenderer3_Init(renderer);
  // The PLAY page's banner is drawn at most half the window wide, the
  // EXPANSIONS picture 40% of it: bigger pictures are shrunk first.
  int window_pixels_wide = 0;
  if (!SDL_GetWindowSizeInPixels(window, &window_pixels_wide, nullptr))
    window_pixels_wide = 0;
  // The title screen and the scene behind the pages (Resources/title): with
  // it, the launcher opens on it instead of the splash, and the scene takes
  // the background's place. Its pictures are kept up to twice the window's
  // width, as the camera starts close.
  TitleScene title_scene;
  const bool has_title =
      title_scene.Load(renderer, release_directory, window_pixels_wide * 2.0f);
  // Without the title scene, the PLAY page shows the banner and the pages
  // have the sliding background (below); with it, neither is drawn, so
  // neither is loaded.
  const LauncherBanner banner =
      has_title ? LauncherBanner{} :
                  LoadLauncherBanner(renderer, release_directory, window_pixels_wide * 0.5f);
  // The same banner in layers, that move (Resources/banner): shown instead
  // when it is there.
  LayeredBanner layered_banner;
  if (!has_title)
    layered_banner.Load(renderer, release_directory / "Resources" / "banner",
                        window_pixels_wide * 0.5f);
  // The PLAY page's banner at the cursor, `width` wide: the one in layers, or
  // else the flat one. False with neither.
  const auto draw_banner = [&](float width) {
    if (layered_banner.Loaded())
      layered_banner.Draw(renderer, width, static_cast<double>(SDL_GetTicksNS()) / 1e9);
    else if (banner.texture)
      DrawLauncherBanner(banner, width);
    else
      return false;
    return true;
  };
  // The Controls page's drawings (Resources/controls): a gamepad with Xbox's
  // layout, one with PlayStation's, and a keyboard.
  const LauncherImage pad_art = LoadLauncherImage(renderer, release_directory,
                                                  "controls/pad-xbox.png", "controls art");
  const LauncherImage playstation_art = LoadLauncherImage(
      renderer, release_directory, "controls/pad-playstation.png", "controls art");
  const LauncherImage keyboard_art = LoadLauncherImage(renderer, release_directory,
                                                       "controls/keyboard.png", "controls art");
  // The Mods & expansions page's picture of what expansions could be.
  const LauncherImage mods_art =
      LoadLauncherImage(renderer, release_directory, "launcher-mods.png", "launcher mods art",
                        false, window_pixels_wide * 0.4f);
  // The background's floor slides (RenderBackground in launcher_ui.hpp).
  const LauncherImage background =
      has_title ? LauncherImage{} :
                  LoadLauncherImage(renderer, release_directory, "launcher-background.png",
                                    "launcher background", true);
  TitleIntro title_intro;
  // The title screen's corner: the version and the build's name
  // (MODERNGEKKO_BUILD_ID, the day and the commit), like "v0.3.0 · BUILD
  // 261128.5b2be4b".
  std::string title_build;
#ifdef MODERNGEKKO_TITLE_VERSION
  title_build = std::string("v") + MODERNGEKKO_TITLE_VERSION;
#endif
#ifdef MODERNGEKKO_BUILD_ID
  if (*MODERNGEKKO_BUILD_ID)
    title_build += (title_build.empty() ? std::string() : std::string("  \xC2\xB7  ")) +
                   "BUILD " + MODERNGEKKO_BUILD_ID;
#endif
  // A page's glass switches on like an old TV when it opens
  // (launcher_arcade.hpp).
  arcade::TvSwitchOn page_switch_on;
  // ...and switches off when the PLAY page (the scene alone) follows a page
  // on glass: where that glass last was.
  arcade::TvSwitchOff page_switch_off;
  ImVec2 last_card_min(0.0f, 0.0f);
  ImVec2 last_card_max(0.0f, 0.0f);
  bool last_page_on_glass = false;
  arcade::TvSwitchOn popup_switch_on;
  // ...and any window that opens over the pages (a popup, a selector's list)
  // switches off where it was as it closes: the last one seen open.
  arcade::TvSwitchOff popup_switch_off;
  ImVec2 last_popup_min(0.0f, 0.0f);
  ImVec2 last_popup_max(0.0f, 0.0f);
  ImGuiID last_popup_id = 0;
  bool last_popup_was_list = false;
  // A window of ours (What's new, Netplay) on glass: drawn under its
  // contents, and switching on like the pages.
  const auto draw_popup_glass = [&](double now) {
    const float scale_now = ImGui::GetStyle().FontScaleDpi;
    const ImVec2 min = ImGui::GetWindowPos();
    const ImVec2 max(min.x + ImGui::GetWindowWidth(), min.y + ImGui::GetWindowHeight());
    // Called first thing in the window, so it is under what the window draws.
    arcade::Glass(ImGui::GetWindowDrawList(), min, max, 20.0f * scale_now, scale_now, 0.62f);
    popup_switch_on.Draw(ImGui::GetForegroundDrawList(), min, max, 20.0f * scale_now, now,
                         scale_now);
  };
  // The PLAY page's PATCH NOTES (MODERNGEKKO_LAUNCHER_PATCH_NOTES), read in
  // the interface's language again when it changes.
  const std::string patch_notes_text =
      ReadPatchNotes(release_directory / "Resources" / "patch-notes.txt");
  std::vector<moderngekko::frontend::PatchNoteLine> patch_notes;
  std::string patch_notes_language;
  // Resources/launcher-music.ogg (or .mp3) loops while the launcher is open,
  // stops while the game runs and starts over after. Without the file there
  // is no music and no slider for it in Settings → Audio.
  moderngekko::frontend::MusicPlayer music(MODERNGEKKO_FRONTEND_NAME);
  const fs::path music_path =
      MusicFile(release_directory / "Resources", "launcher-music");
  // With a title screen the music waits for its press: it starts as the
  // scene shows (TitleIntro::Music).
  const bool has_music = music.Play(music_path, config.music_volume, has_title);
  // The music's name (Resources/title/music.txt), shown small in the top left
  // corner while it plays and in Credits, and the people Credits thanks
  // (thanks.txt).
  CreditsThanks credits_thanks;
  // NOW PLAYING (below): how much it shows (it fades with the pages) and
  // the frame that last drew it.
  float now_playing_shown = 0.0f;
  double now_playing_at = 0.0;
  {
    const fs::path title_folder = release_directory / "Resources" / "title";
    const auto music_lines = ReadCreditLines(title_folder / "music.txt");
    if (!music_lines.empty())
      credits_thanks.music = music_lines.front().details.empty()
                                 ? music_lines.front().name
                                 : music_lines.front().name + " - " + music_lines.front().Detail();
    credits_thanks.people = ReadCreditLines(title_folder / "thanks.txt");
  }
  bool music_held = has_title && has_music;
#if defined(MODERNGEKKO_FRONTEND_VERSION) && defined(MODERNGEKKO_UPDATE_REPOSITORY)
  // Check for updates (launcher_update.hpp): GitHub is asked when the
  // launcher opens, unless turned off on the Credits page, and with that
  // page's button.
  moderngekko::frontend::UpdateCheck update_check(MODERNGEKKO_UPDATE_REPOSITORY,
                                                  MODERNGEKKO_FRONTEND_VERSION);
  if (config.check_for_updates)
    update_check.Start();
#endif

  std::vector<fs::path> images = FindDiscImages();
  std::optional<fs::path> selected_image = images.empty() ? std::nullopt : std::optional(images[0]);
  // An extracted game as the launcher sees it: ready, or why not. The
  // bundled DOL patch is the main game's, so only that one gets it.
  const auto inspect_game = [&](const fs::path& root) {
    const auto& games = moderngekko::frontend::KnownGames();
    bool changed = false;
    std::string patch_error;
    const bool main_game = games.size() <= 1 || root.filename() == games.front().disc_id;
    moderngekko::GameInspectResult result =
        !main_game || ApplyBundledDolPatch(root, release_directory, &changed, &patch_error) ?
            InspectForLauncher(root) :
            moderngekko::GameInspectResult{{}, patch_error};
    if (result && !RequiredGameError(*result.metadata).empty())
      result = {{}, RequiredGameError(*result.metadata)};
    return result;
  };
  // Each game of the build (tools/launcher_games.hpp) and its extraction,
  // games/<disc ID>, or the last game played when it is that one. Looked at
  // as the launcher opens and again after an extraction.
  struct GameSlot
  {
    moderngekko::frontend::KnownGame game;
    fs::path root;
    moderngekko::GameInspectResult metadata;
  };
  std::vector<GameSlot> game_slots;
  // The game PLAY and Netplay start: the last one played, else the first
  // one ready. Without one ready, current_metadata says why.
  fs::path current_game = ReadDefaultGame(user_directory, release_directory);
  auto current_metadata = inspect_game(current_game);
  for (const moderngekko::frontend::KnownGame& game : moderngekko::frontend::KnownGames())
  {
    GameSlot slot{game, user_directory / "games" / game.disc_id, {}};
    if (current_metadata && current_metadata.metadata->disc_id == game.disc_id)
    {
      slot.root = current_game;
      slot.metadata = current_metadata;
    }
    else
    {
      slot.metadata = inspect_game(slot.root);
    }
    game_slots.push_back(std::move(slot));
  }
  // Shown in the order of their titles everywhere (PLAY's choice, Game Files,
  // Netplay): for SR-Source, Sonic Riders before Zero Gravity. The main game
  // (the first of MODERNGEKKO_GAMES, the one the DOL patch is for) stays the
  // main game.
  std::stable_sort(game_slots.begin(), game_slots.end(),
                   [](const GameSlot& a, const GameSlot& b) { return a.game.title < b.game.title; });
  if (!current_metadata)
  {
    for (const GameSlot& slot : game_slots)
    {
      if (slot.metadata)
      {
        current_game = slot.root;
        current_metadata = slot.metadata;
        break;
      }
    }
  }
  // PLAY or Netplay's game choice: this game is the one they start.
  const auto choose_game = [&](const GameSlot& slot) {
    current_game = slot.root;
    current_metadata = slot.metadata;
  };
  const auto slot_of = [&](std::string_view disc_id) -> const GameSlot* {
    for (const GameSlot& slot : game_slots)
    {
      if (slot.game.disc_id == disc_id)
        return &slot;
    }
    return nullptr;
  };
  // PLAY with more than one game: the selection screen, on the game PLAY
  // would start. False when the build has no art for it (or its art names
  // other games): PLAY asks with plain buttons then.
  const auto open_game_select = [&]() -> bool {
    if (!game_select.Load(renderer, game_select_folder,
                          ImGui::GetMainViewport()->Size.y *
                              ImGui::GetIO().DisplayFramebufferScale.y))
      return false;
    const GameSlot* left = slot_of(game_select.Layout().left_game);
    const GameSlot* right = slot_of(game_select.Layout().right_game);
    if (!left || !right)
      return false;
    const std::string current = current_metadata ? current_metadata.metadata->disc_id : "";
    const GameSelectSide start =
        current == left->game.disc_id && left->metadata     ? GameSelectSide::Left :
        current == right->game.disc_id && right->metadata   ? GameSelectSide::Right :
        left->metadata                                      ? GameSelectSide::Left :
                                                              GameSelectSide::Right;
    game_select.Open(static_cast<bool>(left->metadata), static_cast<bool>(right->metadata), start,
                     static_cast<double>(SDL_GetTicksNS()) / 1e9, left->root, right->root);
    return true;
  };
  const auto& resolutions = moderngekko::frontend::SupportedResolutions();
  const auto& graphics_backends =
      moderngekko::frontend::SupportedGraphicsBackends();
  std::string fps_counter = config.fps_counter;
  bool fullscreen = config.fullscreen;
  std::array<char, 31> netplay_nickname{};
  std::array<char, 256> netplay_address{};
  std::snprintf(netplay_nickname.data(), netplay_nickname.size(), "%s",
                config.netplay_nickname.c_str());
  std::snprintf(netplay_address.data(), netplay_address.size(), "%s",
                config.netplay_address.c_str());
  int netplay_port = config.netplay_port;
  // The host's address and invite code are hidden on screen until asked, for
  // players who stream.
  bool show_netplay_address = false;
  bool show_netplay_code = false;
  // Friends find the host by invite code (the default) or by its address.
  bool netplay_invite_mode = config.netplay_connection != "ip";
  std::array<char, 32> netplay_code{};
  std::string netplay_join_code;  // the code typed, as the runner takes it
  // "ip:port" pasted whole (as the lobby's Copy button gives it) goes to the
  // address and port fields.
  const auto split_netplay_address = [&]
  {
    if (const auto split = moderngekko::frontend::SplitHostAndPort(netplay_address.data()))
    {
      std::snprintf(netplay_address.data(), netplay_address.size(), "%s", split->host.c_str());
      netplay_port = split->port;
    }
  };
  bool automatic_buffer = config.netplay_buffer == "auto";
  int manual_buffer = automatic_buffer ? 5 : std::stoi(config.netplay_buffer);
  int resolution_index = 0;
  for (std::size_t i = 0; i < resolutions.size(); ++i)
  {
    if (config.resolution == resolutions[i].text)
      resolution_index = static_cast<int>(i);
  }
  int graphics_backend_index = 0;
  for (std::size_t i = 0; i < graphics_backends.size(); ++i)
  {
    if (config.graphics_backend == graphics_backends[i].value)
      graphics_backend_index = static_cast<int>(i);
  }
  const auto& cpu_cores = moderngekko::frontend::SupportedCpuCores();
  int cpu_core_index = 0;
  for (std::size_t i = 0; i < cpu_cores.size(); ++i)
  {
    if (config.cpu_core == cpu_cores[i].value)
      cpu_core_index = static_cast<int>(i);
  }
  const auto& aspect_ratios = moderngekko::frontend::SupportedAspectRatios();
  int aspect_ratio_index = 0;
  for (std::size_t i = 0; i < aspect_ratios.size(); ++i)
  {
    if (config.aspect_ratio == aspect_ratios[i].value)
      aspect_ratio_index = static_cast<int>(i);
  }
  // The custom shape's two numbers as the Settings page edits them; saved
  // once they make a shape config.ini accepts.
  moderngekko::frontend::CustomAspect custom_aspect =
      moderngekko::frontend::ParseCustomAspect(config.custom_aspect)
          .value_or(moderngekko::frontend::CustomAspect{});
  bool custom_aspect_refused = false;
  // The pictures this build can show beside a 4:3 game (Resources/borders,
  // see tools/game_borders.hpp); Settings offers them when there are any.
  const moderngekko::frontend::GameBorderList game_borders =
      moderngekko::frontend::LoadGameBorders(release_directory / "Resources" / "borders");
  // The Screenshots page, made the first time it is shown: the game's
  // screenshots, where Dolphin saves them (ScreenShots/<disc ID>, or every
  // game's without a required disc), and their small pictures in Cache.
  std::optional<moderngekko::frontend::ui::ScreenshotGallery> screenshot_gallery;
  const auto show_screenshots = [&] {
    if (!screenshot_gallery)
    {
#ifdef MODERNGEKKO_REQUIRED_DISC_ID
      if (!moderngekko::frontend::PlaysSeveralGames())
        screenshot_gallery.emplace(user_directory / "ScreenShots" / MODERNGEKKO_REQUIRED_DISC_ID,
                                   user_directory / "Cache" / "ScreenshotThumbnails", false);
      else
#endif
        screenshot_gallery.emplace(user_directory / "ScreenShots",
                                   user_directory / "Cache" / "ScreenshotThumbnails", true);
    }
    screenshot_gallery->Draw(renderer, fonts.bold, scale);
  };
#ifdef MODERNGEKKO_REQUIRED_DISC_ID
  // The complete saves this build brings (Resources/complete-save, see
  // tools/launcher_save.hpp), which Game Files can install over the player's:
  // the main game's in the folder itself, another game's in a folder named
  // after its disc ID. A Wii game's save is a folder of files, a GameCube
  // game's .gci files on its memory card.
  struct CompleteSave
  {
    std::string disc_id;
    std::string title;
    bool gamecube = false;
    fs::path complete_folder;
    fs::path save_folder;  // the Wii save folder, or the memory card's
    fs::path backups;
    // What the page shows, looked at again every second rather than each
    // frame.
    bool game_save_exists = false;
    std::optional<fs::path> latest_backup;
    // What the last install or restore did, kept as its English text and
    // path so it follows the language.
    const char* message = nullptr;
    std::string message_detail;
    bool message_error = false;
  };
  std::vector<CompleteSave> complete_saves;
  {
    const fs::path resources = release_directory / "Resources" / "complete-save";
    std::vector<moderngekko::frontend::KnownGame> games = moderngekko::frontend::KnownGames();
    if (games.empty())
      games.push_back({MODERNGEKKO_REQUIRED_DISC_ID, MODERNGEKKO_REQUIRED_DISC_ID});
    for (std::size_t i = 0; i < games.size(); ++i)
    {
      CompleteSave save;
      save.disc_id = games[i].disc_id;
      save.title = games[i].title;
      save.gamecube = moderngekko::frontend::IsGameCubeDisc(save.disc_id);
      save.complete_folder = i == 0 ? resources : resources / save.disc_id;
      const bool brought =
          save.gamecube ?
              !moderngekko::frontend::CompleteGameCubeSaveFiles(save.complete_folder).empty() :
              !moderngekko::frontend::CompleteSaveFiles(save.complete_folder).empty();
      if (!brought)
        continue;
      save.save_folder =
          save.gamecube ? moderngekko::frontend::GameCubeCardFolder(user_directory, save.disc_id) :
                          moderngekko::frontend::WiiSaveFolder(user_directory, save.disc_id);
      save.backups = moderngekko::frontend::SaveBackupsFolder(user_directory, save.disc_id);
      complete_saves.push_back(std::move(save));
    }
  }
  const bool has_complete_save = !complete_saves.empty();
  Uint64 save_checked_at = 0;
#endif
  // The runner gives MODERNGEKKO_STATICRECOMP priority over config.ini and
  // inherits this process' environment, so say so when it is set.
  const char* cpu_core_environment_value = std::getenv("MODERNGEKKO_STATICRECOMP");
  const std::string cpu_core_override =
      cpu_core_environment_value ? cpu_core_environment_value : "";

  // StateSaves is Dolphin's own state directory, so states written in-game land
  // here without any extra configuration and show up on the next launch.
  //
  // Listed at startup and again when the launcher comes back from the game,
  // rather than every frame, so the dropdown does not hit the filesystem on
  // each redraw. States are written by the running game, not by the launcher.
  std::vector<fs::path> launcher_savestates = PlaySavestates(user_directory);
  // Loading is always explicit. StateSaves is shared by games, so selecting the
  // newest file automatically could try to resume a different title.
  int selected_savestate = -1;

  DialogState dialog;
  std::vector<ControllerOption> controllers = EnumerateControllers();
  bool controller_profile_exists = moderngekko::frontend::ControllerConfigExists(user_directory);
  std::vector<std::string> configured_controllers =
      moderngekko::frontend::ReadConfiguredControllers(user_directory);
  std::string selected_controller =
      configured_controllers.empty() ? config.controller : configured_controllers.front();
  int controller_index = FindController(controllers, selected_controller);
  StatusText controller_status;
  const fs::path controller_profile = user_directory / "Config" / CONTROLLER_PROFILE_NAME;
  ControllerTester controller_tester;
  const auto select_controller = [&](int index)
  {
    std::string message;
    if (!moderngekko::frontend::GenerateControllerConfig(user_directory, controllers[index].device,
                                                         &message))
    {
      std::lock_guard lock(dialog.mutex);
      dialog.error = std::move(message);
      return false;
    }
    std::string error;
    if (!moderngekko::frontend::SaveConfig(user_directory, resolutions[resolution_index].text,
                                           fps_counter, controllers[index].device, &error))
    {
      std::lock_guard lock(dialog.mutex);
      dialog.error = std::move(error);
      return false;
    }
    selected_controller = controllers[index].device;
    configured_controllers = {selected_controller};
    config.controller = selected_controller;
    config.controllers = configured_controllers;
    config.resolution = resolutions[resolution_index].text;
    config.fps_counter = fps_counter;
    controller_profile_exists = true;
    controller_status = {CONTROLLER_MAPPED_STATUS};
    controller_tester.loaded = false;  // read the new profile on the next frame
    return true;
  };
  // Like select_controller, but keeps the profile's button mapping and only
  // changes which pad it reads (see RetargetControllerProfile).
  const auto retarget_controller = [&](int index)
  {
    std::string error;
    if (!RetargetControllerProfile(controller_profile, controllers[index].device, &error) ||
        !moderngekko::frontend::SaveConfig(user_directory, resolutions[resolution_index].text,
                                           fps_counter, controllers[index].device, &error))
    {
      std::lock_guard lock(dialog.mutex);
      dialog.error = std::move(error);
      return false;
    }
    selected_controller = controllers[index].device;
    configured_controllers = {selected_controller};
    config.controller = selected_controller;
    config.controllers = configured_controllers;
    config.resolution = resolutions[resolution_index].text;
    config.fps_counter = fps_counter;
    controller_index = index;
    controller_status = {MODERNGEKKO_UI_TEXT("%s now uses %s with the same buttons"),
                         std::string(CONTROLLER_PROFILE_NAME), controllers[index].label};
    std::cout << "controller: " << controller_status.English() << '\n';
    controller_tester.loaded = false;
    return true;
  };
#ifdef MODERNGEKKO_GAMECUBE_CONTROLLERS
  // Without a gamepad the profile is written for the keyboard alone. A gamepad
  // connected later takes the keyboard's place as the profile's device
  // (retarget_controller), and the keys keep working.
  const std::string keyboard_device(moderngekko::frontend::KeyboardDevice());
  const StatusText keyboard_only_status = {
      MODERNGEKKO_UI_TEXT("Keyboard only. A controller you connect is added to the same profile.")};
  const auto select_keyboard_only = [&]
  {
    std::string message;
    std::string error;
    if (!moderngekko::frontend::GenerateControllerConfig(user_directory, keyboard_device,
                                                         &message) ||
        !moderngekko::frontend::SaveConfig(user_directory, resolutions[resolution_index].text,
                                           fps_counter, keyboard_device, &error))
    {
      std::lock_guard lock(dialog.mutex);
      dialog.error = error.empty() ? std::move(message) : std::move(error);
      return false;
    }
    selected_controller = keyboard_device;
    configured_controllers = {selected_controller};
    config.controller = selected_controller;
    config.controllers = configured_controllers;
    config.resolution = resolutions[resolution_index].text;
    config.fps_counter = fps_counter;
    controller_profile_exists = true;
    controller_index = -1;
    controller_status = keyboard_only_status;
    controller_tester.loaded = false;
    return true;
  };
#endif
  const auto ensure_controller = [&]
  {
    if (moderngekko::frontend::ControllerConfigExists(user_directory))
    {
      controller_profile_exists = true;
      configured_controllers = moderngekko::frontend::ReadConfiguredControllers(user_directory);
      if (configured_controllers.empty())
      {
        std::lock_guard lock(dialog.mutex);
        dialog.error = Format(Tr("%s has no configured controller device"),
                              std::string(CONTROLLER_PROFILE_NAME).c_str());
        return false;
      }
      // The profile's pad isn't connected but another pad is: most likely the
      // same pad under another name (USB / Bluetooth, or Steam's virtual
      // gamepad), or the pad that replaced it. The first one takes its place,
      // as in the game.
      if (FindController(controllers, configured_controllers.front()) < 0 && !controllers.empty())
        return retarget_controller(0);
      selected_controller = configured_controllers.front();
      controller_index = FindController(controllers, selected_controller);
      controller_status = {MODERNGEKKO_UI_TEXT("Using existing %s"),
                           std::string(CONTROLLER_PROFILE_NAME)};
      return true;
    }
    if (controller_index < 0)
    {
#ifdef MODERNGEKKO_GAMECUBE_CONTROLLERS
      return select_keyboard_only();
#else
      std::lock_guard lock(dialog.mutex);
      dialog.error = Tr("Connect an SDL-compatible controller before playing");
      return false;
#endif
    }
    return select_controller(controller_index);
  };
  const auto refresh_controllers = [&]
  {
    controllers = EnumerateControllers();
    controller_index = FindController(controllers, selected_controller);
    if (!controller_profile_exists)
    {
      if (controller_index < 0 && !controllers.empty())
      {
        controller_index = 0;
        selected_controller = controllers.front().device;
      }
      if (controller_index >= 0)
        select_controller(controller_index);
      else
#ifdef MODERNGEKKO_GAMECUBE_CONTROLLERS
        select_keyboard_only();
#else
        controller_status = {MODERNGEKKO_UI_TEXT("No SDL gamepad detected")};
#endif
    }
    else if (controller_index < 0 && !controllers.empty())
    {
      retarget_controller(0);  // same rule as ensure_controller
    }
#ifdef MODERNGEKKO_GAMECUBE_CONTROLLERS
    else if (selected_controller == keyboard_device)
    {
      controller_status = keyboard_only_status;
    }
#endif
    else
    {
      controller_status = {MODERNGEKKO_UI_TEXT("Using existing %s"),
                           std::string(CONTROLLER_PROFILE_NAME)};
    }
  };
  refresh_controllers();
  ExtractionState extraction;
  std::jthread extraction_thread;
  enum class LaunchMode
  {
    None,
    Solo,
    Host,
    Join,
  };
  bool done = false;
  LaunchMode launch_mode = LaunchMode::None;
  // The game selection screen chose the game, and ended in black.
  bool launch_from_black = false;
  LauncherPage current_page = LauncherPage::Play;
  // Moving through the launcher with a gamepad.
  // The Controls page's CHANGE waits for a button or key: meanwhile the
  // gamepad's buttons and the keyboard's keys go to it alone, and neither
  // moves through the launcher (Escape cancels).
  InputCapture input_capture;
  // The page has just opened (its sub-page is chosen then), the row of its
  // list pointed at last frame, the time a second press of RESET TO DEFAULT
  // resets until, and what the last change did (shown for a few seconds).
  bool controls_opened = false;
  std::optional<std::size_t> controls_marked_row;
  double controls_reset_armed_until = 0.0;
  StatusText controls_change;
  double controls_change_at = -100.0;
  LauncherPage shown_page = current_page;
  // Next frame, the bar's tab for the page shown takes the focus (after
  // B, LB or RB).
  bool focus_sidebar = false;
  // At the start and after the game, a gamepad moves nothing until all its
  // buttons are let go: one still held from the game mustn't press PLAY.
  bool pad_waits_for_release = true;
  // What was used last: a gamepad or the keyboard (the footer shows what its
  // buttons or keys do), or the mouse (no hints).
  enum class LastInput
  {
    Mouse,
    Keyboard,
    Pad,
  };
  LastInput last_input = LastInput::Mouse;
  PadStyle pad_style = PadStyle::Xbox;
  const auto read_pad_style = [&] {
    int count = 0;
    SDL_JoystickID* pads = SDL_GetGamepads(&count);
    pad_style = pads && count > 0 ? PadStyleOf(SDL_GetGamepadTypeForID(pads[0])) : PadStyle::Xbox;
    SDL_free(pads);
  };
  read_pad_style();
  // Last frame's popups, active item and screenshot viewer: B closes them
  // before it goes back to the bar of pages.
  bool popup_was_open = false;
  bool item_was_active = false;
  bool viewer_was_open = false;
  // The focus was on the bar of pages last frame: up goes into the page.
  bool sidebar_was_focused = false;
  bool enter_page = false;
  // Which session the Netplay window is about to start (Host or Join).
  LaunchMode netplay_dialog_mode = LaunchMode::Host;
  // Host Netplay's "Allow in the Windows firewall" (Windows only).
  moderngekko::frontend::FirewallRule firewall_rule;
  // PLAY page summary, read again whenever the page is opened: the time
  // played changes while the game runs and mods are added by hand.
  std::uint64_t summary_time_played = 0;
  int summary_installed_mods = 0;
  bool summary_stale = true;
  // The Mods & expansions page's list, read again each time it is opened.
  // The runner loads mods from the same two folders.
  const std::vector<fs::path> mod_folders = {release_directory / "Mods", user_directory / "Mods"};
  std::vector<fs::path> installed_mods;
  // File mods (file_mods.hpp), read when the Mods page opens; config.ini's
  // [Mods] says which are on.
  std::vector<moderngekko::frontend::FileMod> file_mods;
  std::vector<moderngekko::frontend::FileModProblem> file_mod_problems;
  // The mod the page shows on its right (its folder's name), and the mods'
  // pictures, read once each (by file and date, so a new picture is read
  // again; a picture that can't be read stays empty).
  std::string selected_mod;
  std::map<std::string, LauncherImage> mod_pictures;
  const auto load_mod_picture = [&](const fs::path& path) {
    LauncherImage image;
    SDL_Surface* surface = moderngekko::frontend::LoadPictureFile(path);
    if (!surface)
    {
      std::cout << "mod picture: " << SDL_GetError() << '\n';
      return image;
    }
    ShrinkForDrawing(surface, static_cast<float>(window_pixels_wide) * 0.6f);
    if (surface->w > 0 && surface->h > 0)
    {
      image.texture = SDL_CreateTextureFromSurface(renderer, surface);
      if (image.texture)
        image.aspect = static_cast<float>(surface->h) / static_cast<float>(surface->w);
    }
    SDL_DestroySurface(surface);
    return image;
  };
  const auto open_mods_page = [&] {
    current_page = LauncherPage::Mods;
    installed_mods = moderngekko::frontend::ListInstalledMods(mod_folders);
    file_mod_problems.clear();
    file_mods = moderngekko::frontend::ListFileMods(mod_folders, &file_mod_problems);
  };
  int result = 0;
  // Set when the player chose Quit game in the in-game menu: the launcher
  // closes instead of coming back.
  bool quit_from_game = false;
  // The game started by PLAY, Host or Join, while the launcher waits for it:
  // its process, its log, and the file the runner creates once the game can
  // be seen (launcher_handoff.hpp). Until then the launcher shows its loading
  // screen over everything (launcher_transition.hpp); then it hides, where
  // it was, until the game closes.
  struct GameSession
  {
    SDL_Process* process = nullptr;
    LaunchMode mode = LaunchMode::None;
    fs::path log_path;
    bool log_written = false;
    fs::path ready_file;
    bool hidden = false;
    bool placed = false;  // where the launcher was, to come back there
    int x = 0;
    int y = 0;
    // What the runner says it is doing while the game loads
    // (launcher_handoff.hpp), and when the loading started.
    fs::path progress_file;
    double started = 0.0;
    // The player stopped the loading (Esc, B, or closing the window): the
    // launcher comes back without a message.
    bool cancelled = false;
    // Over other windows (over the game's while it opens), and since when.
    bool on_top = false;
    double on_top_since = 0.0;
    // Fullscreen for the loading screen, as the game will be (and the
    // Netplay lobby): back in its window when the launcher comes back. Asked
    // once.
    bool fullscreen_asked = false;
    bool fullscreen = false;
  };
  GameSession session;
  // The loading screen's line about the game files, read from the runner's
  // progress file a few times a second.
  std::optional<int> files_checked;
  double next_progress_read = 0.0;
  GameTransition transition;
  // The loading screen's logo: the game's, when the build has the game
  // selection screen's art.
  LoadingLogo loading_logo;
  // The music's volume as it fades out while the game starts.
  int music_level = config.music_volume;
  // Why the game didn't start or failed, shown once the launcher is back, in
  // a window of the launcher's own (a system message box doesn't wrap long
  // lines everywhere: on Windows it can stretch across the screen). The log,
  // when the game wrote one, gets a button that opens its folder.
  std::string session_error_title;
  std::string session_error;
  fs::path session_error_log;
  // Starts the game (PLAY, Host or Join). The launcher goes black, unless it
  // is already (`from_black`: the game selection screen ends in black), and
  // the main loop waits for the game. False, with a message for when the
  // launcher is back, when it can't start.
  const auto start_game = [&](LaunchMode mode, bool from_black) -> bool
  {
    const double now = static_cast<double>(SDL_GetTicksNS()) / 1e9;
    // Over the title scene, the launch animation takes it to black.
    transition.Start(now, from_black, has_title);
    std::string launch_error;
    if (!WriteDefaultGame(user_directory, release_directory, current_game,
                          &launch_error))
    {
      session_error_title = Tr("Launch failed");
      session_error = launch_error;
      session_error_log.clear();
      transition.Back(now);
      return false;
    }
    // UTF-8, as SDL_CreateProcess takes them (the runner reads them back as
    // UTF-8 too, text_paths.hpp).
    std::vector<std::string> argument_storage = {PathText(SiblingRunner(argv[0])), "--game",
                                                 PathText(current_game), "--user-dir",
                                                 PathText(user_directory)};
    // With more than one game, the window takes the name of the one chosen.
    if (moderngekko::frontend::PlaysSeveralGames() && current_metadata)
    {
      if (const moderngekko::frontend::KnownGame* game =
              moderngekko::frontend::FindKnownGame(current_metadata.metadata->disc_id))
      {
        argument_storage.emplace_back("--title");
        argument_storage.emplace_back(game->title);
      }
    }
    // Solo only: see the note by the dropdown.
    if (mode == LaunchMode::Solo && selected_savestate >= 0 &&
        static_cast<std::size_t>(selected_savestate) < launcher_savestates.size())
    {
      argument_storage.emplace_back("--load-state");
      argument_storage.emplace_back(
          moderngekko::frontend::PathText(
              launcher_savestates[static_cast<std::size_t>(selected_savestate)]));
    }
    const bool invite_code = config.netplay_connection == "code";
    if (mode == LaunchMode::Host)
    {
      argument_storage.emplace_back("--netplay-host");
      if (invite_code)
        argument_storage.emplace_back("--invite-code");
    }
    else if (mode == LaunchMode::Join && invite_code)
    {
      argument_storage.emplace_back("--netplay-join-code");
      argument_storage.emplace_back(netplay_join_code);
    }
    else if (mode == LaunchMode::Join)
    {
      argument_storage.emplace_back("--netplay-join");
      argument_storage.emplace_back(config.netplay_address);
    }
    if (mode == LaunchMode::Host || mode == LaunchMode::Join)
    {
      argument_storage.emplace_back("--netplay-port");
      argument_storage.emplace_back(std::to_string(config.netplay_port));
      argument_storage.emplace_back("--nickname");
      argument_storage.emplace_back(config.netplay_nickname);
      argument_storage.emplace_back("--buffer");
      argument_storage.emplace_back(config.netplay_buffer);
      for (const std::string& controller : config.controllers)
      {
        argument_storage.emplace_back("--controller");
        argument_storage.emplace_back(controller);
      }
    }
    if (use_wayland)
      argument_storage.emplace_back("--wayland");
#if defined(__linux__)
    else
      argument_storage.emplace_back("-X11");
#endif
    // The game's window opens centred on the launcher's (X11, Windows; on
    // Wayland the compositor places windows).
    if (const std::uint64_t launcher_window = NativeWindowId(window))
    {
      argument_storage.emplace_back("--launcher-window");
      argument_storage.emplace_back(std::to_string(launcher_window));
    }
    const std::filesystem::path log_path =
        user_directory / "Logs" / MODERNGEKKO_LOG_FILENAME;
    std::error_code log_error;
    std::filesystem::create_directories(log_path.parent_path(), log_error);
    // Created by the runner when the game can be seen. Without it (no Logs
    // folder), the launcher steps aside as soon as it is black.
    fs::path ready_file;
    if (!log_error)
    {
      ready_file = log_path.parent_path() / "game-shown";
      std::error_code ignored;
      fs::remove(ready_file, ignored);
      fs::remove(moderngekko::frontend::LauncherProgressFile(ready_file), ignored);
      argument_storage.emplace_back("--launcher-ready-file");
      argument_storage.emplace_back(moderngekko::frontend::PathText(ready_file));
    }
    std::vector<const char*> arguments;
    arguments.reserve(argument_storage.size() + 1);
    for (const std::string& argument : argument_storage)
      arguments.push_back(argument.c_str());
    arguments.push_back(nullptr);
    SDL_IOStream* log_stream =
        log_error ? nullptr : SDL_IOFromFile(PathText(log_path).c_str(), "w");
    SDL_Process* process = nullptr;
    std::string process_error;
    if (log_stream)
    {
      // The log's first line says which release and system wrote it, for
      // reports; the runner writes after it.
#if defined(MODERNGEKKO_FRONTEND_VERSION)
      SDL_IOprintf(log_stream, "%s %s (%s)\n", MODERNGEKKO_FRONTEND_NAME,
                   MODERNGEKKO_FRONTEND_VERSION, SDL_GetPlatform());
#else
      SDL_IOprintf(log_stream, "%s (%s)\n", MODERNGEKKO_FRONTEND_NAME, SDL_GetPlatform());
#endif
      SDL_FlushIO(log_stream);
      const SDL_PropertiesID properties = SDL_CreateProperties();
      if (properties)
      {
        SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER,
                               arguments.data());
        SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER,
                              SDL_PROCESS_STDIO_REDIRECT);
        SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_STDOUT_POINTER, log_stream);
        SDL_SetBooleanProperty(properties, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN,
                               true);
        process = SDL_CreateProcessWithProperties(properties);
        SDL_DestroyProperties(properties);
      }
      if (!process)
        process_error = SDL_GetError();
      SDL_CloseIO(log_stream);
    }
    else
    {
      process = SDL_CreateProcess(arguments.data(), false);
      if (!process)
        process_error = SDL_GetError();
    }
    if (!process)
    {
      session_error_title = Tr("Launch failed");
      session_error = Format(Tr("Could not start %s: %s"), PathText(SiblingRunner(argv[0])).c_str(),
                             process_error.c_str());
      session_error_log.clear();
      transition.Back(now);
      return false;
    }
    session = {process, mode, log_path, !log_error, ready_file};
    session.progress_file = moderngekko::frontend::LauncherProgressFile(ready_file);
    session.started = static_cast<double>(SDL_GetTicksNS()) / 1e9;
    files_checked.reset();
    // The game ends with the launcher (launcher_process.hpp).
    moderngekko::frontend::EndWithLauncher(
        SDL_GetNumberProperty(SDL_GetProcessProperties(process), SDL_PROP_PROCESS_PID_NUMBER, 0));
    if (ready_file.empty())
      transition.GameShown(now);
    // Over the game's window, which opens behind it, until that has its
    // first picture: from when the runner says it opens it (below), not
    // before, so a long loading doesn't keep the launcher over every other
    // window.
    return true;
  };
  // The game has closed, or can't be followed: the launcher comes back from
  // black, where it was, with a message when the game failed (shown once it
  // is back). Quit game in the in-game menu closes the launcher instead.
  const auto end_game = [&](bool waited, int exit_code)
  {
    const std::string wait_error = waited ? std::string() : std::string(SDL_GetError());
    SDL_DestroyProcess(session.process);
    std::error_code ignored;
    if (!session.ready_file.empty())
      fs::remove(session.ready_file, ignored);
    if (!session.progress_file.empty())
      fs::remove(session.progress_file, ignored);
    const GameSession ended = session;
    session = {};
    if (waited && exit_code == moderngekko::frontend::RUNNER_EXIT_QUIT)
    {
      quit_from_game = true;
      result = 0;
      return;
    }
    if (ended.fullscreen)
      SDL_SetWindowFullscreen(window, false);
    if (ended.hidden)
    {
      SDL_ShowWindow(window);
      if (ended.placed)
        SDL_SetWindowPosition(window, ended.x, ended.y);
      SDL_RaiseWindow(window);
    }
    else if (ended.fullscreen && ended.placed)
    {
      SDL_SetWindowPosition(window, ended.x, ended.y);
    }
    SDL_SetWindowAlwaysOnTop(window, false);
    transition.Back(static_cast<double>(SDL_GetTicksNS()) / 1e9);
    result = 0;
    if ((waited && exit_code == 0) || ended.cancelled)
      return;
    const LaunchMode mode = ended.mode;
    std::string launch_error;
    if (!waited)
    {
      launch_error = Format(Tr("The game process could not be monitored: %s"), wait_error.c_str());
    }
    else if (mode == LaunchMode::Join)
    {
      switch (static_cast<moderngekko::frontend::NetplayExitCode>(exit_code))
      {
      case moderngekko::frontend::NetplayExitCode::VersionMismatch:
        launch_error = Tr("The host is running an incompatible netplay build. Both "
                          "players must use the same release.");
        break;
      case moderngekko::frontend::NetplayExitCode::CompatibilityMismatch:
        launch_error = Tr("The extracted game, the mods turned on or the recomp "
                          "module don't match the host's. Every player needs the "
                          "same game revision, release and mods.");
        break;
      case moderngekko::frontend::NetplayExitCode::RoomFull:
        launch_error = Tr("All four controller slots are already occupied.");
        break;
      case moderngekko::frontend::NetplayExitCode::GameRunning:
        launch_error = Tr("The host has already started the game.");
        break;
      case moderngekko::frontend::NetplayExitCode::ServerFull:
        launch_error = Tr("The room is full: it holds 8 people.");
        break;
      case moderngekko::frontend::NetplayExitCode::NicknameRejected:
        launch_error = Tr("The nickname was rejected by the host.");
        break;
      case moderngekko::frontend::NetplayExitCode::InviteCodeFailed:
        launch_error = Tr("No room has that invite code. Check that it is typed right and "
                          "that the host's room is still open.");
        break;
      case moderngekko::frontend::NetplayExitCode::InviteHostSilent:
        launch_error = Tr("The room exists, but the host's computer did not answer. The "
                          "host can close the room, open it again and share the new code.");
        break;
      case moderngekko::frontend::NetplayExitCode::InviteConnectionBlocked:
        launch_error = Tr("The room exists, but your two connections could not reach each "
                          "other. Some internet providers and mobile data don't allow it. "
                          "Try with the other player hosting. In the same house, use "
                          "Direct IP with the At home address.");
        break;
      case moderngekko::frontend::NetplayExitCode::InviteServerUnreachable:
        launch_error = Tr("The invite server did not answer. Check your internet connection "
                          "and try again.");
        break;
      default:
        launch_error = Tr("Could not reach the host. Check the address and the UDP port. If "
                          "they are right, the host's firewall or router is blocking the game "
                          "(on Windows, the host can allow it in Host Netplay), or try an "
                          "invite code.");
        break;
      }
      session_error_title = Tr("Could not join");
    }
    else if (mode == LaunchMode::Host)
    {
      launch_error = Tr("Could not create the netplay session. Check the UDP port "
                        "and firewall settings.");
    }
    else if (exit_code == moderngekko::frontend::RUNNER_EXIT_GRAPHICS)
    {
      // The graphics backend couldn't start: another one may.
      launch_error = Format(Tr("The graphics backend (%s) could not start: your graphics "
                               "card or its driver may not support it. Choose another one "
                               "in Settings, under GRAPHICS, and press PLAY again."),
                            graphics_backends[graphics_backend_index].text);
#if defined(_WIN32)
      launch_error += "\n\n";
      launch_error += Tr("On Windows, Direct3D 11 works on almost every PC.");
#endif
    }
    else
    {
      launch_error = Format(Tr("The game process exited with code %d."), exit_code);
    }
    if (!(waited && mode == LaunchMode::Join))
      session_error_title = Tr("Session failed");
    session_error = std::move(launch_error);
    session_error_log = ended.log_written ? ended.log_path : fs::path();
    result = 1;
  };
  // Shows a page the way its tab in the bar does, with what opening it reads
  // again.
  const auto go_to_page = [&](LauncherPage page) {
    switch (page)
    {
    case LauncherPage::Play:
      summary_stale = true;
      break;
    case LauncherPage::Mods:
      open_mods_page();
      break;
    case LauncherPage::Screenshots:
      if (screenshot_gallery)
        screenshot_gallery->Refresh();
      break;
    default:
      break;
    }
    current_page = page;
  };
  // Back on the PLAY page after the game: what changed while it ran is read
  // again.
  // The loading screen's lines while a game loads: how far the game files are
  // checked (the Netplay lobby's first check can take minutes), and how to
  // stop, once it has gone on for a while.
  const auto loading_text = [&](double now) {
    LoadingText text;
    // The bar near the bottom (its amount is the transition's).
    text.preparing = Tr("PREPARING RESOURCES");
    if (!session.process || session.hidden || session.cancelled)
      return text;
    if (now >= next_progress_read && !session.progress_file.empty())
    {
      files_checked = moderngekko::frontend::ReadFilesChecked(session.progress_file);
      next_progress_read = now + 0.25;
    }
    if (files_checked)
    {
      // Netplay's first check of the game files: the bar shows how far it
      // has got, under its name, and why under the chevrons.
      text.preparing = Tr("CHECKING THE GAME FILES");
      text.bar_percent = *files_checked;
      text.detail = Tr("Only the first time: Netplay makes sure every player has the same game.");
    }
    if (now - session.started >= LOADING_CANCEL_AFTER)
      text.hint = Tr("Esc or B: cancel");
    return text;
  };
  const auto after_game = [&] {
    pad_waits_for_release = true;
    // The music starts over from the beginning.
    music.Stop();
    if (has_music)
      music.Play(music_path, config.music_volume);
    music_level = config.music_volume;
    done = false;
    current_page = LauncherPage::Play;
    // The in-game menu's Quick settings write config.ini while the game
    // runs: what they change is read back, the rest stays as shown here.
    if (const auto saved = moderngekko::frontend::LoadConfig(user_directory, false))
    {
      config.effect = saved.effect;
      config.game_volume = saved.game_volume;
      config.fps_counter = saved.fps_counter;
      fps_counter = saved.fps_counter;
      config.game_border = saved.game_border;
      config.resolution = saved.resolution;
      for (std::size_t i = 0; i < resolutions.size(); ++i)
      {
        if (saved.resolution == resolutions[i].text)
          resolution_index = static_cast<int>(i);
      }
    }
    // Time played and savestates changed while the game ran.
    summary_stale = true;
    launcher_savestates = PlaySavestates(user_directory);
    selected_savestate = -1;
    // Pad and key events from the game session waited in the queue while
    // the launcher was hidden; they are not meant for it.
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    refresh_controllers();
  };
  if (has_title)
  {
    title_intro.Start(static_cast<double>(SDL_GetTicksNS()) / 1e9, title_scene.MoveSeconds());
    // Resources/title/loading.wav loops while the title screen waits for its
    // press (the music is held until then).
    if (const moderngekko::frontend::SoundEffect* loading = title_scene.LoadingSound())
      music.PlayLoop(*loading);
  }
  else
    splash.Start(static_cast<double>(SDL_GetTicksNS()) / 1e9);
  // At most 60 frames a second (a 144 Hz screen, or a driver that ignores
  // VSync, would draw the launcher many more times for nothing), 30 when the
  // window isn't in front, 10 when it is minimized: what is left of a frame's
  // time is slept away before the next.
  Uint64 frame_started = SDL_GetTicksNS();
  // MODERNGEKKO_LAUNCHER_STATS=1: every 5 seconds, how many frames were
  // drawn and where their time went, on the terminal (the pages' frames).
  const bool print_stats = [] {
    const char* value = SDL_getenv("MODERNGEKKO_LAUNCHER_STATS");
    return value && *value && *value != '0';
  }();
  struct FrameStats
  {
    Uint64 since = 0;
    int frames = 0;
    Uint64 blur = 0;
    Uint64 interface = 0;
    Uint64 draw = 0;
    Uint64 present = 0;
  } frame_stats;
  frame_stats.since = SDL_GetTicksNS();
  if (print_stats)
  {
    const char* name = SDL_GetRendererName(renderer);
    std::cout << "launcher stats: renderer " << (name ? name : "?") << '\n';
  }
  while (!done)
  {
    {
      const SDL_WindowFlags window_flags = SDL_GetWindowFlags(window);
      const Uint64 frame_ns = (window_flags & SDL_WINDOW_MINIMIZED)       ? 100'000'000ULL
                              : (window_flags & SDL_WINDOW_INPUT_FOCUS) ? 16'000'000ULL
                                                                         : 33'333'333ULL;
      const Uint64 elapsed = SDL_GetTicksNS() - frame_started;
      // A plain sleep (SDL_DelayPrecise spins its last millisecond).
      if (elapsed + 500'000ULL < frame_ns)
        SDL_DelayNS(frame_ns - elapsed);
      frame_started = SDL_GetTicksNS();
    }
    bool controllers_changed = false;
    SDL_Event event;
    bool cancel_loading = false;
    while (SDL_PollEvent(&event))
    {
      ImGui_ImplSDL3_ProcessEvent(&event);
      // While a game loads, a player who turns to another window gets it:
      // the launcher stops going over other windows. Not in the moment the
      // game's window opens, which may take the focus itself.
      if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST && session.on_top &&
          static_cast<double>(SDL_GetTicksNS()) / 1e9 - session.on_top_since > 1.0)
      {
        SDL_SetWindowAlwaysOnTop(window, false);
        session.on_top = false;
      }
      // While a game runs the launcher waits for it, as it always has.
      const bool close = event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED;
      if (close && !session.process)
        done = true;
      // While it loads, closing the window, or Esc or B after a few seconds
      // (not a press meant for the menu just left), stops it and brings the
      // launcher back.
      if (session.process && !session.hidden && !transition.IsGameShown())
      {
        const bool waited_a_while =
            static_cast<double>(SDL_GetTicksNS()) / 1e9 - session.started >= LOADING_CANCEL_AFTER;
        const bool key = event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
                         event.key.key == SDLK_ESCAPE;
        const bool button = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
                            (event.gbutton.button == SDL_GAMEPAD_BUTTON_EAST ||
                             event.gbutton.button == SDL_GAMEPAD_BUTTON_BACK);
        if (close || (waited_a_while && (key || button)))
          cancel_loading = true;
      }
      if (event.type == SDL_EVENT_JOYSTICK_ADDED || event.type == SDL_EVENT_JOYSTICK_REMOVED ||
          event.type == SDL_EVENT_GAMEPAD_REMAPPED)
      {
        controllers_changed = true;
      }
      // On the title screen any key, click or button goes on (with its
      // sound); another one during the camera's move ends it. A gamepad's
      // then moves nothing until it is let go.
      {
        const double now = static_cast<double>(SDL_GetTicksNS()) / 1e9;
        const bool key = event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat;
        const bool click = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        const bool button = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        if (title_intro.Active(now) && (key || click || button))
        {
          if (title_intro.Waiting())
          {
            music.StopLoop(0.4);
            if (title_scene.Sound())
              music.PlayEffect(*title_scene.Sound());
          }
          title_intro.Press(now);
          pad_waits_for_release = pad_waits_for_release || button;
        }
      }
    }
    if (cancel_loading && session.process && !session.cancelled)
    {
      session.cancelled = true;
      SDL_KillProcess(session.process, true);
      std::cout << "launcher: the player stopped the loading\n";
    }
    if (controllers_changed)
    {
      refresh_controllers();
      read_pad_style();
    }
    // A game starting or running (start_game): the launcher shows its loading
    // screen until the game can be seen, then steps aside where it is and
    // waits for the game to close, as it always did.
    if (session.process)
    {
      int exit_code = 1;
      bool waited = true;
      bool ended = SDL_WaitProcess(session.process, false, &exit_code);
      const double now = static_cast<double>(SDL_GetTicksNS()) / 1e9;
      std::error_code ignored;
      if (!ended && !transition.IsGameShown() && fs::exists(session.ready_file, ignored))
        transition.GameShown(now);
      // The loading sounds go with the loading screen (after its least
      // time).
      if (transition.ArtLeaving(now))
        music.StopLoop(GameTransition::ART_OUT);
      // With Start in fullscreen, the loading screen fills the screen, as
      // the game (and the Netplay lobby) will: from when the launcher is all
      // black, so its pages never change size in sight. Where the window
      // was is kept, to come back there.
      if (!ended && config.fullscreen && !session.fullscreen_asked && !session.hidden &&
          !session.cancelled && transition.Black(now) >= 1.0f)
      {
        session.fullscreen_asked = true;
        session.placed = SDL_GetWindowPosition(window, &session.x, &session.y);
        session.fullscreen = SDL_SetWindowFullscreen(window, true);
      }
      // The runner opens its window (launcher_handoff.hpp): the launcher goes
      // over it, while the player is looking at the launcher, until its first
      // picture.
      if (!ended && !session.on_top && !transition.IsGameShown() &&
          (SDL_GetWindowFlags(window) & SDL_WINDOW_INPUT_FOCUS) &&
          moderngekko::frontend::ReadWindowOpening(session.progress_file))
      {
        SDL_SetWindowAlwaysOnTop(window, true);
        session.on_top = true;
        session.on_top_since = now;
      }
      if (!ended && transition.TimeToHide(now))
      {
        // The file the runner made goes: the Netplay lobby shows its window
        // once it has (launcher_handoff.hpp).
        if (!session.ready_file.empty())
          fs::remove(session.ready_file, ignored);
        music.Stop();
        if (!session.fullscreen)
          session.placed = SDL_GetWindowPosition(window, &session.x, &session.y);
        SDL_SetWindowAlwaysOnTop(window, false);
        SDL_HideWindow(window);
        session.hidden = true;
        waited = SDL_WaitProcess(session.process, true, &exit_code);
        ended = true;
      }
      else if (!ended)
      {
        // The music fades out meanwhile; the loading sounds don't.
        const int level = static_cast<int>(
            std::lround(config.music_volume * transition.MusicLevel(now)));
        if (level != music_level)
        {
          music.SetMusicVolume(level);
          music_level = level;
        }
      }
      if (ended)
      {
        end_game(waited, exit_code);
        // Quit game in the in-game menu: the launcher closes, still hidden.
        if (quit_from_game)
          break;
        after_game();
      }
    }
    // All black (the loading screen): the pages aren't drawn.
    {
      const double now = static_cast<double>(SDL_GetTicksNS()) / 1e9;
      if (transition.CoversLauncher(now))
      {
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        DrawLoadingScreen(ImGui::GetForegroundDrawList(), viewport->Pos, viewport->Size,
                          transition, now, loading_logo, scale, loading_text(now));
        ImGui::Render();
        SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);
        continue;
      }
    }
    // The title screen and the camera's move (launcher_title.hpp): the pages
    // aren't drawn.
    {
      const double now = static_cast<double>(SDL_GetTicksNS()) / 1e9;
      if (music_held && title_intro.Music(now))
      {
        music.Hold(false);
        music_held = false;
      }
      if (title_intro.Active(now))
      {
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();
        title_scene.TrackMouse(io.MousePos, io.DisplaySize, io.DeltaTime);
        const ImGuiViewport* viewport = ImGui::GetMainViewport();
        DrawTitleScreen(ImGui::GetForegroundDrawList(), viewport->Pos, viewport->Size,
                        title_intro, now, title_scene, fonts.bold, Tr("PRESS ANY BUTTON"),
                        title_build.c_str());
        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        // Under the white it doesn't show.
        if (title_intro.White(now) < 0.999f)
          title_scene.Render(renderer, now, title_intro.Move(now));
        SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);
        continue;
      }
    }
    UpdateControllerTester(controller_tester, current_page == LauncherPage::Controls,
                           controller_profile, controllers);
    // A page that opens: the Controls page chooses its sub-page, and its wait
    // for a button ends. While it waits, the keyboard's keys and the
    // gamepad's buttons must not also move ImGui's focus or press the page's
    // buttons.
    if (current_page != shown_page)
    {
      input_capture.active = false;
      controls_opened = current_page == LauncherPage::Controls;
      shown_page = current_page;
      page_switch_on.Start(static_cast<double>(SDL_GetTicksNS()) / 1e9);
      if (last_page_on_glass && has_title && current_page == LauncherPage::Play &&
          current_metadata)
        page_switch_off.Start(static_cast<double>(SDL_GetTicksNS()) / 1e9, last_card_min,
                              last_card_max);
      if (title_scene.PageSound())
        music.PlayEffect(*title_scene.PageSound());
    }
    const bool capturing_input = current_page == LauncherPage::Controls && input_capture.active;
    // While the launcher goes to black or comes back from it, or opens,
    // nothing in it answers.
    const bool fading = transition.Active(static_cast<double>(SDL_GetTicksNS()) / 1e9) ||
                        splash.Active(static_cast<double>(SDL_GetTicksNS()) / 1e9) ||
                        title_intro.Pages(static_cast<double>(SDL_GetTicksNS()) / 1e9) < 1.0f;
    if (fading)
      io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
    else
      io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
    // The game selection screen reads the keys and buttons itself.
    if (capturing_input || game_select.IsOpen() || fading)
      io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
    else
      io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    if (capturing_input || pad_waits_for_release || game_select.IsOpen() || fading)
      io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
    else
      io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    {
      std::lock_guard lock(dialog.mutex);
      if (dialog.selected)
      {
        selected_image = std::move(dialog.selected);
        dialog.selected.reset();
      }
    }
    {
      std::lock_guard lock(extraction.mutex);
      if (extraction.finished_game)
      {
        current_game = *extraction.finished_game;
        current_metadata = inspect_game(current_game);
        for (GameSlot& slot : game_slots)
        {
          if (current_metadata && current_metadata.metadata->disc_id == slot.game.disc_id)
          {
            slot.root = current_game;
            slot.metadata = current_metadata;
          }
        }
        extraction.finished_game.reset();
      }
    }

    // The scene blurred for the pages' glass (launcher_arcade.hpp), before
    // the frame's widgets: they draw with the texture it makes, so it must
    // not change (as when the window changes size) between them and the
    // drawing.
    const Uint64 stats_blur_start = SDL_GetTicksNS();
    // Not while launching: the glass is fading out over a scene that comes
    // apart.
    if (has_title && !transition.Launch(static_cast<double>(SDL_GetTicksNS()) / 1e9))
      title_scene.UpdateBlur(renderer, static_cast<double>(SDL_GetTicksNS()) / 1e9);
    const Uint64 stats_interface_start = SDL_GetTicksNS();
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    // After the title screen the pages come in over its scene, which leans
    // with the mouse (the whole interface fades in: FadeDrawData, below).
    if (has_title)
      title_scene.TrackMouse(io.MousePos, io.DisplaySize, io.DeltaTime);
    // An error stays on screen until the next thing the user does. Cleared
    // before the widgets run, so an action that fails again this frame shows
    // its fresh message instead of an outdated one.
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsKeyPressed(ImGuiKey_Enter) ||
        ImGui::IsKeyPressed(ImGuiKey_KeypadEnter) || ImGui::IsKeyPressed(ImGuiKey_Space) ||
        ImGui::IsKeyPressed(ImGuiKey_GamepadFaceDown))
    {
      std::lock_guard lock(dialog.mutex);
      dialog.error.clear();
    }
    // The gamepad: what was used last, the buttons still held after the
    // game, and B, LB and RB.
    const bool pad_moves = (io.ConfigFlags & ImGuiConfigFlags_NavEnableGamepad) != 0;
    {
      bool pad_pressed = false;
      bool pad_down = false;
      for (int key = ImGuiKey_GamepadStart; key <= ImGuiKey_GamepadRStickDown; ++key)
      {
        pad_pressed = pad_pressed || ImGui::IsKeyPressed(static_cast<ImGuiKey>(key), false);
        pad_down = pad_down || ImGui::IsKeyDown(static_cast<ImGuiKey>(key));
      }
      bool key_pressed = false;
      for (int key = ImGuiKey_NamedKey_BEGIN; key < ImGuiKey_GamepadStart && !key_pressed; ++key)
        key_pressed = ImGui::IsKeyPressed(static_cast<ImGuiKey>(key), false);
      if (pad_pressed)
        last_input = LastInput::Pad;
      else if (key_pressed)
        last_input = LastInput::Keyboard;
      else if (ImGui::IsAnyMouseDown() || io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f)
        last_input = LastInput::Mouse;
      if (!pad_down)
        pad_waits_for_release = false;
      // Any key, click or button skips the opening; a gamepad's then moves
      // nothing until it is let go.
      const double now = static_cast<double>(SDL_GetTicksNS()) / 1e9;
      if (splash.Active(now) && !splash.Leaving(now) &&
          (pad_pressed || key_pressed || ImGui::IsMouseClicked(ImGuiMouseButton_Left) ||
           ImGui::IsMouseClicked(ImGuiMouseButton_Right)))
      {
        splash.Skip(now);
        pad_waits_for_release = pad_waits_for_release || pad_pressed;
      }
    }
    // Escape or B in a window of ours (Netplay, the complete save's
    // question) is its Cancel. Not when it ends typing in a text box.
    const bool popup_cancel =
        !item_was_active && (ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
                             (pad_moves && ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)));
    // While the Controls page waits for a button or key, it reads them itself.
    if (!capturing_input && !popup_was_open && !item_was_active && !viewer_was_open && !game_select.IsOpen() &&
             !fading &&
             !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
    {
      // LB and RB, or Q and E on the keyboard: the page before or after this
      // one in the carousel, going round.
      int step = pad_moves ? static_cast<int>(ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false)) -
                                 static_cast<int>(ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false)) :
                             0;
      if (step == 0 && !io.WantTextInput)
        step = static_cast<int>(ImGui::IsKeyPressed(ImGuiKey_E, false)) -
               static_cast<int>(ImGui::IsKeyPressed(ImGuiKey_Q, false));
      if (step != 0)
      {
        const auto shown = std::ranges::find(LAUNCHER_PAGES, current_page,
                                             &std::pair<LauncherPage, const char*>::first);
        // Round and round: after the last page, the first, and back.
        const auto count = static_cast<std::ptrdiff_t>(LAUNCHER_PAGES.size());
        const auto index =
            ((std::distance(LAUNCHER_PAGES.begin(), shown) + step) % count + count) % count;
        {
          go_to_page(LAUNCHER_PAGES[static_cast<std::size_t>(index)].first);
          focus_sidebar = true;
        }
      }
      // B or Escape: back to the bar of pages, on the page shown, with
      // Resources/title/close.wav.
      if (ImGui::IsKeyPressed(ImGuiKey_Escape, false) ||
          (pad_moves && ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight, false)))
      {
        focus_sidebar = true;
        if (title_scene.CloseSound())
          music.PlayEffect(*title_scene.CloseSound());
      }
      // Up from the bar of pages, or the first move with nothing focused
      // yet: into the page, on its first control.
      const bool up = ImGui::IsKeyPressed(ImGuiKey_UpArrow) ||
                      (pad_moves && (ImGui::IsKeyPressed(ImGuiKey_GamepadDpadUp) ||
                                     ImGui::IsKeyPressed(ImGuiKey_GamepadLStickUp)));
      bool first_move = false;
      if (GImGui->NavId == 0)
      {
        for (const ImGuiKey key :
             {ImGuiKey_UpArrow, ImGuiKey_DownArrow, ImGuiKey_LeftArrow, ImGuiKey_RightArrow})
          first_move = first_move || ImGui::IsKeyPressed(key, false);
        if (pad_moves)
          for (const ImGuiKey key :
               {ImGuiKey_GamepadDpadUp, ImGuiKey_GamepadDpadDown, ImGuiKey_GamepadDpadLeft,
                ImGuiKey_GamepadDpadRight, ImGuiKey_GamepadLStickUp, ImGuiKey_GamepadLStickDown,
                ImGuiKey_GamepadLStickLeft, ImGuiKey_GamepadLStickRight})
            first_move = first_move || ImGui::IsKeyPressed(key, false);
      }
      if ((sidebar_was_focused && up) || first_move)
      {
        ImGui::NavMoveRequestCancel();
        enter_page = true;
      }
    }
    // The right stick scrolls the page (or the patch notes): its texts have
    // nothing for the D-pad to stop on.
    const float pad_scroll =
        pad_moves ? (ImGui::GetKeyData(ImGuiKey_GamepadRStickDown)->AnalogValue -
                     ImGui::GetKeyData(ImGuiKey_GamepadRStickUp)->AnalogValue) *
                        900.0f * scale * io.DeltaTime :
                    0.0f;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    // With a background picture the window itself is see-through (the
    // picture is drawn under it, see RenderBackground); the pages are on
    // glass over it (launcher_arcade.hpp), the scene blurred through it.
    if (background.texture || has_title)
      ImGui::SetNextWindowBgAlpha(0.0f);
    // The window has no padding of its own: the glass keeps its margins.
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin(MODERNGEKKO_FRONTEND_NAME " Launcher", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    const ImVec2 window_origin = ImGui::GetWindowPos();
    const ImVec2 window_size = ImGui::GetWindowSize();
    const double frame_time = static_cast<double>(SDL_GetTicksNS()) / 1e9;
    {
      arcade::Backdrop& backdrop = arcade::GlassBackdrop();
      SDL_Texture* blurred = has_title ? title_scene.Blurred() : nullptr;
      backdrop.blurred = blurred ? static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(blurred))
                                 : ImTextureID_Invalid;
      backdrop.origin = window_origin;
      backdrop.size = window_size;
    }
    const float margin = ImGui::GetStyle().WindowPadding.x;
    // The bar of pages along the bottom, over the scene.
    const float carousel_top = window_size.y - arcade::CarouselHeight(scale) - 10.0f * scale;
    std::string footer_error;
    {
      std::lock_guard lock(dialog.mutex);
      footer_error = dialog.error;
    }
    // An error sits just above the bar of pages, on glass.
    const float error_height =
        footer_error.empty() ? 0.0f : ImGui::GetTextLineHeight() + 14.0f * scale;
    const float page_bottom = carousel_top - error_height - 8.0f * scale;
    // The PLAY page over the title scene has no glass: the scene shows whole,
    // with LAUNCH under its logo.
    const bool scene_play = has_title && current_page == LauncherPage::Play && current_metadata;
    ImVec2 card_min(window_origin.x + margin, window_origin.y + margin);
    ImVec2 card_max(window_origin.x + window_size.x - margin, window_origin.y + page_bottom);
    const float card_rounding = 22.0f * scale;
    if (scene_play)
    {
      ImGui::SetCursorPos(ImVec2(0.0f, 0.0f));
      ImGui::BeginChild("##page", ImVec2(window_size.x, std::max(1.0f, page_bottom)),
                        ImGuiChildFlags_None,
                        ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar |
                            ImGuiWindowFlags_NoScrollWithMouse);
    }
    else
    {
      // The page's glass, drawn on the window under the page.
      arcade::Glass(ImGui::GetWindowDrawList(), card_min, card_max, card_rounding, scale);
      ImGui::SetCursorScreenPos(card_min);
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(30.0f * scale, 22.0f * scale));
      ImGui::BeginChild("##page", ImVec2(card_max.x - card_min.x, card_max.y - card_min.y),
                        ImGuiChildFlags_AlwaysUseWindowPadding,
                        ImGuiWindowFlags_NoBackground);
      ImGui::PopStyleVar();
    }
    if (enter_page)
    {
      // The focus goes to the page's first control (LAUNCH on the PLAY page).
      ImGuiWindow* page_window = ImGui::GetCurrentWindow();
      ImGui::FocusWindow(page_window);
      ImGui::NavInitWindow(page_window, true);
      ImGui::SetNavCursorVisible(true);
      enter_page = false;
    }
    if (current_page != LauncherPage::Play && pad_scroll != 0.0f)
      ImGui::SetScrollY(ImGui::GetScrollY() + pad_scroll);
    {
      if (current_page == LauncherPage::Play)
      {
        if (current_metadata)
        {
          // Two columns over the summary cards when the build has patch notes
          // (and they get at least a few lines): on the left the project
          // banner, the game's state, PLAY, the Netplay links and the
          // savestate choice; on the right the PATCH NOTES panel, from the
          // top of the page down to the cards. Without notes the left column
          // takes the whole width.
          const char* language_code =
              moderngekko::frontend::LanguageCode(moderngekko::frontend::ActiveLanguage());
          if (patch_notes_language != language_code)
          {
            patch_notes = moderngekko::frontend::ParsePatchNotes(patch_notes_text, language_code);
            patch_notes_language = language_code;
          }
          const ImVec2 columns_top = ImGui::GetCursorPos();
          const float row_width = ImGui::GetContentRegionAvail().x;
          const float notes_width = std::floor(row_width * 0.38f);
          // Down to the cards, which keep their usual gap above them.
          const ImVec2 notes_size(
              notes_width, ImGui::GetContentRegionAvail().y - SummaryTileHeight(scale) -
                               ImGui::GetStyle().ItemSpacing.y * 3.0f);
          const bool show_patch_notes =
              !patch_notes.empty() && notes_size.y >= ImGui::GetTextLineHeightWithSpacing() * 3.0f;
          const float column_width = show_patch_notes ?
                                         row_width - notes_width - ImGui::GetStyle().ItemSpacing.x :
                                         row_width;

          // What PLAY does: with more than one game, ask which one first.
          const auto press_play = [&] {
            if (moderngekko::frontend::PlaysSeveralGames())
            {
              if (!open_game_select())
                ImGui::OpenPopup("##choose_game");
            }
            else if (ensure_controller())
            {
              launch_mode = LaunchMode::Solo;
              done = true;
            }
          };
          if (!has_title)
          {
          // The banner already shows the game's name, so no text title
          // follows it.
          if (draw_banner(column_width))
            ImGui::Spacing();
          if (!moderngekko::frontend::PlaysSeveralGames())
          {
            const std::string ready = Format(Tr("GAME READY \xC2\xB7 %s"),
                                             current_metadata.metadata->disc_id.c_str());
            DrawStatusPill(ready.c_str(), LAUNCHER_ACCENT, scale, false);
          }
          else
          {
            // Each game's state, side by side while they fit the column.
            float pills_x = 0.0f;
            for (std::size_t i = 0; i < game_slots.size(); ++i)
            {
              const GameSlot& slot = game_slots[i];
              const std::string text =
                  slot.metadata ? Format(Tr("GAME READY \xC2\xB7 %s"), slot.game.disc_id.c_str())
                                : Format(Tr("NOT INSTALLED \xC2\xB7 %s"),
                                         slot.game.disc_id.c_str());
              const float pill_width =
                  ImGui::CalcTextSize(text.c_str()).x + 20.0f * scale;
              if (i > 0 && pills_x + ImGui::GetStyle().ItemSpacing.x + pill_width <= column_width)
              {
                ImGui::SameLine();
                pills_x += ImGui::GetStyle().ItemSpacing.x;
              }
              else
              {
                pills_x = 0.0f;
              }
              DrawStatusPill(text.c_str(),
                             slot.metadata ? LAUNCHER_ACCENT : ImVec4(1.0f, 0.75f, 0.3f, 1.0f),
                             scale, false);
              ImGui::SetItemTooltip("%s", slot.game.title.c_str());
              pills_x += pill_width;
            }
          }
          ImGui::Spacing();
          ImGui::Spacing();
          // With more than one game the button opens the game selection
          // screen, so it says LAUNCH; the page keeps its PLAY name.
          if (DrawPrimaryButton(moderngekko::frontend::PlaysSeveralGames() ? Tr("LAUNCH") :
                                                                            Tr("PLAY"),
                                fonts.bold, 42 * scale, column_width))
            press_play();
          }
          else
          {
            // Over the title scene, under its logo: LAUNCH, and beside it Y
            // for what's new and X for Netplay (their names show when pointed
            // at); under them, with more than one game installed, which one
            // LAUNCH starts. Small and flat, nothing else, so the scene stays
            // clear.
            const ImVec2 spot = arcade::ScenePoint(ImVec2(0.5f, 0.375f), window_size,
                                                   title_scene.PictureAspect());
            const float centre_x = window_origin.x + spot.x;
            float row_y = window_origin.y + spot.y;
            const bool glyph_keys = last_input == LastInput::Keyboard ||
                                    (io.BackendFlags & ImGuiBackendFlags_HasGamepad) == 0;
            const float pill_height = std::round(30.0f * scale);
            const float pill_width =
                arcade::LaunchPillWidth(fonts.bold, pill_height, Tr("LAUNCH"), glyph_keys);
            // Under LAUNCH, Y and X with their names beside them, so they
            // say what they are at a glance (a row of their own: the scene's
            // racers stand at the sides).
            const float round_size = std::round(24.0f * scale);
            const float round_gap = 22.0f * scale;
            const bool has_notes = !patch_notes.empty();
            const float notes_width = has_notes ? arcade::GlyphButtonWidth(fonts.bold, round_size, "N",
                                                                           Tr("What's new?"), glyph_keys)
                                                : 0.0f;
            const float netplay_width =
                arcade::GlyphButtonWidth(fonts.bold, round_size, "M", Tr("Netplay"), glyph_keys);
            const float row_width = netplay_width + (has_notes ? notes_width + round_gap : 0.0f);
            ImGui::SetCursorScreenPos(ImVec2(std::round(centre_x - pill_width * 0.5f), row_y));
            // LAUNCH starts the game chosen under it (the last one played
            // until then), straight away; with none installed it leads to
            // Game Files.
            if (arcade::LaunchPill("##launch", Tr("LAUNCH"), fonts.bold, pill_height, scale,
                                   pad_style, glyph_keys))
            {
              if (!current_metadata)
                go_to_page(LauncherPage::GameFiles);
              else if (ensure_controller())
              {
                launch_mode = LaunchMode::Solo;
                done = true;
              }
            }
            row_y += pill_height + 14.0f * scale;
            float row_x = std::round(centre_x - row_width * 0.5f);
            bool open_notes = false;
            if (has_notes)
            {
              ImGui::SetCursorScreenPos(ImVec2(row_x, row_y));
              open_notes = arcade::GlyphButton("##whats_new_button", PadButton::North, "N",
                                               Tr("What's new?"), fonts.bold, round_size, scale,
                                               pad_style, glyph_keys);
              row_x += notes_width + round_gap;
            }
            ImGui::SetCursorScreenPos(ImVec2(row_x, row_y));
            bool open_netplay =
                arcade::GlyphButton("##netplay_button", PadButton::West, "M", Tr("Netplay"),
                                    fonts.bold, round_size, scale, pad_style, glyph_keys);
            row_y += round_size + 26.0f * scale;
            // Y and X on a gamepad, N and M on the keyboard, do what the
            // round buttons do.
            const bool no_popup = !ImGui::IsPopupOpen(
                "", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
            const bool keys_free = no_popup && !fading && !game_select.IsOpen() &&
                                   !io.WantTextInput;
            if (keys_free && has_notes &&
                ((pad_moves && ImGui::IsKeyPressed(ImGuiKey_GamepadFaceUp, false)) ||
                 ImGui::IsKeyPressed(ImGuiKey_N, false)))
              open_notes = true;
            if (keys_free && ((pad_moves && ImGui::IsKeyPressed(ImGuiKey_GamepadFaceLeft, false)) ||
                              ImGui::IsKeyPressed(ImGuiKey_M, false)))
              open_netplay = true;
            // Each with its own sound (Resources/title/whatsnew.wav and
            // netplay.wav).
            if (open_notes)
            {
              ImGui::OpenPopup("##whats_new");
              popup_switch_on.Start(frame_time);
              if (title_scene.WhatsNewSound())
                music.PlayEffect(*title_scene.WhatsNewSound());
            }
            if (open_netplay)
            {
              ImGui::OpenPopup("##netplay_choice");
              popup_switch_on.Start(frame_time);
              if (title_scene.NetplaySound())
                music.PlayEffect(*title_scene.NetplaySound());
            }

            // Which game LAUNCH starts, when more than one is installed:
            // ◀ title ▶ on a flat nearly black pill (the scene's sky is pale), no
            // border or shadow. Only the installed ones; the choice stays for
            // Netplay too, and the game started is remembered (default game).
            std::vector<const GameSlot*> installed;
            for (const GameSlot& slot : game_slots)
            {
              if (slot.metadata)
                installed.push_back(&slot);
            }
            if (installed.size() > 1)
            {
              const GameSlot* chosen = installed.front();
              float longest = 0.0f;
              for (const GameSlot* slot : installed)
              {
                if (current_metadata &&
                    slot->game.disc_id == current_metadata.metadata->disc_id)
                  chosen = slot;
                longest = std::max(longest, ImGui::CalcTextSize(slot->game.title.c_str()).x);
              }
              // Room for the longest title between ◀ and ▶.
              const float height = ImGui::GetFrameHeight();
              const float selector_width =
                  std::round(std::max(170.0f * scale, longest + height * 2.2f + 16.0f * scale));
              const float padding = 4.0f * scale;
              const ImVec2 min(std::round(centre_x - selector_width * 0.5f), row_y);
              ImGui::GetWindowDrawList()->AddRectFilled(
                  ImVec2(min.x - padding, min.y - padding),
                  ImVec2(min.x + selector_width + padding, min.y + height + padding),
                  arcade::Colour(arcade::INK, 0.86f), height * 0.5f + padding);
              ImGui::SetCursorScreenPos(min);
              ImGui::SetNextItemWidth(selector_width);
              if (arcade::BeginSelector("##launch_game", chosen->game.title.c_str()))
              {
                for (const GameSlot* slot : installed)
                {
                  const bool selected = slot == chosen;
                  if (arcade::SelectorItem(slot->game.title.c_str(), selected) && !selected)
                  {
                    choose_game(*slot);
                    summary_stale = true;
                  }
                  if (selected)
                    ImGui::SetItemDefaultFocus();
                }
                arcade::EndSelector();
              }
            }

            // X: host or join a Netplay session (the Netplay window below).
            bool open_session = false;
            ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always,
                                    ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowSize(ImVec2(380.0f * scale, 0.0f));
            ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            const bool netplay_choice = ImGui::BeginPopupModal(
                "##netplay_choice", nullptr,
                ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoTitleBar);
            ImGui::PopStyleColor(2);
            if (netplay_choice)
            {
              draw_popup_glass(frame_time);
              arcade::PageTitle(Tr("Netplay"), fonts.bold, scale);
              ImGui::Spacing();
              const float width = ImGui::GetContentRegionAvail().x;
              if (ImGui::Button(Tr("Host Netplay"), ImVec2(width, 40.0f * scale)))
              {
                netplay_dialog_mode = LaunchMode::Host;
                open_session = true;
                ImGui::CloseCurrentPopup();
              }
              if (ImGui::Button(Tr("Join Netplay"), ImVec2(width, 40.0f * scale)))
              {
                netplay_dialog_mode = LaunchMode::Join;
                open_session = true;
                ImGui::CloseCurrentPopup();
              }
              ImGui::Spacing();
              if (ImGui::Button(Tr("Cancel"), ImVec2(width, 32.0f * scale)) || popup_cancel)
                ImGui::CloseCurrentPopup();
              ImGui::EndPopup();
            }
            if (open_session)
              ImGui::OpenPopup("Netplay##session");

            // Y: the patch notes, over the scene.
            ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always,
                                    ImVec2(0.5f, 0.5f));
            ImGui::SetNextWindowSize(
                ImVec2(std::min(window_size.x * 0.8f, 720.0f * scale), window_size.y * 0.78f));
            ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            const bool whats_new = ImGui::BeginPopupModal(
                "##whats_new", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoTitleBar);
            ImGui::PopStyleColor(2);
            if (whats_new)
            {
              draw_popup_glass(frame_time);
              arcade::PageTitle(Tr("What's new"), fonts.bold, scale);
              const float close_height = 34.0f * scale;
              const ImVec2 room = ImGui::GetContentRegionAvail();
              DrawPatchNotes(patch_notes, fonts.bold,
                             ImVec2(room.x, std::max(1.0f, room.y - close_height -
                                                               ImGui::GetStyle().ItemSpacing.y *
                                                                   2.0f)),
                             pad_scroll);
              ImGui::Spacing();
              if (ImGui::Button(Tr("Close"), ImVec2(ImGui::GetContentRegionAvail().x,
                                                    close_height)) ||
                  popup_cancel)
                ImGui::CloseCurrentPopup();
              ImGui::EndPopup();
            }
          }
          // Which game PLAY starts: one button each, the ones not extracted
          // yet greyed out.
          ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always,
                                  ImVec2(0.5f, 0.5f));
          ImGui::SetNextWindowSize(ImVec2(460 * scale, 0.0f));
          if (ImGui::BeginPopupModal("##choose_game", nullptr,
                                     ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoTitleBar))
          {
            ImGui::PushFont(fonts.bold, 0.0f);
            ImGui::TextUnformatted(Tr("Choose your game"));
            ImGui::PopFont();
            ImGui::Spacing();
            const float choice_width = ImGui::GetContentRegionAvail().x;
            for (const GameSlot& slot : game_slots)
            {
              ImGui::PushID(slot.game.disc_id.c_str());
              ImGui::BeginDisabled(!slot.metadata);
              const bool chosen = ImGui::Button(slot.game.title.c_str(),
                                                ImVec2(choice_width, 46 * scale));
              ImGui::EndDisabled();
              ImGui::PushTextWrapPos(0.0f);
              if (slot.metadata)
                ImGui::TextDisabled("%s", slot.game.disc_id.c_str());
              else
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s",
                                   Tr("Not installed: extract it in Game Files."));
              ImGui::PopTextWrapPos();
              ImGui::Spacing();
              ImGui::PopID();
              if (chosen)
              {
                choose_game(slot);
                summary_stale = true;
                ImGui::CloseCurrentPopup();
                if (ensure_controller())
                {
                  launch_mode = LaunchMode::Solo;
                  done = true;
                }
              }
            }
            ImGui::Separator();
            ImGui::Spacing();
            if (ImGui::Button(Tr("Cancel"), ImVec2(choice_width, 34 * scale)) || popup_cancel)
              ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
          }

          // Under PLAY, the Netplay links: side by side when they fit the
          // column, one under the other when a language's names are too long.
          if (!has_title)
          {
          ImGui::Spacing();
          const float link_padding = ImGui::GetStyle().FramePadding.x * 2.0f;
          const float links_width = ImGui::CalcTextSize(Tr("Host Netplay")).x +
                                    ImGui::CalcTextSize(Tr("Join Netplay")).x +
                                    ImGui::CalcTextSize("\xC2\xB7").x + link_padding * 2.0f;
          const bool stacked_links = show_patch_notes && links_width > column_width;

          // Netplay: two text buttons. Each opens a small window with the
          // connection fields and the button that starts the session.
          if (DrawLinkButton(Tr("Host Netplay")))
          {
            netplay_dialog_mode = LaunchMode::Host;
            ImGui::OpenPopup("Netplay##session");
          }
          if (!stacked_links)
          {
            ImGui::SameLine(0.0f, 0.0f);
            ImGui::TextUnformatted("\xC2\xB7");
            ImGui::SameLine(0.0f, 0.0f);
          }
          if (DrawLinkButton(Tr("Join Netplay")))
          {
            netplay_dialog_mode = LaunchMode::Join;
            ImGui::OpenPopup("Netplay##session");
          }

          // Under the links: which savestate the next PLAY starts from, when
          // there are any.
          if (!launcher_savestates.empty())
          {
            ImGui::Spacing();
            ImGui::TextUnformatted(Tr("Start from savestate"));
            const std::string savestate_preview =
                selected_savestate >= 0 ?
                    SavestateLabel(
                        launcher_savestates[static_cast<std::size_t>(selected_savestate)],
                        selected_savestate == 0) :
                    std::string(Tr("Normal boot"));
            ImGui::SetNextItemWidth(column_width);
            if (ImGui::BeginCombo("##launch_savestate", savestate_preview.c_str()))
            {
              const bool normal_boot_selected = selected_savestate < 0;
              if (ImGui::Selectable(Tr("Normal boot"), normal_boot_selected))
                selected_savestate = -1;
              if (normal_boot_selected)
                ImGui::SetItemDefaultFocus();

              for (std::size_t i = 0; i < launcher_savestates.size(); ++i)
              {
                const std::string label = SavestateLabel(launcher_savestates[i], i == 0);
                const bool selected = selected_savestate == static_cast<int>(i);
                if (ImGui::Selectable(label.c_str(), selected))
                  selected_savestate = static_cast<int>(i);
                if (selected)
                  ImGui::SetItemDefaultFocus();
              }
              ImGui::EndCombo();
            }
            // Netplay starts every player from the same boot, so a state chosen by
            // one side would desync the session immediately. The compact page
            // says so under the pointer.
            if (ImGui::IsItemHovered())
              ImGui::SetTooltip("%s", Tr("Savestates are available for solo play only."));
          }
          }

          // Kept in the middle of the window as it grows or shrinks with the
          // choice of Invite code or Direct IP, so its buttons stay in sight.
          ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always,
                                  ImVec2(0.5f, 0.5f));
          ImGui::SetNextWindowSize(ImVec2(560 * scale, 0.0f));
          if (ImGui::BeginPopupModal("Netplay##session", nullptr, ImGuiWindowFlags_NoResize))
          {
            const bool hosting = netplay_dialog_mode == LaunchMode::Host;
            ImGui::PushFont(fonts.bold, 0.0f);
            ImGui::TextUnformatted(hosting ? Tr("Host a session") : Tr("Join a session"));
            ImGui::PopFont();
            ImGui::Spacing();
            // How friends find the host: an invite code from the invite server,
            // or the host's address.
            const float choice_width =
                (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
            if (DrawChoiceButton(Tr("INVITE CODE"), netplay_invite_mode,
                                 ImVec2(choice_width, 34 * scale), fonts.bold, scale))
              netplay_invite_mode = true;
            ImGui::SameLine();
            if (DrawChoiceButton(Tr("DIRECT IP"), !netplay_invite_mode,
                                 ImVec2(choice_width, 34 * scale), fonts.bold, scale))
              netplay_invite_mode = false;
            ImGui::Spacing();
            ImGui::PushTextWrapPos(0.0f);
            if (netplay_invite_mode)
            {
              ImGui::TextDisabled("%s", hosting ? Tr("When the room opens you get a code. Your "
                                                     "friends type it in Join Netplay, and "
                                                     "nobody sees your IP.")
                                                : Tr("Type the code the host gave you."));
            }
            else
            {
              ImGui::TextDisabled(
                  "%s", hosting ? Tr("Other players connect to this computer's address and "
                                     "UDP port. For the same network or Tailscale.")
                                : Tr("Enter the address and UDP port of the player who hosts. "
                                     "For the same network or Tailscale."));
              ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s",
                                 Tr("Careful: an IP address identifies your connection. Don't "
                                    "show it on stream or share it in public."));
            }
            ImGui::TextDisabled("%s", Tr("Every player needs the same Sonic Riders: Source "
                                         "release and game files. Everyone plays with the "
                                         "host's CPU core."));
            if (moderngekko::frontend::PlaysSeveralGames())
              ImGui::TextDisabled("%s", Tr("Everyone chooses the same game as the host."));
            ImGui::PopTextWrapPos();
            ImGui::Spacing();
            // A negative width of the widest label leaves room for all of them.
            float netplay_label_width = 0.0f;
            for (const char* label :
                 {Tr("Nickname"), netplay_invite_mode ? Tr("Invite code") : Tr("Host / IP"),
                  Tr("UDP port"), Tr("Buffer frames")})
              netplay_label_width = std::max(netplay_label_width, ImGui::CalcTextSize(label).x);
            if (moderngekko::frontend::PlaysSeveralGames())
              netplay_label_width =
                  std::max(netplay_label_width, ImGui::CalcTextSize(Tr("Game")).x);
            netplay_label_width += ImGui::GetStyle().ItemInnerSpacing.x;
            // The game the session plays: the host's choice, which everyone
            // who joins must also pick.
            if (moderngekko::frontend::PlaysSeveralGames())
            {
              const moderngekko::frontend::KnownGame* shown =
                  moderngekko::frontend::FindKnownGame(current_metadata.metadata->disc_id);
              ImGui::SetNextItemWidth(-netplay_label_width);
              if (ImGui::BeginCombo(Tr("Game"), shown ? shown->title.c_str()
                                                      : current_metadata.metadata->disc_id.c_str()))
              {
                for (const GameSlot& slot : game_slots)
                {
                  if (!slot.metadata)
                    continue;
                  const bool selected =
                      slot.game.disc_id == current_metadata.metadata->disc_id;
                  if (ImGui::Selectable(slot.game.title.c_str(), selected))
                    choose_game(slot);
                  if (selected)
                    ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
              }
            }
            ImGui::SetNextItemWidth(-netplay_label_width);
            ImGui::InputText(Tr("Nickname"), netplay_nickname.data(), netplay_nickname.size());
            if (!hosting && netplay_invite_mode)
            {
              DrawHiddenField("##netplay_code", netplay_code.data(), netplay_code.size(),
                              Tr("Invite code"), netplay_label_width, &show_netplay_code);
            }
            else if (!hosting &&
                     DrawHiddenField("##netplay_address", netplay_address.data(),
                                     netplay_address.size(), Tr("Host / IP"),
                                     netplay_label_width, &show_netplay_address))
            {
              split_netplay_address();
            }
            if (!netplay_invite_mode)
            {
              ImGui::SetNextItemWidth(150 * scale);
              ImGui::InputInt(Tr("UDP port"), &netplay_port);
              netplay_port = std::clamp(netplay_port, 1, 65535);
            }
            arcade::Switch(Tr("Automatic input buffer"), &automatic_buffer);
            if (!automatic_buffer)
            {
              ImGui::SetNextItemWidth(-netplay_label_width);
              arcade::BlocksSlider(Tr("Buffer frames"), &manual_buffer, 1, 20);
            }
#if defined(_WIN32)
            // Windows blocks a program that waits for connections until the
            // player allows it, and its question is easy to miss or to answer
            // for home networks only: the host can let the game through here.
            if (hosting)
            {
              using moderngekko::frontend::FirewallResult;
              const FirewallResult firewall = firewall_rule.Result();
              ImGui::Spacing();
              ImGui::PushTextWrapPos(0.0f);
              ImGui::TextDisabled("%s", Tr("If your friends can't connect, the Windows firewall may "
                                           "be blocking the game. Windows asks for permission "
                                           "to change it."));
              ImGui::BeginDisabled(firewall == FirewallResult::Working);
              ImGui::PushStyleColor(ImGuiCol_Text, LAUNCHER_ACCENT);
              const bool allow = ImGui::Button(Tr("Allow the game in the Windows firewall"));
              ImGui::PopStyleColor();
              ImGui::EndDisabled();
              if (allow)
                firewall_rule.Allow(SiblingRunner(argv[0]),
                                    std::string(MODERNGEKKO_FRONTEND_NAME) + " Netplay");
              switch (firewall)
              {
              case FirewallResult::Working:
                ImGui::TextDisabled("%s", Tr("Waiting for Windows..."));
                break;
              case FirewallResult::Allowed:
                ImGui::TextColored(LAUNCHER_ACCENT, "%s",
                                   Tr("Done: Windows lets Netplay connections in."));
                break;
              case FirewallResult::Declined:
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s",
                                   Tr("Windows did not get permission: nothing changed."));
                break;
              case FirewallResult::Failed:
                ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s",
                                   Tr("Windows could not change its firewall. The README says "
                                      "how to allow the game by hand."));
                break;
              default:
                break;
              }
              ImGui::PopTextWrapPos();
            }
#elif defined(__linux__)
            // Some systems' firewall (firewalld on Fedora, Bazzite...) lets no
            // connection in on the host's port until it is opened.
            if (hosting && !netplay_invite_mode)
            {
              ImGui::Spacing();
              ImGui::PushTextWrapPos(0.0f);
              ImGui::TextDisabled("%s", Format(Tr("If your friends can't connect, your firewall "
                                                  "may be blocking UDP port %d: the README says "
                                                  "how to open it."),
                                               netplay_port)
                                            .c_str());
              ImGui::PopTextWrapPos();
            }
#endif
            // Joining by code needs the whole code before Join does anything.
            const auto typed_code = moderngekko::frontend::NormalizeInviteCode(netplay_code.data());
            const bool code_missing = !hosting && netplay_invite_mode && !typed_code;
            if (code_missing && netplay_code[0] != '\0')
            {
              ImGui::PushTextWrapPos(0.0f);
              ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s",
                                 Tr("An invite code has 8 characters (numbers and letters "
                                    "a-f)."));
              ImGui::PopTextWrapPos();
            }
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();
            const float button_width =
                (ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
            ImGui::PushStyleColor(ImGuiCol_Button, LAUNCHER_ACCENT);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 1.0f, 0.40f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.62f, 0.90f, 0.10f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.04f, 0.05f, 0.02f, 1.0f));
            ImGui::BeginDisabled(code_missing);
            const bool start = ImGui::Button(hosting ? Tr("Host") : Tr("Join"),
                                             ImVec2(button_width, 38 * scale));
            ImGui::EndDisabled();
            ImGui::PopStyleColor(4);
            if (start)
            {
              if (!hosting && !netplay_invite_mode)
                split_netplay_address();
              netplay_join_code = typed_code.value_or("");
              if (ensure_controller())
              {
                config.netplay_nickname = netplay_nickname.data();
                config.netplay_address = netplay_address.data();
                config.netplay_port = static_cast<std::uint16_t>(netplay_port);
                config.netplay_buffer = automatic_buffer ? "auto" : std::to_string(manual_buffer);
                config.netplay_connection = netplay_invite_mode ? "code" : "ip";
                config.controllers = configured_controllers.empty()
                                         ? std::vector<std::string>{selected_controller}
                                         : configured_controllers;
                config.controller = config.controllers.front();
                config.resolution = resolutions[resolution_index].text;
                config.fps_counter = fps_counter;
                std::string error;
                if (moderngekko::frontend::SaveConfig(user_directory, config, &error))
                {
                  launch_mode = netplay_dialog_mode;
                  done = true;
                }
                else
                {
                  std::lock_guard lock(dialog.mutex);
                  dialog.error = std::move(error);
                }
              }
              // Close either way: on success the launcher leaves to start the
              // session, on failure the footer shows the error.
              ImGui::CloseCurrentPopup();
            }
            ImGui::SameLine();
            if (ImGui::Button(Tr("Cancel"), ImVec2(button_width, 38 * scale)) || popup_cancel)
              ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
          }

          if (!has_title)
          {
          if (show_patch_notes)
          {
            // The cards go under whichever column ends lower.
            const float left_bottom = ImGui::GetCursorPosY();
            ImGui::SetCursorPos(ImVec2(columns_top.x + row_width - notes_width, columns_top.y));
            DrawPatchNotes(patch_notes, fonts.bold, notes_size, pad_scroll);
            ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), left_bottom));
          }

          // Summary cards along the bottom of the page: how long the game has
          // been played and what the next PLAY will use.
          if (summary_stale)
          {
            summary_time_played = 0;
            if (moderngekko::frontend::PlaysSeveralGames())
            {
              for (const GameSlot& slot : game_slots)
                summary_time_played +=
                    moderngekko::frontend::ReadTimePlayed(user_directory, slot.game.disc_id);
            }
            else
            {
              summary_time_played = moderngekko::frontend::ReadTimePlayed(
                  user_directory, current_metadata.metadata->disc_id);
            }
            // Mods that load: every code mod, and the file mods turned on.
            summary_installed_mods = moderngekko::frontend::CountInstalledMods(mod_folders);
            const auto listed_mods = moderngekko::frontend::ListFileMods(mod_folders);
            for (const std::string& id : config.mods)
            {
              if (std::ranges::find(listed_mods, id, &moderngekko::frontend::FileMod::id) !=
                  listed_mods.end())
                ++summary_installed_mods;
            }
            summary_stale = false;
          }
          PlaySummary summary;
          summary.time_played_ms = summary_time_played;
          if (controller_index >= 0)
          {
            summary.controller = controllers[controller_index].label;
            summary.controller_icon =
                DeviceIconOf(SDL_GetGamepadTypeForID(controllers[controller_index].joystick_id));
          }
#ifdef MODERNGEKKO_GAMECUBE_CONTROLLERS
          summary.keyboard_only =
              controller_index < 0 && selected_controller == keyboard_device;
          summary.keys_without_pad = true;
          if (controller_index < 0)
            summary.controller_icon = DeviceIcon::Keyboard;
#endif
          summary.aspect_ratio = config.aspect_ratio;
          summary.custom_aspect = config.custom_aspect;
          summary.fullscreen = fullscreen;
          summary.installed_mods = summary_installed_mods;
          summary.mods_folder = moderngekko::frontend::PathText(user_directory / "Mods");
          const float tiles_top = ImGui::GetCursorPosY() + ImGui::GetContentRegionAvail().y -
                                  SummaryTileHeight(scale);
          ImGui::SetCursorPosY(std::max(
              ImGui::GetCursorPosY() + ImGui::GetStyle().ItemSpacing.y * 2.0f, tiles_top));
          switch (DrawSummaryRow(BuildPlaySummaryTiles(summary), fonts.bold, scale))
          {
          case 1:
            current_page = LauncherPage::Controls;
            break;
          case 2:
            current_page = LauncherPage::Settings;
            break;
          case 3:
            open_mods_page();
            break;
          default:
            break;
          }
          }
        }
        else
        {
          if (draw_banner(ImGui::GetContentRegionAvail().x))
            ImGui::Spacing();
          DrawStatusPill(Tr("GAME NOT INSTALLED"), ImVec4(1.0f, 0.75f, 0.3f, 1.0f), scale, false);
          ImGui::Spacing();
          ImGui::TextUnformatted(Tr("No extracted game is configured yet."));
          ImGui::TextDisabled("%s", Tr("Open Game Files to select and extract your game."));
          ImGui::Spacing();
          if (ImGui::Button(Tr("Go to Game Files")))
            current_page = LauncherPage::GameFiles;
        }
      }
      if (current_page == LauncherPage::Settings)
      {
    const ImVec2 settings_title_at = ImGui::GetCursorScreenPos();
    const float settings_tabs_left =
        settings_title_at.x +
        arcade::TextSize(fonts.bold, 28.0f * scale, arcade::Capitals(Tr("Settings")).c_str()).x +
        52.0f * scale;
    arcade::PageTitle(Tr("Settings"), fonts.bold, scale);
    ImGui::Spacing();
    // Two sub-pages instead of scrolling (LT and RT, or their names, after
    // the title; dots at the bottom): the game and its window; the picture
    // and the sound.
    bool settings_sub_changed = false;
    const int settings_sub = arcade::SubPages(
        "##settings_sub", {Tr("Game"), Tr("Picture & sound")}, fonts.bold, settings_tabs_left,
        settings_title_at.y, scale, pad_moves && !fading && !popup_was_open,
        &settings_sub_changed);
    if (settings_sub_changed && title_scene.SubPageSound())
      music.PlayEffect(*title_scene.SubPageSound());
    arcade::PageDots(2, settings_sub, fonts.bold,
                     ImGui::GetWindowPos().x + ImGui::GetWindowWidth() * 0.5f,
                     ImGui::GetWindowPos().y + ImGui::GetWindowHeight() - 20.0f * scale, scale);
    // What a setting does shows in a strip at the bottom of the page (see
    // below): the one pointed at, or else the one the gamepad or the keyboard
    // is on. Called right after the setting's control.
    std::string settings_hint;
    bool settings_hint_hovered = false;
    const auto describe = [&](std::string text) {
      if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
      {
        settings_hint = std::move(text);
        settings_hint_hovered = true;
      }
      else if (!settings_hint_hovered && ImGui::IsItemFocused())
      {
        settings_hint = std::move(text);
      }
    };
    // Two columns of about the same height, so the page fits the window:
    // first the game window on the left, the CPU core and the language on the
    // right; then the picture on the left and the sound on the right.
    const bool settings_columns = BeginPageColumns("##settings_columns");
    if (settings_sub == 0)
    {
    BeginSection("##settings_display", Tr("DISPLAY"));
    // The section's labels share a column, so the lists next to them line up.
    const float display_label_x = ImGui::GetCursorPosX();
    float display_label_width = ImGui::CalcTextSize(Tr("Aspect ratio")).x;
    if (!game_borders.borders.empty())
      display_label_width =
          std::max(display_label_width, ImGui::CalcTextSize(Tr("4:3 borders")).x);
    display_label_width = std::max(display_label_width, ImGui::CalcTextSize(Tr("Window size")).x);
    display_label_width = std::max(display_label_width, ImGui::CalcTextSize(Tr("Shape")).x);
    display_label_width =
        std::max(display_label_width, ImGui::CalcTextSize(Tr("FPS counter")).x);
    const float display_list_x =
        std::max(display_label_x + display_label_width + 16.0f * scale, arcade::ControlX());
    arcade::RowLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(Tr("Aspect ratio"));
    ImGui::SameLine(display_list_x);
    ImGui::SetNextItemWidth(-1.0f);
    if (arcade::BeginSelector("##aspect_ratio", Tr(aspect_ratios[aspect_ratio_index].text)))
    {
      for (std::size_t i = 0; i < aspect_ratios.size(); ++i)
      {
        const bool selected = aspect_ratio_index == static_cast<int>(i);
        if (arcade::SelectorItem(Tr(aspect_ratios[i].text), selected))
        {
          const std::string previous = config.aspect_ratio;
          config.aspect_ratio = aspect_ratios[i].value;
          config.resolution = resolutions[resolution_index].text;
          config.fps_counter = fps_counter;
          config.controller = selected_controller;
          std::string error;
          if (moderngekko::frontend::SaveConfig(user_directory, config, &error))
          {
            aspect_ratio_index = static_cast<int>(i);
          }
          else
          {
            config.aspect_ratio = previous;
            std::lock_guard lock(dialog.mutex);
            dialog.error = std::move(error);
          }
        }
        if (selected)
          ImGui::SetItemDefaultFocus();
        // Each choice explains itself in the list, so the page stays short
        // enough for the default window.
        ImGui::Indent(12.0f * scale);
        DimWrappedText(Tr(aspect_ratios[i].description));
        ImGui::Unindent(12.0f * scale);
      }
      arcade::EndSelector();
    }
    describe(Tr("Netplay: the host's 16:9 or 4:3 choice applies to every player."));
    // Custom: the shape's width and height, typed or picked from the usual
    // ones. Saved as soon as they make a shape from 1:1 to 6:1.
    if (config.aspect_ratio == "custom")
    {
      const auto save_custom_aspect = [&](moderngekko::frontend::CustomAspect shape) {
        const std::string text = std::to_string(shape.width) + ':' + std::to_string(shape.height);
        custom_aspect_refused = !moderngekko::frontend::ParseCustomAspect(text);
        if (custom_aspect_refused)
          return;
        const std::string previous = config.custom_aspect;
        config.custom_aspect = text;
        config.resolution = resolutions[resolution_index].text;
        config.fps_counter = fps_counter;
        config.controller = selected_controller;
        std::string error;
        if (!moderngekko::frontend::SaveConfig(user_directory, config, &error))
        {
          config.custom_aspect = previous;
          std::lock_guard lock(dialog.mutex);
          dialog.error = std::move(error);
        }
      };
      arcade::RowLine();
    ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(Tr("Shape"));
      ImGui::SameLine(display_list_x);
      const float number_width = ImGui::CalcTextSize("0000").x + ImGui::GetStyle().FramePadding.x * 2;
      ImGui::SetNextItemWidth(number_width);
      ImGui::InputInt("##custom_aspect_width", &custom_aspect.width, 0, 0);
      const bool width_done = ImGui::IsItemDeactivatedAfterEdit();
      ImGui::SameLine(0.0f, 4.0f * scale);
      ImGui::TextUnformatted(":");
      ImGui::SameLine(0.0f, 4.0f * scale);
      ImGui::SetNextItemWidth(number_width);
      ImGui::InputInt("##custom_aspect_height", &custom_aspect.height, 0, 0);
      if (width_done || ImGui::IsItemDeactivatedAfterEdit())
        save_custom_aspect(custom_aspect);
      // The usual shapes, one click each, under the numbers and lined up with
      // them (on more lines when the column is narrow); the one in use in the
      // accent colour.
      const float presets_right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
      bool first_preset = true;
      for (const auto& preset : moderngekko::frontend::CustomAspectPresets())
      {
        const std::string label = std::to_string(preset.width) + ':' + std::to_string(preset.height);
        const float button_width =
            ImGui::CalcTextSize(label.c_str()).x + ImGui::GetStyle().FramePadding.x * 2.0f;
        if (!first_preset)
          ImGui::SameLine();
        if (first_preset || ImGui::GetCursorScreenPos().x + button_width > presets_right)
        {
          if (!first_preset)
            ImGui::NewLine();
          ImGui::SetCursorPosX(display_list_x);
        }
        first_preset = false;
        const bool current =
            custom_aspect.width == preset.width && custom_aspect.height == preset.height;
        if (current)
          ImGui::PushStyleColor(ImGuiCol_Text, LAUNCHER_ACCENT);
        if (ImGui::SmallButton((label + "##custom_aspect_preset").c_str()))
        {
          custom_aspect = preset;
          save_custom_aspect(preset);
        }
        if (current)
          ImGui::PopStyleColor();
      }
      ImGui::PushTextWrapPos(0.0f);
      if (custom_aspect_refused)
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s",
                           Tr("Use whole numbers up to 100, from 1:1 to 6:1 (as wide as it is "
                              "tall, up to six times wider). The game keeps the last shape that "
                              "was right."));
      else
        ImGui::TextDisabled("%s", Tr("In a window of another shape, bars fill the rest. In "
                                     "fullscreen, choose your screen's shape."));
      ImGui::PopTextWrapPos();
    }
    if (!game_borders.borders.empty() && config.aspect_ratio == "4:3")
    {
      // Only for a 4:3 game: None (the picture fills the window, as it
      // does without borders), Random (one picked each time the game opens)
      // or one of the build's borders, by the name in the launcher's
      // language. A border config.ini names but the build lacks shows none,
      // and so says None.
      const char* border_language =
          moderngekko::frontend::LanguageCode(moderngekko::frontend::ActiveLanguage());
      const std::string shown_border =
          config.game_border == "random" || game_borders.Find(config.game_border) ?
              config.game_border :
              std::string("none");
      const auto border_name = [&](std::string_view setting) -> std::string {
        if (setting == "random")
          return Tr("Random");
        if (const auto* border = game_borders.Find(setting))
          return border->Name(border_language);
        return Tr("None");
      };
      const auto choose_border = [&](const std::string& setting) {
        const std::string previous = config.game_border;
        config.game_border = setting;
        config.resolution = resolutions[resolution_index].text;
        config.fps_counter = fps_counter;
        config.controller = selected_controller;
        std::string error;
        if (!moderngekko::frontend::SaveConfig(user_directory, config, &error))
        {
          config.game_border = previous;
          std::lock_guard lock(dialog.mutex);
          dialog.error = std::move(error);
        }
      };
      const auto describe_border = [&](const char* text) {
        ImGui::Indent(12.0f * scale);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextDisabled("%s", text);
        ImGui::PopTextWrapPos();
        ImGui::Unindent(12.0f * scale);
      };
      arcade::RowLine();
    ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(Tr("4:3 borders"));
      ImGui::SameLine(display_list_x);
      ImGui::SetNextItemWidth(-1.0f);
      if (arcade::BeginSelector("##game_border", border_name(shown_border).c_str()))
      {
        if (arcade::SelectorItem(Tr("None"), shown_border == "none"))
          choose_border("none");
        if (shown_border == "none")
          ImGui::SetItemDefaultFocus();
        describe_border(Tr("The 4:3 picture fills the window, as it is."));
        if (arcade::SelectorItem(Tr("Random"), shown_border == "random"))
          choose_border("random");
        if (shown_border == "random")
          ImGui::SetItemDefaultFocus();
        describe_border(Tr("One picked at random each time the game opens."));
        for (const auto& border : game_borders.borders)
        {
          const bool selected = shown_border == border.id;
          ImGui::PushID(border.id.c_str());
          if (arcade::SelectorItem(border.Name(border_language).c_str(), selected))
            choose_border(border.id);
          ImGui::PopID();
          if (selected)
            ImGui::SetItemDefaultFocus();
        }
        arcade::EndSelector();
      }
      describe(Tr("With a border, the 4:3 picture keeps its shape and the moving border fills "
                  "the sides. In Netplay too, only you see your choice."));
    }
    {
      // The game window's size out of fullscreen. A size config.ini has
      // that the list lacks shows as written.
      const auto& window_sizes = moderngekko::frontend::SupportedWindowSizes();
      const moderngekko::frontend::WindowSizeOption* shown_size = nullptr;
      for (const auto& option : window_sizes)
      {
        if (config.window_size == option.value)
          shown_size = &option;
      }
      const std::string shown_size_text =
          shown_size ? std::string(Tr(shown_size->text)) :
          moderngekko::frontend::WindowSizeOf(config.window_size).width > 0 ?
                       config.window_size :
                       std::string(Tr("Automatic"));
      arcade::RowLine();
    ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(Tr("Window size"));
      ImGui::SameLine(display_list_x);
      ImGui::SetNextItemWidth(-1.0f);
      if (arcade::BeginSelector("##window_size", shown_size_text.c_str()))
      {
        for (const auto& option : window_sizes)
        {
          const bool selected = shown_size == &option;
          if (arcade::SelectorItem(Tr(option.text), selected))
          {
            const std::string previous = config.window_size;
            config.window_size = option.value;
            config.resolution = resolutions[resolution_index].text;
            config.fps_counter = fps_counter;
            config.controller = selected_controller;
            std::string error;
            if (!moderngekko::frontend::SaveConfig(user_directory, config, &error))
            {
              config.window_size = previous;
              std::lock_guard lock(dialog.mutex);
              dialog.error = std::move(error);
            }
          }
          if (selected)
            ImGui::SetItemDefaultFocus();
          if (*option.description)
          {
            ImGui::Indent(12.0f * scale);
            ImGui::TextDisabled("%s", Tr(option.description));
            ImGui::Unindent(12.0f * scale);
          }
        }
        arcade::EndSelector();
      }
      describe(Tr("The game window's size when it isn't fullscreen. How sharp "
                                     "the game looks is the internal resolution, in Graphics."));
    }
    // The FPS counter over the game, hidden or in a corner (also in the
    // in-game menu's Quick settings, to pick the corner with the HUD in sight).
    {
      const auto& counters = moderngekko::frontend::SupportedFpsCounters();
      const moderngekko::frontend::FpsCounterOption* shown_counter = &counters.front();
      for (const auto& option : counters)
      {
        if (fps_counter == option.value)
          shown_counter = &option;
      }
      arcade::RowLine();
      ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(Tr("FPS counter"));
      ImGui::SameLine(display_list_x);
      ImGui::SetNextItemWidth(-1.0f);
      if (arcade::BeginSelector("##fps_counter", Tr(shown_counter->text)))
      {
        for (const auto& option : counters)
        {
          const bool selected = shown_counter == &option;
          if (arcade::SelectorItem(Tr(option.text), selected) && !selected)
          {
            const std::string previous = fps_counter;
            fps_counter = option.value;
            std::string error;
            if (!moderngekko::frontend::SaveConfig(user_directory,
                                                   resolutions[resolution_index].text,
                                                   fps_counter, selected_controller, &error))
            {
              fps_counter = previous;
              std::lock_guard lock(dialog.mutex);
              dialog.error = std::move(error);
            }
            else
            {
              config.fps_counter = fps_counter;
            }
          }
          if (selected)
            ImGui::SetItemDefaultFocus();
        }
        arcade::EndSelector();
      }
      describe(Tr("Frames per second and milliseconds per frame, small in a "
                                     "corner. It costs the game next to nothing."));
    }
    ImGui::Spacing();
    const bool previous_fullscreen = fullscreen;
    if (arcade::Switch(Tr("Start in fullscreen"), &fullscreen))
    {
      config.fullscreen = fullscreen;
      config.resolution = resolutions[resolution_index].text;
      config.fps_counter = fps_counter;
      config.controller = selected_controller;
      std::string error;
      if (!moderngekko::frontend::SaveConfig(user_directory, config, &error))
      {
        fullscreen = previous_fullscreen;
        config.fullscreen = previous_fullscreen;
        std::lock_guard lock(dialog.mutex);
        dialog.error = std::move(error);
      }
    }
    describe(Tr("The game fills the screen, and so do its loading screen and the Netplay "
                "lobby."));
    // VSync: the picture waits for the screen (config.ini's vsync).
    {
      bool vsync = config.vsync;
      if (arcade::Switch(Tr("VSync"), &vsync))
      {
        config.vsync = vsync;
        config.resolution = resolutions[resolution_index].text;
        config.fps_counter = fps_counter;
        config.controller = selected_controller;
        std::string error;
        if (!moderngekko::frontend::SaveConfig(user_directory, config, &error))
        {
          config.vsync = !vsync;
          std::lock_guard lock(dialog.mutex);
          dialog.error = std::move(error);
        }
      }
      describe(Tr("The picture waits for your screen's refresh, so no line cuts across it "
                  "(tearing). The controls answer a little later. The game runs at its 60 FPS "
                  "either way."));
    }
    EndSection();
    }
    if (settings_sub == 1)
    {
    BeginSection("##settings_graphics", Tr("GRAPHICS"));
    // Each list beside its label, the lists lined up as in DISPLAY.
    float graphics_label_width = 0.0f;
    for (const char* label : {Tr("Graphics backend"), Tr("Internal resolution"),
                              Tr("Screenshot resolution"), Tr("Visual effect")})
      graphics_label_width = std::max(graphics_label_width, ImGui::CalcTextSize(label).x);
    const float graphics_list_x =
        std::max(ImGui::GetCursorPosX() + graphics_label_width + 16.0f * scale, arcade::ControlX());
    arcade::RowLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(Tr("Graphics backend"));
    ImGui::SameLine(graphics_list_x);
    ImGui::SetNextItemWidth(-1.0f);
    if (arcade::BeginSelector("##graphics_backend",
                          graphics_backends[graphics_backend_index].text))
    {
      for (std::size_t i = 0; i < graphics_backends.size(); ++i)
      {
        const bool selected = graphics_backend_index == static_cast<int>(i);
        if (arcade::SelectorItem(graphics_backends[i].text, selected))
        {
          const std::string previous = config.graphics_backend;
          config.graphics_backend = graphics_backends[i].value;
          config.resolution = resolutions[resolution_index].text;
          config.fps_counter = fps_counter;
          config.controller = selected_controller;
          std::string error;
          if (moderngekko::frontend::SaveConfig(user_directory, config, &error))
          {
            graphics_backend_index = static_cast<int>(i);
          }
          else
          {
            config.graphics_backend = previous;
            std::lock_guard lock(dialog.mutex);
            dialog.error = std::move(error);
          }
        }
        if (selected)
          ImGui::SetItemDefaultFocus();
      }
      arcade::EndSelector();
    }
    arcade::RowLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(Tr("Internal resolution"));
    ImGui::SameLine(graphics_list_x);
    ImGui::SetNextItemWidth(-1.0f);
    if (arcade::BeginSelector("##resolution", resolutions[resolution_index].text))
    {
      for (std::size_t i = 0; i < resolutions.size(); ++i)
      {
        const bool selected = resolution_index == static_cast<int>(i);
        if (arcade::SelectorItem(resolutions[i].text, selected))
        {
          std::string error;
          if (moderngekko::frontend::SaveConfig(user_directory, resolutions[i].text,
                                                fps_counter, selected_controller, &error))
          {
            resolution_index = static_cast<int>(i);
            config.resolution = resolutions[i].text;
          }
          else
          {
            std::lock_guard lock(dialog.mutex);
            dialog.error = std::move(error);
          }
        }
      }
      arcade::EndSelector();
    }
    // New players start at the lightest (FIRST_RUN_RESOLUTION, no effect):
    // what raising them costs, and how to tell, when pointed at.
    describe(Tr("SR-Source starts with its lightest settings, so it runs well on any PC. A "
                                   "higher internal resolution or a visual effect looks better and asks more "
                                   "of the graphics card: raise them while the game keeps 60 FPS (the "
                                   "FPS counter, in Display, shows them)."));
    // What screenshots (F9, or the in-game menu's Take screenshot) are
    // taken at: the game is drawn at it just for them.
    const moderngekko::frontend::ScreenshotResolutionOption& shown_shot =
        moderngekko::frontend::FindScreenshotResolution(config.screenshot_resolution);
    arcade::RowLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(Tr("Screenshot resolution"));
    ImGui::SameLine(graphics_list_x);
    ImGui::SetNextItemWidth(-1.0f);
    if (arcade::BeginSelector("##screenshot_resolution", Tr(shown_shot.text)))
    {
      for (const auto& option : moderngekko::frontend::SupportedScreenshotResolutions())
      {
        const bool selected = &shown_shot == &option;
        if (arcade::SelectorItem(Tr(option.text), selected))
        {
          const std::string previous = config.screenshot_resolution;
          config.screenshot_resolution = option.value;
          config.resolution = resolutions[resolution_index].text;
          config.fps_counter = fps_counter;
          config.controller = selected_controller;
          std::string error;
          if (!moderngekko::frontend::SaveConfig(user_directory, config, &error))
          {
            config.screenshot_resolution = previous;
            std::lock_guard lock(dialog.mutex);
            dialog.error = std::move(error);
          }
        }
        if (selected)
          ImGui::SetItemDefaultFocus();
      }
      arcade::EndSelector();
    }
    describe(Tr("F9 or Take screenshot in the in-game menu. The game is drawn "
                                   "at this resolution just for the picture, never below its "
                                   "own."));
    // The picture effect (also in the in-game menu's Quick settings). An
    // effect config.ini names but the build lacks shows as None.
    const auto& effects = moderngekko::frontend::SupportedEffects();
    const moderngekko::frontend::EffectOption* shown_effect =
        moderngekko::frontend::FindEffect(config.effect);
    if (!shown_effect)
      shown_effect = &effects.front();
    arcade::RowLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(Tr("Visual effect"));
    ImGui::SameLine(graphics_list_x);
    ImGui::SetNextItemWidth(-1.0f);
    if (arcade::BeginSelector("##effect", Tr(shown_effect->text)))
    {
      for (const auto& effect : effects)
      {
        const bool selected = shown_effect == &effect;
        if (arcade::SelectorItem(Tr(effect.text), selected))
        {
          const std::string previous = config.effect;
          config.effect = effect.value;
          config.resolution = resolutions[resolution_index].text;
          config.fps_counter = fps_counter;
          config.controller = selected_controller;
          std::string error;
          if (!moderngekko::frontend::SaveConfig(user_directory, config, &error))
          {
            config.effect = previous;
            std::lock_guard lock(dialog.mutex);
            dialog.error = std::move(error);
          }
        }
        if (selected)
          ImGui::SetItemDefaultFocus();
        ImGui::Indent(12.0f * scale);
        DimWrappedText(Tr(effect.description));
        ImGui::Unindent(12.0f * scale);
      }
      arcade::EndSelector();
    }
    describe(Tr("Drawn over the game's picture. Light enough for integrated "
                                   "graphics."));
    EndSection();
    }
    if (settings_columns)
      NextPageColumn();
    if (settings_sub == 0)
    {
    BeginSection("##settings_cpu", Tr("CPU CORE"));
    ImGui::SetNextItemWidth(-1.0f);
    if (arcade::BeginSelector("##cpu_core", Tr(cpu_cores[cpu_core_index].text)))
    {
      for (std::size_t i = 0; i < cpu_cores.size(); ++i)
      {
        const bool selected = cpu_core_index == static_cast<int>(i);
        if (arcade::SelectorItem(Tr(cpu_cores[i].text), selected))
        {
          const std::string previous = config.cpu_core;
          config.cpu_core = cpu_cores[i].value;
          config.resolution = resolutions[resolution_index].text;
          config.fps_counter = fps_counter;
          config.controller = selected_controller;
          std::string error;
          if (moderngekko::frontend::SaveConfig(user_directory, config, &error))
          {
            cpu_core_index = static_cast<int>(i);
          }
          else
          {
            config.cpu_core = previous;
            std::lock_guard lock(dialog.mutex);
            dialog.error = std::move(error);
          }
        }
        if (selected)
          ImGui::SetItemDefaultFocus();
      }
      arcade::EndSelector();
    }
    // What the cores are, under the pointer, so the page fits the window.
    describe(std::string(Tr("JIT64 is the validated full-speed mode. StaticRecomp runs the "
                                 "recompiled game code and is still being optimized.")) +
             "\n" + Tr("Netplay: everyone plays with the host's CPU core."));
    if (!cpu_core_override.empty())
    {
      ImGui::PushTextWrapPos(0.0f);
      ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.3f, 1.0f), "%s",
                         Format(Tr("MODERNGEKKO_STATICRECOMP=%s is set in the environment and "
                                   "overrides this setting."),
                                cpu_core_override.c_str())
                             .c_str());
      ImGui::PopTextWrapPos();
    }
    EndSection();
    BeginSection("##settings_language", Tr("LANGUAGE"));
    {
      const std::string previous = config.language;
      if (DrawLanguageMenu(config.language, system_language, scale, true))
      {
        config.resolution = resolutions[resolution_index].text;
        config.fps_counter = fps_counter;
        config.controller = selected_controller;
        std::string error;
        if (moderngekko::frontend::SaveConfig(user_directory, config, &error))
        {
          moderngekko::frontend::ActiveLanguage() =
              moderngekko::frontend::ResolveLanguage(config.language, system_language);
        }
        else
        {
          config.language = previous;
          std::lock_guard lock(dialog.mutex);
          dialog.error = std::move(error);
        }
      }
    }
    EndSection();
    }
    if (settings_sub == 1)
    {
    BeginSection("##settings_audio", Tr("AUDIO"));
    // The game's own volume (also in the in-game menu's Quick settings),
    // written when the slider is let go. The launcher's music has its own,
    // below it. Each slider beside its label, lined up as in the sections
    // above.
    float audio_label_width = ImGui::CalcTextSize(Tr("Game volume")).x;
    if (has_music)
      audio_label_width =
          std::max(audio_label_width, ImGui::CalcTextSize(Tr("Launcher and lobby music")).x);
    const float audio_slider_x =
        std::max(ImGui::GetCursorPosX() + audio_label_width + 16.0f * scale, arcade::ControlX());
    arcade::RowLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(Tr("Game volume"));
    ImGui::SameLine(audio_slider_x);
    ImGui::SetNextItemWidth(-1.0f);
    arcade::BlocksSlider("##game_volume", &config.game_volume, 0, 100, "%d %%",
                     ImGuiSliderFlags_AlwaysClamp);
    if (ImGui::IsItemDeactivatedAfterEdit())
    {
      config.resolution = resolutions[resolution_index].text;
      config.fps_counter = fps_counter;
      config.controller = selected_controller;
      std::string error;
      if (!moderngekko::frontend::SaveConfig(user_directory, config, &error))
      {
        std::lock_guard lock(dialog.mutex);
        dialog.error = std::move(error);
      }
    }
    describe(Tr("Also in the in-game menu's Quick settings."));
    if (has_music)
    {
      // The music of the launcher and the Netplay lobby: heard as it moves,
      // written when the slider is let go.
      arcade::RowLine();
    ImGui::AlignTextToFramePadding();
      ImGui::TextUnformatted(Tr("Launcher and lobby music"));
      ImGui::SameLine(audio_slider_x);
      ImGui::SetNextItemWidth(-1.0f);
      if (arcade::BlocksSlider("##music_volume", &config.music_volume, 0, 100,
                           config.music_volume == 0 ? Tr("Off") : "%d %%",
                           ImGuiSliderFlags_AlwaysClamp))
        music.SetVolume(config.music_volume);
      if (ImGui::IsItemDeactivatedAfterEdit())
      {
        config.resolution = resolutions[resolution_index].text;
        config.fps_counter = fps_counter;
        config.controller = selected_controller;
        std::string error;
        if (!moderngekko::frontend::SaveConfig(user_directory, config, &error))
        {
          std::lock_guard lock(dialog.mutex);
          dialog.error = std::move(error);
        }
      }
      describe(Tr("The launcher's music and sounds, the Netplay lobby's music and the in-game "
                  "menu's sounds."));
    }
    EndSection();
    }
    if (settings_columns)
      EndPageColumns();
    // The strip: across the page, a little above the LT/RT dots, on the
    // launcher's nearly black glass with its lime edge; room is kept under
    // the rows so a page that scrolls can bring its last row above it.
    ImGui::Dummy(ImVec2(0.0f, 88.0f * scale));
    if (!settings_hint.empty())
    {
      const ImVec2 window_at = ImGui::GetWindowPos();
      const float padding = ImGui::GetStyle().WindowPadding.x;
      const float bottom = window_at.y + ImGui::GetWindowHeight() - 48.0f * scale;
      arcade::DescriptionStrip(ImGui::GetWindowDrawList(), ImGui::GetFont(),
                               ImGui::GetFontSize() * 0.9f, window_at.x + padding,
                               window_at.x + ImGui::GetWindowWidth() - padding, bottom,
                               settings_hint.c_str(), scale);
    }
    }
      if (current_page == LauncherPage::Controls)
      {
    // The title alone: what a row does shows on the row pointed at.
    const ImVec2 controls_title_at = ImGui::GetCursorScreenPos();
    const float controls_tabs_left =
        controls_title_at.x +
        arcade::TextSize(fonts.bold, 28.0f * scale, arcade::Capitals(Tr("Controls")).c_str()).x +
        52.0f * scale;
    arcade::PageTitle(Tr("Controls"), fonts.bold, scale);
    ImGui::Spacing();
    const double controls_now = static_cast<double>(SDL_GetTicksNS()) / 1e9;
    // The gamepad and the keyboard on two sub-pages (LT and RT, or their
    // names after the title); a profile without a gamepad opens on the
    // keyboard's.
#ifdef MODERNGEKKO_GAMECUBE_CONTROLLERS
    const std::vector<const char*> controls_subs = {Tr("Controller"), Tr("Keyboard")};
#else
    const std::vector<const char*> controls_subs = {Tr("Controller")};
#endif
    if (controls_opened)
    {
      controls_opened = false;
      const bool keys_first = controls_subs.size() > 1 && !controller_tester.gamepad &&
                              controller_tester.has_key_sources;
      ImGui::GetStateStorage()->SetInt(ImGui::GetID("##controls_sub"), keys_first ? 1 : 0);
    }
    bool controls_sub_changed = false;
    const int controls_sub = arcade::SubPages(
        "##controls_sub", controls_subs, fonts.bold, controls_tabs_left, controls_title_at.y,
        scale, pad_moves && !fading && !popup_was_open && !input_capture.active,
        &controls_sub_changed);
    if (controls_sub_changed)
    {
      input_capture.active = false;
      if (title_scene.SubPageSound())
        music.PlayEffect(*title_scene.SubPageSound());
    }
    arcade::PageDots(static_cast<int>(controls_subs.size()), controls_sub, fonts.bold,
                     ImGui::GetWindowPos().x + ImGui::GetWindowWidth() * 0.5f,
                     ImGui::GetWindowPos().y + ImGui::GetWindowHeight() - 20.0f * scale, scale);
    const bool keys_page = controls_sub == 1;
    const PadStyle controls_style = controller_tester.gamepad ?
                                        PadStyleOf(SDL_GetGamepadType(controller_tester.gamepad)) :
                                        PadStyle::Xbox;
    // Where the page ends: above the dots and the glass's padding.
    const float controls_bottom = ImGui::GetWindowPos().y + ImGui::GetWindowHeight() -
                                  ImGui::GetStyle().WindowPadding.y - 30.0f * scale;
    // The row pointed at: its buttons (or keys) are outlined on the drawing.
    std::optional<std::size_t> marked_input;
    if (input_capture.active)
      marked_input = REMAP_ROWS[input_capture.row].input;
    else if (controls_marked_row)
      marked_input = REMAP_ROWS[*controls_marked_row].input;
    controls_marked_row.reset();
    const bool can_change =
        controller_profile_exists && (keys_page || controller_tester.gamepad);
    // A row's name in a message: its button, or the direction of the
    // stick, the C-stick or the D-pad.
    const auto row_name = [&](std::size_t index) -> std::string {
      const RemapRow& row = REMAP_ROWS[index];
      if (row.arrow < 1 || row.arrow > 4)
        return row.label;
      constexpr std::array<std::array<const char*, 4>, 3> names = {{
          {MODERNGEKKO_UI_TEXT("Stick up"), MODERNGEKKO_UI_TEXT("Stick down"),
           MODERNGEKKO_UI_TEXT("Stick left"), MODERNGEKKO_UI_TEXT("Stick right")},
          {MODERNGEKKO_UI_TEXT("C-stick up"), MODERNGEKKO_UI_TEXT("C-stick down"),
           MODERNGEKKO_UI_TEXT("C-stick left"), MODERNGEKKO_UI_TEXT("C-stick right")},
          {MODERNGEKKO_UI_TEXT("D-pad up"), MODERNGEKKO_UI_TEXT("D-pad down"),
           MODERNGEKKO_UI_TEXT("D-pad left"), MODERNGEKKO_UI_TEXT("D-pad right")},
      }};
      const std::size_t group = row.group >= 1 && row.group <= 3 ? row.group - 1 : 0;
      return Tr(names[group][static_cast<std::size_t>(row.arrow - 1)]);
    };
    // One row of the list, the whole row one button: the emulated
    // controller's button (for a direction, an arrow on a round stick top,
    // yellow for the C-stick, or on a square for the D-pad), then what it
    // answers to now. Chosen (A, Enter or a click),
    // it waits for the new button or key; the row pointed at says so at its
    // right end.
    const auto remap_row = [&](std::size_t row_index, float width, float inputs_at) {
      const RemapRow& row = REMAP_ROWS[row_index];
      ImGui::PushID(static_cast<int>(row_index));
      const float row_height = std::round(ImGui::GetFontSize() * 1.7f);
      const float cap_height = std::round(ImGui::GetFontSize() * 1.15f);
      const bool waiting = input_capture.active && input_capture.row == row_index;
      const ImVec2 row_at = ImGui::GetCursorScreenPos();
      const bool chosen =
          ImGui::InvisibleButton("##row", ImVec2(width, row_height), ImGuiButtonFlags_EnableNav);
      const bool lit = arcade::ItemLit();
      if (lit)
        controls_marked_row = row_index;
      if (chosen && can_change)
      {
        if (waiting)
          input_capture.active = false;
        else
          StartCapture(input_capture, row_index, keys_page, controller_tester.gamepad,
                       controls_now);
      }
      const float row_right = row_at.x + width;
      const float cy = row_at.y + row_height * 0.5f;
      ImDrawList* row_list = ImGui::GetWindowDrawList();
      ImFont* font = ImGui::GetFont();
      const float font_size = ImGui::GetFontSize();
      const float rounding = 8.0f * scale;
      if (waiting)
        row_list->AddRectFilled(row_at, ImVec2(row_right, row_at.y + row_height),
                                arcade::Colour(arcade::CHART, 0.16f), rounding);
      else if (lit)
        row_list->AddRectFilled(row_at, ImVec2(row_right, row_at.y + row_height),
                                arcade::Colour(arcade::WHITE, 0.07f), rounding);
      if (waiting || lit)
        row_list->AddRectFilled(ImVec2(row_at.x, row_at.y + row_height * 0.22f),
                                ImVec2(row_at.x + 3.0f * scale, row_at.y + row_height * 0.78f),
                                arcade::Colour(arcade::CHART), 1.5f * scale);
      bool held = false;
      for (const InputSource& source : controller_tester.bindings[row.input].sources)
        held = held || (source.IsKey() == keys_page && IsSourceDown(controller_tester.gamepad, source));
      const float name_x = row_at.x + 14.0f * scale;
      if (row.arrow != 0)
      {
        const ImVec2 centre(name_x + cap_height * 0.5f, cy);
        const bool bright = held || waiting;
        const ImU32 fill = bright           ? arcade::Colour(arcade::CHART, 0.9f)
                           : row.group == 2 ? C_STICK_YELLOW
                                            : arcade::Colour(arcade::WHITE, 0.12f);
        if (row.group == 3)
          row_list->AddRectFilled(ImVec2(centre.x - cap_height * 0.45f, centre.y - cap_height * 0.45f),
                                  ImVec2(centre.x + cap_height * 0.45f, centre.y + cap_height * 0.45f),
                                  fill, 3.0f * scale);
        else
          row_list->AddCircleFilled(centre, cap_height * (row.group == 2 ? 0.42f : 0.5f), fill);
        DrawArrowGlyph(row_list, centre, cap_height * 0.22f, row.arrow,
                       bright || row.group == 2 ? arcade::Colour(arcade::DEEP) : IM_COL32_WHITE);
      }
      else
      {
        row_list->AddText(fonts.bold, font_size, ImVec2(name_x, std::floor(cy - font_size * 0.5f)),
                          held || waiting ? arcade::Colour(arcade::CHART)
                                          : ImGui::GetColorU32(ImGuiCol_Text),
                          row.label);
      }
      // The right end: on the row pointed at, the button (or key) that
      // changes it and CHANGE; while it waits, Esc and CANCEL (keys).
      float right_used = 0.0f;
      const auto right_hint = [&](const char* text, bool with_cancel_key) {
        const float hint_size = font_size * 0.8f;
        const ImVec2 extent = arcade::TextSize(fonts.bold, hint_size, text);
        const float glyph = std::round(font_size * 1.0f);
        const float x_text = row_right - 12.0f * scale - extent.x;
        arcade::AddLeaningText(row_list, fonts.bold, hint_size,
                               ImVec2(x_text, std::floor(cy - extent.y * 0.5f)),
                               arcade::Colour(arcade::CHART), text, 0.14f);
        // With the mouse, the word alone (a click does it).
        const bool keys_hint = with_cancel_key || last_input == LastInput::Keyboard;
        const bool pad_hint = !keys_hint && last_input == LastInput::Pad;
        const char* key = with_cancel_key ? "Esc" : "Enter";
        const float glyph_width = keys_hint ? KeyCapWidth(fonts.bold, glyph, key)
                                  : pad_hint ? glyph
                                             : 0.0f;
        const ImVec2 glyph_at(x_text - (glyph_width > 0.0f ? 8.0f * scale : 0.0f) - glyph_width,
                              cy - glyph * 0.5f);
        if (keys_hint)
          DrawKeyCap(row_list, fonts.bold, glyph_at, glyph, key);
        else if (pad_hint)
          DrawPadButton(row_list, fonts.bold, glyph_at, glyph, pad_style, PadButton::South);
        right_used = row_right - glyph_at.x + 8.0f * scale;
      };
      if (waiting && input_capture.keyboard)
        right_hint(Tr("CANCEL"), true);
      else if (lit && !waiting && can_change)
        right_hint(Tr("CHANGE"), false);
      const float inputs_x = row_at.x + inputs_at;
      const float room_end = row_right - std::max(right_used, 12.0f * scale);
      const auto text_at = [&](float x, const std::string& text, ImU32 colour) {
        const std::string fitted = FitTextToWidth(font, font_size, text, room_end - x);
        row_list->AddText(font, font_size, ImVec2(x, std::floor(cy - font_size * 0.5f)), colour,
                          fitted.c_str());
      };
      if (waiting)
      {
        const int seconds_left = std::max(
            1, static_cast<int>(std::ceil(CAPTURE_SECONDS - (controls_now - input_capture.started))));
        std::string text =
            input_capture.keyboard ? std::string(Tr("Press the new key..."))
                                   : Format(Tr("Press the new button... (%d)"), seconds_left);
        if (!input_capture.refused.empty())
          text = Format(Tr("%s can't be used. Press another key."), input_capture.refused.c_str());
        text_at(inputs_x, text, arcade::Colour(arcade::CHART));
      }
      else if (controller_tester.bindings[row.input].custom)
      {
        text_at(inputs_x, Tr("edited by hand"), ImGui::GetColorU32(ImGuiCol_TextDisabled));
      }
      else
      {
        const std::vector<InputSource> sources = SourcesOfKind(controller_tester, row.input, keys_page);
        if (sources.empty())
        {
          text_at(inputs_x, Tr("not set"), ImGui::GetColorU32(ImGuiCol_TextDisabled));
        }
        else
        {
          // The inputs' pictures, then (for a gamepad's, other than a face
          // button, whose picture says it) the first one's name, dimmer.
          float x = inputs_x;
          const float cap_y = std::floor(cy - cap_height * 0.5f);
          for (std::size_t i = 0; i < sources.size() && i < 3; ++i)
            x += DrawSourceCap(row_list, fonts.bold, ImVec2(x, cap_y), cap_height, controls_style,
                               sources[i]) +
                 6.0f * scale;
          const bool named_by_picture = sources.front().button >= SDL_GAMEPAD_BUTTON_SOUTH &&
                                        sources.front().button <= SDL_GAMEPAD_BUTTON_NORTH;
          if (!keys_page && !named_by_picture && x < room_end - 30.0f * scale)
            text_at(x + 4.0f * scale, SourceName(controller_tester.gamepad, sources.front()),
                    ImGui::GetColorU32(ImGuiCol_TextDisabled));
        }
      }
      ImGui::PopID();
    };

    const bool controls_columns = BeginPageColumns("##controls_columns", 0.54f);
    {
      // The drawing, with what it is above it: the gamepad the profile reads
      // (another can be chosen; the buttons stay), or the keyboard.
      ImGui::AlignTextToFramePadding();
#ifdef MODERNGEKKO_GAMECUBE_CONTROLLERS
      const bool keyboard_only = controller_index < 0 && selected_controller == keyboard_device;
#else
      const bool keyboard_only = false;
#endif
      if (keys_page)
        DrawStatusPill(Tr("KEYBOARD"), LAUNCHER_ACCENT, scale, false);
      else if (controller_index >= 0)
        DrawStatusPill(Tr("CONNECTED"), LAUNCHER_ACCENT, scale, false);
      else if (keyboard_only)
        DrawStatusPill(Tr("KEYBOARD ONLY"), LAUNCHER_ACCENT, scale, false);
      else
        DrawStatusPill(Tr("NOT DETECTED"), ImVec4(1.0f, 0.75f, 0.3f, 1.0f), scale, false);
      if (!keys_page)
      {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(-1.0f);
        const char* controller_preview =
            controller_index >= 0 ? controllers[controller_index].label.c_str()
            : keyboard_only       ? Tr("Keyboard only")
            : selected_controller.empty() ? Tr("No SDL gamepad detected")
                                          : selected_controller.c_str();
        ImGui::BeginDisabled(controllers.empty() || input_capture.active);
        if (arcade::BeginSelector("##controller", controller_preview))
        {
          for (std::size_t i = 0; i < controllers.size(); ++i)
          {
            const bool selected = controller_index == static_cast<int>(i);
            if (arcade::SelectorItem(controllers[i].label.c_str(), selected) && !selected)
            {
              // Keeps the profile's buttons and points them at this pad.
              if (controller_profile_exists)
                retarget_controller(static_cast<int>(i));
              else
                select_controller(static_cast<int>(i));
            }
          }
          arcade::EndSelector();
        }
        ImGui::EndDisabled();
      }
      // The drawing as big as the room under it allows, a line of text below.
      const LauncherImage& art = keys_page ? keyboard_art
                                 : UsesPlayStationArt(controller_tester.gamepad) ? playstation_art
                                                                                 : pad_art;
      const ImVec2 art_size = keys_page ? KEYBOARD_ART_SIZE : PAD_ART_SIZE;
      const float column_width = ImGui::GetContentRegionAvail().x;
      const float note_height = ImGui::GetTextLineHeightWithSpacing() * 1.6f;
      const float top = ImGui::GetCursorScreenPos().y + 10.0f * scale;
      const float room = controls_bottom - top - note_height;
      const float art_width = std::floor(
          std::max(60.0f * scale, std::min(column_width, room * art_size.x / art_size.y)));
      const float art_height = art_width * art_size.y / art_size.x;
      // In the middle of the room it has, across and down.
      const ImVec2 art_at(ImGui::GetCursorScreenPos().x + std::floor((column_width - art_width) * 0.5f),
                          std::floor(top + std::max(0.0f, room - art_height) * 0.5f));
      if (art.texture)
      {
        if (keys_page)
          DrawKeyboardArt(controller_tester, art, art_at, art_width, marked_input, fonts.bold,
                          scale);
        else
          DrawPadArt(controller_tester, art, UsesPlayStationArt(controller_tester.gamepad),
                     art_at, art_width, marked_input, scale);
      }
      ImGui::SetCursorScreenPos(ImVec2(ImGui::GetCursorScreenPos().x, top + room));
      // What the last change did (for a few seconds), or how the page works.
      std::string note;
      ImVec4 note_colour = ImGui::GetStyle().Colors[ImGuiCol_TextDisabled];
      if (controls_now - controls_change_at < 6.0)
      {
        note = controls_change.Text();
        note_colour = LAUNCHER_ACCENT;
      }
      else if (!controller_profile_exists)
      {
        note = Format(Tr("%s is created the first time you play."),
                      std::string(CONTROLLER_PROFILE_NAME).c_str());
      }
      else if (!keys_page && !controller_tester.gamepad)
      {
        note = Tr("Connect the controller to change its buttons.");
      }
      else
      {
        note = keys_page ? Tr("Choose a row to change its key. Pressed keys light up.")
                         : Tr("Choose a row to change its button. Pressed buttons light up.");
      }
      const std::string note_line = FitTextToWidth(ImGui::GetFont(), ImGui::GetFontSize() * 0.85f,
                                                   note, column_width);
      const float note_width =
          ImGui::GetFont()->CalcTextSizeA(ImGui::GetFontSize() * 0.85f, FLT_MAX, 0.0f,
                                          note_line.c_str()).x;
      ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (column_width - note_width) * 0.5f));
      ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.85f);
      ImGui::TextColored(note_colour, "%s", note_line.c_str());
      ImGui::PopFont();
    }
    if (controls_columns)
      NextPageColumn();
    {
      // The list: the buttons, then the stick's, the C-stick's and the
      // D-pad's directions; it scrolls when it doesn't fit. Under it, RESET
      // TO DEFAULT.
      const float list_width = ImGui::GetContentRegionAvail().x;
      const float reset_height = std::round(ImGui::GetFrameHeight() * 0.8f);
      const float list_height =
          std::max(80.0f * scale, controls_bottom - ImGui::GetCursorScreenPos().y - reset_height -
                                      ImGui::GetStyle().ItemSpacing.y * 2.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 6.0f * scale);
      ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ImGui::GetStyle().ItemSpacing.x, 2.0f * scale));
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
      ImGui::BeginChild("##controls_list", ImVec2(list_width, list_height),
                        ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_NoBackground);
      const float row_width = ImGui::GetContentRegionAvail().x;
      float label_width = 0.0f;
      for (const RemapRow& row : REMAP_ROWS)
      {
        if (row.group == 0)
          label_width = std::max(label_width, fonts.bold->CalcTextSizeA(ImGui::GetFontSize(), FLT_MAX,
                                                                         0.0f, row.label)
                                                  .x);
      }
      const float inputs_at = 14.0f * scale + label_width + 26.0f * scale;
      const auto heading = [&](const char* text) {
        ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * 0.78f);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 14.0f * scale);
        ImGui::TextDisabled("%s", text);
        ImGui::PopFont();
      };
      // The buttons, then the stick, the C-stick and the D-pad, each under
      // its heading.
      constexpr std::array<const char*, 4> group_headings = {
          nullptr, MODERNGEKKO_UI_TEXT("MOVEMENT"), MODERNGEKKO_UI_TEXT("C-STICK"),
          MODERNGEKKO_UI_TEXT("D-PAD")};
      for (int group = 0; group < static_cast<int>(group_headings.size()); ++group)
      {
        if (std::ranges::none_of(REMAP_ROWS, [&](const RemapRow& row) { return row.group == group; }))
          continue;
        if (group > 0)
          ImGui::Spacing();
        heading(group == 0 ? (keys_page ? Tr("KEYS") : Tr("BUTTONS"))
                           : Tr(group_headings[static_cast<std::size_t>(group)]));
        for (std::size_t row_index = 0; row_index < REMAP_ROWS.size(); ++row_index)
        {
          if (REMAP_ROWS[row_index].group == group)
            remap_row(row_index, row_width, inputs_at);
        }
      }
      ImGui::EndChild();
      ImGui::PopStyleVar(3);
      // Back to the generated profile: one press asks, a second one (within
      // three seconds) does it.
      const bool reset_armed = controls_now < controls_reset_armed_until;
      ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 14.0f * scale);
#ifdef MODERNGEKKO_GAMECUBE_CONTROLLERS
      ImGui::BeginDisabled(input_capture.active);
#else
      ImGui::BeginDisabled(input_capture.active || controller_index < 0);
#endif
      if (arcade::SlantButton("##controls_reset",
                              reset_armed ? Tr("PRESS AGAIN TO RESET") : Tr("RESET TO DEFAULT"),
                              fonts.bold, reset_height, scale, reset_armed))
      {
        if (!reset_armed)
        {
          controls_reset_armed_until = controls_now + 3.0;
        }
        else
        {
          controls_reset_armed_until = 0.0;
          bool reset = false;
#ifdef MODERNGEKKO_GAMECUBE_CONTROLLERS
          if (controller_index < 0)
            reset = select_keyboard_only();
          else
#endif
            reset = select_controller(controller_index);
          if (reset)
          {
            controls_change = {MODERNGEKKO_UI_TEXT("Buttons back to default")};
            controls_change_at = controls_now;
          }
        }
      }
      ImGui::EndDisabled();
    }
    if (controls_columns)
      EndPageColumns();
    // The wait after CHANGE: the button or key pressed goes into the profile.
    if (input_capture.active)
    {
      moderngekko::frontend::controls::BindingTerm input;
      InputSource source;
#ifdef MODERNGEKKO_GAMECUBE_CONTROLLERS
      const std::string_view capture_keyboard = keyboard_device;
#else
      const std::string_view capture_keyboard;
#endif
      const std::size_t row_index = input_capture.row;
      if (PollCapture(input_capture, controller_tester.gamepad, capture_keyboard, controls_now,
                      &input, &source) == CaptureEvent::Pressed)
      {
        const std::vector<moderngekko::frontend::controls::ButtonKeys> buttons =
            RemapButtonKeys();
        std::string error;
        const auto changed = moderngekko::frontend::controls::ChangeButtonInFile(
            controller_profile, CONTROLLER_PROFILE_SECTION, buttons, row_index, input, &error);
        if (!changed)
        {
          std::lock_guard lock(dialog.mutex);
          dialog.error = std::move(error);
        }
        else
        {
          const std::string name =
              source.IsKey() ? std::string(SDL_GetScancodeName(static_cast<SDL_Scancode>(source.key)))
                             : SourceName(controller_tester.gamepad, source);
          if (changed->swapped)
            controls_change = {MODERNGEKKO_UI_TEXT("%s and %s swapped"),
                               row_name(row_index), row_name(*changed->swapped)};
          else
            controls_change = {MODERNGEKKO_UI_TEXT("%s now answers to %s"),
                               row_name(row_index), name};
          controls_change_at = controls_now;
          std::cout << "controls: " << row_name(row_index) << " = "
                    << moderngekko::frontend::controls::JoinBinding({input}) << '\n';
          controller_tester.loaded = false;  // read again next frame
        }
      }
      // A gamepad's button may still be held: it moves nothing until let go.
      if (!input_capture.active)
        pad_waits_for_release = true;
    }
    }
      if (current_page == LauncherPage::GameFiles)
      {
    arcade::PageTitle(Tr("Game Files"), fonts.bold, scale);
    ImGui::Spacing();
    // The game and its disc image on the left, the complete save on the
    // right when the build brings one.
#ifdef MODERNGEKKO_REQUIRED_DISC_ID
    const bool files_columns = has_complete_save && BeginPageColumns("##files_columns");
#else
    const bool files_columns = false;
#endif
    if (moderngekko::frontend::PlaysSeveralGames())
    {
      // Each game of the build: ready with its folder, or not extracted yet.
      // The disc image below is either one; the launcher sees which.
      BeginSection("##files_installed", Tr("INSTALLED GAMES"));
      for (std::size_t i = 0; i < game_slots.size(); ++i)
      {
        const GameSlot& slot = game_slots[i];
        if (i > 0)
          ImGui::Spacing();
        ImGui::PushFont(fonts.bold, 0.0f);
        ImGui::TextUnformatted(slot.game.title.c_str());
        ImGui::PopFont();
        const std::string state =
            slot.metadata ? Format(Tr("GAME READY \xC2\xB7 %s"), slot.game.disc_id.c_str())
                          : Format(Tr("NOT INSTALLED \xC2\xB7 %s"), slot.game.disc_id.c_str());
        DrawStatusPill(state.c_str(),
                       slot.metadata ? LAUNCHER_ACCENT : ImVec4(1.0f, 0.75f, 0.3f, 1.0f), scale,
                       false);
        ImGui::PushTextWrapPos(0.0f);
        if (slot.metadata)
          ImGui::TextDisabled("%s", PathText(slot.root).c_str());
        else
          ImGui::TextDisabled("%s", Tr("Select its disc image below and extract it."));
        ImGui::PopTextWrapPos();
      }
      EndSection();
    }
    else
    {
    BeginSection("##files_installed", Tr("INSTALLED GAME"));
    if (current_metadata)
    {
      const std::string ready = Format(Tr("GAME READY \xC2\xB7 %s"),
                                       current_metadata.metadata->disc_id.c_str());
      DrawStatusPill(ready.c_str(), LAUNCHER_ACCENT, scale, false);
      ImGui::Spacing();
      ImGui::TextUnformatted(current_metadata.metadata->game_name.c_str());
      ImGui::PushTextWrapPos(0.0f);
      ImGui::TextDisabled("%s", PathText(current_game).c_str());
      ImGui::PopTextWrapPos();
    }
    else
    {
      DrawStatusPill(Tr("NOT INSTALLED"), ImVec4(1.0f, 0.75f, 0.3f, 1.0f), scale, false);
      ImGui::Spacing();
      ImGui::TextDisabled("%s", Tr("Select a disc image below and extract it."));
    }
    EndSection();
    }
    BeginSection("##files_image", Tr("DISC IMAGE"));
    if (selected_image)
      ImGui::TextWrapped("%s", PathText(*selected_image).c_str());
    else
      ImGui::TextDisabled("%s", Tr("No ISO, WBFS, or RVZ selected"));
    ImGui::Spacing();
    if (!extraction.running)
    {
      if (ImGui::Button(Tr("Browse for ISO / WBFS / RVZ")))
      {
        // Static: SDL reads the filters until the dialog closes. Tr() returns
        // texts that live as long as the program.
        static SDL_DialogFileFilter filters[] = {
            {"", "iso;wbfs;rvz"}, {"ISO", "iso"}, {"WBFS", "wbfs"}, {"RVZ", "rvz"}};
        filters[0].name = Tr("Disc images");
        const std::string documents = PathText(DocumentsDirectory());
        SDL_ShowOpenFileDialog(FileDialogCallback, &dialog, window, filters,
                               static_cast<int>(std::size(filters)), documents.c_str(), false);
      }
      ImGui::SetItemTooltip("%s", Tr("Use your own copy of the game as an ISO, WBFS or RVZ image. It is "
                                     "extracted once and reused afterwards."));
      if (selected_image)
      {
        ImGui::SameLine();
        if (ImGui::Button(Tr("Extract Game")))
        {
          extraction.completed = 0;
          extraction.total = 1;
          extraction.running = true;
          {
            std::lock_guard lock(extraction.mutex);
            extraction.error.clear();
            extraction.finished_game.reset();
          }
          const fs::path image = *selected_image;
          extraction_thread = std::jthread([image, user_directory, release_directory, &extraction]
                                           {
                                             ExtractDisc(image, user_directory,
                                                         release_directory, &extraction);
                                           });
        }
      }
    }
    else
    {
      const float progress =
          std::min(1.0f, static_cast<float>(extraction.completed.load()) / extraction.total.load());
      ImGui::ProgressBar(progress, ImVec2(-1, 0));
    }
    {
      std::lock_guard lock(extraction.mutex);
      if (!extraction.status.empty())
        ImGui::TextWrapped("%s", extraction.status.c_str());
      if (!extraction.error.empty())
        ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.3f, 1.0f), "%s", extraction.error.c_str());
    }
    EndSection();
#ifdef MODERNGEKKO_REQUIRED_DISC_ID
    if (has_complete_save)
    {
      if (files_columns)
        NextPageColumn();
      BeginSection("##files_complete_save", Tr("COMPLETE SAVE"));
      if (save_checked_at == 0 || SDL_GetTicks() - save_checked_at >= 1000)
      {
        for (CompleteSave& save : complete_saves)
        {
          save.game_save_exists =
              save.gamecube ?
                  moderngekko::frontend::HasGameCubeSave(save.complete_folder, save.save_folder) :
                  moderngekko::frontend::HasGameSave(save.save_folder);
          save.latest_backup = moderngekko::frontend::LatestSaveBackup(save.backups);
        }
        save_checked_at = std::max<Uint64>(SDL_GetTicks(), 1);
      }
      ImGui::PushTextWrapPos(0.0f);
      ImGui::TextUnformatted(Tr("The whole game completed, with everything unlocked. Your own "
                                "save is kept, and Restore my save brings it back."));
      ImGui::PopTextWrapPos();
      // Both ask first: one replaces the player's progress, the other the
      // complete save.
      const auto confirm = [&](const char* id, const char* heading, const char* body,
                               const char* action) {
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
                                ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(460 * scale, 0.0f));
        bool confirmed = false;
        if (ImGui::BeginPopupModal(id, nullptr,
                                   ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoTitleBar))
        {
          ImGui::PushFont(fonts.bold, 0.0f);
          ImGui::TextUnformatted(heading);
          ImGui::PopFont();
          ImGui::Spacing();
          ImGui::PushTextWrapPos(0.0f);
          ImGui::TextUnformatted(body);
          ImGui::PopTextWrapPos();
          ImGui::Spacing();
          if (ImGui::Button(action))
          {
            confirmed = true;
            ImGui::CloseCurrentPopup();
          }
          ImGui::SameLine();
          if (ImGui::Button(Tr("Cancel")) || popup_cancel)
            ImGui::CloseCurrentPopup();
          ImGui::EndPopup();
        }
        return confirmed;
      };
      // Each game's, under its name when the build plays more than one.
      for (CompleteSave& save : complete_saves)
      {
        ImGui::PushID(save.disc_id.c_str());
        ImGui::Spacing();
        if (moderngekko::frontend::PlaysSeveralGames())
        {
          ImGui::PushFont(fonts.bold, 0.0f);
          ImGui::TextUnformatted(save.title.c_str());
          ImGui::PopFont();
        }
        if (!save.game_save_exists)
        {
          ImGui::PushTextWrapPos(0.0f);
          ImGui::TextDisabled("%s",
                              Tr("Play once, until the game makes its save, then come back."));
          ImGui::PopTextWrapPos();
        }
        ImGui::BeginDisabled(!save.game_save_exists);
        if (ImGui::Button(Tr("Install complete save")))
          ImGui::OpenPopup("##install_complete_save");
        ImGui::EndDisabled();
        if (save.latest_backup)
        {
          ImGui::SameLine();
          if (ImGui::Button(Tr("Restore my save")))
            ImGui::OpenPopup("##restore_save");
        }
        if (save.message)
        {
          const std::string text = Format(Tr(save.message), save.message_detail.c_str());
          ImGui::PushTextWrapPos(0.0f);
          if (save.message_error)
            ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.3f, 1.0f), "%s", text.c_str());
          else
            ImGui::TextDisabled("%s", text.c_str());
          ImGui::PopTextWrapPos();
        }
        if (confirm("##install_complete_save", Tr("Install the complete save?"),
                    Tr("Your progress is replaced by the complete save. A copy of your save is "
                       "kept first, and Restore my save brings it back."),
                    Tr("Install")))
        {
          const SDL_Time now_ns = [] {
            SDL_Time now = 0;
            SDL_GetCurrentTime(&now);
            return now;
          }();
          SDL_DateTime now{};
          SDL_TimeToDateTime(now_ns, &now, true);
          char stamp[32];
          std::snprintf(stamp, sizeof(stamp), "%04d-%02d-%02d_%02d-%02d-%02d", now.year,
                        now.month, now.day, now.hour, now.minute, now.second);
          const moderngekko::frontend::SaveResult result =
              save.gamecube ?
                  moderngekko::frontend::InstallCompleteGameCubeSave(
                      save.complete_folder, save.save_folder, save.backups, stamp) :
                  moderngekko::frontend::InstallCompleteSave(save.complete_folder,
                                                             save.save_folder, save.backups,
                                                             stamp);
          save.message_error = !result;
          switch (result.error)
          {
          case moderngekko::frontend::SaveError::None:
            save.message =
                MODERNGEKKO_UI_TEXT("Complete save installed. Your own save is kept in %s.");
            save.message_detail = PathText(result.backup);
            break;
          case moderngekko::frontend::SaveError::Backup:
            save.message =
                MODERNGEKKO_UI_TEXT("Your save couldn't be copied, so nothing changed: %s");
            save.message_detail = result.detail;
            break;
          default:
            save.message = MODERNGEKKO_UI_TEXT("Couldn't write the save: %s");
            save.message_detail = result.detail;
            break;
          }
          save_checked_at = 0;
        }
        if (confirm("##restore_save", Tr("Bring your save back?"),
                    Tr("Your save from before the complete save comes back, in place of the "
                       "current one."),
                    Tr("Restore")) &&
            save.latest_backup)
        {
          const moderngekko::frontend::SaveResult result =
              save.gamecube ?
                  moderngekko::frontend::RestoreGameCubeSaveBackup(*save.latest_backup,
                                                                   save.save_folder) :
                  moderngekko::frontend::RestoreSaveBackup(*save.latest_backup,
                                                           save.save_folder);
          save.message_error = !result;
          save.message = result ? MODERNGEKKO_UI_TEXT("Your save is back.") :
                                  MODERNGEKKO_UI_TEXT("Couldn't write the save: %s");
          save.message_detail = result.detail;
          save_checked_at = 0;
        }
        ImGui::PopID();
      }
      EndSection();
    }
#endif
    if (files_columns)
      EndPageColumns();
    }
      if (current_page == LauncherPage::Mods)
      {
    // The title, and at the right of its line EXPANSIONS · PLANNED, which
    // says what they will be while the mouse is on it.
    arcade::PageTitle(Tr("Mods & expansions"), fonts.bold, scale);
    ImGui::SameLine();
    {
      const std::string planned =
          std::string(Tr("EXPANSIONS")) + "  \xC2\xB7  " + Tr("PLANNED");
      DrawStatusPill(planned.c_str(), LAUNCHER_ACCENT, scale, true);
      if (ImGui::BeginItemTooltip())
      {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 24.0f);
        ImGui::TextUnformatted(Tr("Story campaigns, characters, tracks and more, made by the "
                                  "community, without changing the original game files."));
        ImGui::TextDisabled("%s", Tr("A long-term goal of the project."));
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
      }
    }
    // Two panes as tall as the page has left, so the page itself never
    // scrolls (each pane does, inside): the list of mods on the left, the
    // one chosen on the right, with its picture. Nothing in them is sized
    // by what is under it, so nothing moves from one frame to the next.
    const ImGuiStyle& style = ImGui::GetStyle();
    const ImVec2 mods_area(ImGui::GetContentRegionAvail().x,
                           std::max(1.0f, std::floor(ImGui::GetContentRegionAvail().y) - 1.0f));
    const float panes_gap = std::round(22.0f * scale);
    const float list_width = std::floor((mods_area.x - panes_gap) * 0.40f);
    const float details_width = std::max(1.0f, mods_area.x - panes_gap - list_width);
    const bool no_mods = file_mods.empty() && installed_mods.empty();

    // On: it is used the next time its game starts (config.ini's [Mods],
    // saved at once).
    const auto set_mod_on = [&](const std::string& id, bool on) {
      const std::vector<std::string> previous = config.mods;
      std::erase(config.mods, id);
      if (on)
        config.mods.push_back(id);
      config.resolution = resolutions[resolution_index].text;
      config.fps_counter = fps_counter;
      config.controller = selected_controller;
      std::string error;
      if (!moderngekko::frontend::SaveConfig(user_directory, config, &error))
      {
        config.mods = previous;
        std::lock_guard lock(dialog.mutex);
        dialog.error = std::move(error);
      }
      summary_stale = true;
    };

    ImGui::BeginChild("##mods_list", ImVec2(list_width, mods_area.y), ImGuiChildFlags_NavFlattened,
                      ImGuiWindowFlags_NoBackground);
    BeginSection("##mods_installed", Tr("INSTALLED MODS"));
    if (no_mods)
    {
      ImGui::PushTextWrapPos(0.0f);
      ImGui::TextUnformatted(Tr("No mods installed yet."));
      ImGui::TextDisabled("%s", Tr("Mods change the game or add to it when it starts, without "
                                   "touching your copy of it."));
      ImGui::PopTextWrapPos();
    }
    // Every file mod in one list, whichever game it is for (its description
    // says): its name and its switch, the whole row the switch. The one the
    // mouse or the controller is on shows on the right; it stays there,
    // its name in green, when they leave the list.
    const float switch_room = std::round(ImGui::GetFrameHeight() * 0.8f) * 1.9f + 14.0f * scale;
    for (const moderngekko::frontend::FileMod& mod : file_mods)
    {
      bool on = std::ranges::find(config.mods, mod.id) != config.mods.end();
      const bool chosen = mod.id == selected_mod;
      const std::string label =
          FitTextToWidth(ImGui::GetFont(), ImGui::GetFontSize(), mod.name,
                         ImGui::GetContentRegionAvail().x - switch_room) +
          "##mod_" + mod.id;
      if (chosen)
        ImGui::PushStyleColor(ImGuiCol_Text, arcade::CHART);
      if (arcade::Switch(label.c_str(), &on))
        set_mod_on(mod.id, on);
      if (chosen)
        ImGui::PopStyleColor();
      if (ImGui::IsItemHovered() || ImGui::IsItemFocused())
        selected_mod = mod.id;
    }
    // Code mods: always loaded, no switch.
    if (!installed_mods.empty())
    {
      ImGui::Spacing();
      ImGui::TextDisabled("%s", Tr("Code mods (.mgm), always loaded"));
      for (const fs::path& mod : installed_mods)
      {
        ImGui::Bullet();
        ImGui::SameLine();
        ImGui::TextUnformatted(moderngekko::frontend::ModPackageName(mod).c_str());
        ImGui::SetItemTooltip("%s", moderngekko::frontend::PathText(mod).c_str());
      }
    }
    // Folders that look like mods but can't be used, and why.
    if (!file_mod_problems.empty())
      ImGui::Spacing();
    for (const moderngekko::frontend::FileModProblem& problem : file_mod_problems)
    {
      ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.75f, 0.3f, 1.0f));
      WrappedText(
          Format(Tr("%s can't be used: %s"), problem.folder.c_str(), Tr(problem.why)));
      ImGui::PopStyleColor();
    }
    EndSection();
    // The Mods folder (where it is shows on the button), and Refresh for a
    // mod copied in while the page is open.
    if (ImGui::Button(Tr("Open folder")))
      OpenFolder(user_directory / "Mods");
    ImGui::SetItemTooltip("%s", moderngekko::frontend::PathText(user_directory / "Mods").c_str());
    ImGui::SameLine();
    if (ImGui::Button(Tr("Refresh")))
      open_mods_page();
    ImGui::EndChild();

    ImGui::SameLine(0.0f, panes_gap);
    ImGui::BeginChild("##mod_details", ImVec2(details_width, mods_area.y), ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoBackground);
    if (pad_scroll != 0.0f)
      ImGui::SetScrollY(ImGui::GetScrollY() + pad_scroll);
    // As wide as the pane less its scroll bar, whether it shows or not, so
    // the text wraps the same either way.
    const float details_inner = std::max(1.0f, std::floor(details_width - style.ScrollbarSize - 2.0f));
    const moderngekko::frontend::FileMod* shown_mod = nullptr;
    for (const moderngekko::frontend::FileMod& mod : file_mods)
    {
      if (mod.id == selected_mod)
        shown_mod = &mod;
    }
    if (!shown_mod && !file_mods.empty())
    {
      shown_mod = &file_mods.front();
      selected_mod = shown_mod->id;
    }
    // The mod's picture (preview.png or .jpg in its folder), else the
    // page's own (MODERNGEKKO_LAUNCHER_MODS_ART): as wide as the pane, at
    // most half of its height.
    const LauncherImage* picture = &mods_art;
    if (shown_mod && !shown_mod->preview.empty())
    {
      std::error_code ec;
      const auto date = fs::last_write_time(shown_mod->preview, ec).time_since_epoch().count();
      const std::string key =
          moderngekko::frontend::PathText(shown_mod->preview) + "|" + std::to_string(date);
      auto [entry, added] = mod_pictures.try_emplace(key);
      if (added)
        entry->second = load_mod_picture(shown_mod->preview);
      if (entry->second.texture)
        picture = &entry->second;
    }
    if (picture->texture && picture->aspect > 0.0f)
    {
      float picture_width = details_inner;
      float picture_height = std::floor(picture_width * picture->aspect);
      const float tallest = std::floor(mods_area.y * 0.5f);
      if (picture_height > tallest)
      {
        picture_height = tallest;
        picture_width = std::floor(picture_height / picture->aspect);
      }
      const ImVec2 at = ImGui::GetCursorScreenPos();
      ImGui::GetWindowDrawList()->AddImageRounded(
          ImTextureRef(static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(picture->texture))),
          at, ImVec2(at.x + picture_width, at.y + picture_height), ImVec2(0.0f, 0.0f),
          ImVec2(1.0f, 1.0f), IM_COL32_WHITE, 10.0f * scale);
      ImGui::Dummy(ImVec2(picture_width, picture_height));
      ImGui::Dummy(ImVec2(0.0f, 4.0f * scale));
    }
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + details_inner);
    if (shown_mod)
    {
      const moderngekko::frontend::Language language =
          moderngekko::frontend::ActiveLanguage().load();
      // A text of mod.ini in the launcher's language, or else in English
      // (also for Japanese the font can't draw, FontDrawsAll).
      const auto in_language = [&](const std::string& english, const std::string& spanish,
                                   const std::string& japanese) -> const std::string& {
        if (language == moderngekko::frontend::Language::Spanish && !spanish.empty())
          return spanish;
        if (language == moderngekko::frontend::Language::Japanese && !japanese.empty() &&
            FontDrawsAll(ImGui::GetFont(), japanese))
          return japanese;
        return english;
      };
      ImGui::PushFont(fonts.bold, style.FontSizeBase * 1.3f);
      ImGui::TextUnformatted(shown_mod->name.c_str());
      ImGui::PopFont();
      // Its version, author and game, and what kind of changes it carries.
      std::string details = shown_mod->version;
      const auto add_detail = [&](const std::string& part) {
        if (!part.empty())
          details += (details.empty() ? "" : "  \xC2\xB7  ") + part;
      };
      add_detail(shown_mod->author);
      const auto& games = moderngekko::frontend::KnownGames();
      const auto known =
          std::ranges::find(games, shown_mod->game, &moderngekko::frontend::KnownGame::disc_id);
      add_detail(known != games.end() ? known->title : shown_mod->game);
      if (shown_mod->has_textures)
        add_detail(Tr("Textures"));
      if (shown_mod->has_patches)
        add_detail(Tr("Data patches"));
      ImGui::TextDisabled("%s", details.c_str());
      const std::string& description = in_language(
          shown_mod->description, shown_mod->description_es, shown_mod->description_ja);
      if (!description.empty())
      {
        ImGui::Spacing();
        ImGui::TextUnformatted(description.c_str());
      }
      const std::string& changes =
          in_language(shown_mod->changes, shown_mod->changes_es, shown_mod->changes_ja);
      if (!changes.empty())
      {
        ImGui::Spacing();
        ImGui::PushFont(nullptr, style.FontSizeBase * 0.78f);
        ImGui::TextDisabled("%s", Tr("IN THIS VERSION"));
        ImGui::PopFont();
        ImGui::TextUnformatted(changes.c_str());
      }
      ImGui::Spacing();
      if (!shown_mod->license.empty())
        ImGui::TextDisabled("%s", Format(Tr("License: %s"), shown_mod->license.c_str()).c_str());
      ImGui::TextDisabled("%s", moderngekko::frontend::PathText(shown_mod->folder).c_str());
    }
    else if (no_mods)
    {
      // How to add one: only while there are none.
      DimWrappedText(Tr("Each mod is a folder in this one, with a mod.ini and a files folder, a "
                        "textures folder, a patches.ini or several of them; the README says how to "
                        "make one. In Netplay, every player needs the same mods on, except texture "
                        "packs."));
      ImGui::TextUnformatted(moderngekko::frontend::PathText(user_directory / "Mods").c_str());
    }
    ImGui::PopTextWrapPos();
    ImGui::EndChild();
      }
      if (current_page == LauncherPage::Screenshots)
        show_screenshots();
      if (current_page == LauncherPage::Credits)
      {
#if defined(MODERNGEKKO_FRONTEND_VERSION) && defined(MODERNGEKKO_UPDATE_REPOSITORY)
        DrawCreditsPage(fonts.bold, credits_thanks, [&] {
          const bool previous = config.check_for_updates;
          if (!DrawVersionSection(update_check, config.check_for_updates, fonts.bold))
            return;
          config.resolution = resolutions[resolution_index].text;
          config.fps_counter = fps_counter;
          config.controller = selected_controller;
          std::string error;
          if (!moderngekko::frontend::SaveConfig(user_directory, config, &error))
          {
            config.check_for_updates = previous;
            std::lock_guard lock(dialog.mutex);
            dialog.error = std::move(error);
          }
        });
#else
        DrawCreditsPage(fonts.bold, credits_thanks);
#endif
      }
    }
    ImGui::EndChild();
    ImDrawList* window_list = ImGui::GetWindowDrawList();
    // The page's glass switches on like an old TV when it opens.
    if (!scene_play)
      page_switch_on.Draw(ImGui::GetForegroundDrawList(), card_min, card_max, card_rounding,
                          frame_time, scale);
    else
      page_switch_off.Draw(ImGui::GetForegroundDrawList(), card_rounding, frame_time, scale);
    last_card_min = card_min;
    last_card_max = card_max;
    last_page_on_glass = !scene_play;
    if (!footer_error.empty())
    {
      const float width = window_size.x - margin * 2.0f;
      const std::string shown = FitTextToWidth(ImGui::GetFont(), ImGui::GetFontSize(), footer_error,
                                               width - 24.0f * scale);
      const ImVec2 box(ImGui::CalcTextSize(shown.c_str()).x + 24.0f * scale,
                       error_height - 4.0f * scale);
      const ImVec2 min(std::round(window_origin.x + (window_size.x - box.x) * 0.5f),
                       window_origin.y + carousel_top - error_height);
      arcade::Glass(window_list, min, ImVec2(min.x + box.x, min.y + box.y), box.y * 0.5f, scale,
                    0.6f);
      window_list->AddText(ImVec2(min.x + 12.0f * scale,
                                  min.y + (box.y - ImGui::GetTextLineHeight()) * 0.5f),
                           ImGui::GetColorU32(ImVec4(1.0f, 0.42f, 0.36f, 1.0f)), shown.c_str());
      ImGui::SetCursorScreenPos(min);
      ImGui::Dummy(box);
      if (shown != footer_error)
        ImGui::SetItemTooltip("%s", footer_error.c_str());
    }

    // The music playing, small in the top left corner (Resources/title/
    // music.txt): NOW PLAYING and its name on a flat nearly black pill, its
    // name running right to left through a window, like a ticker. Only on
    // PLAY, over the scene: it fades out (0.25 s) while a page is open, and
    // back in on PLAY.
    {
      const bool wanted = scene_play && has_music && config.music_volume > 0 &&
                          !credits_thanks.music.empty();
      const float step = static_cast<float>(
          std::clamp(frame_time - now_playing_at, 0.0, 0.1) / 0.25);
      now_playing_at = frame_time;
      now_playing_shown = std::clamp(now_playing_shown + (wanted ? step : -step), 0.0f, 1.0f);
    }
    if (now_playing_shown > 0.0f && !credits_thanks.music.empty())
    {
      const float alpha = now_playing_shown * now_playing_shown * (3.0f - 2.0f * now_playing_shown);
      const std::string label = Tr("NOW PLAYING");
      const float label_size = std::round(11.5f * scale);
      const float text_size = std::round(13.0f * scale);
      const ImVec2 label_extent = arcade::TextSize(fonts.bold, label_size, label.c_str());
      const ImVec2 text_extent =
          arcade::TextSize(ImGui::GetFont(), text_size, credits_thanks.music.c_str());
      const float pad = 11.0f * scale;
      const float gap = 8.0f * scale;
      const float height = std::round(24.0f * scale);
      // The name's window, 190 wide (scaled).
      const float box = std::round(190.0f * scale);
      const ImVec2 at(std::round(window_origin.x + margin * 0.6f),
                      std::round(window_origin.y + margin * 0.6f));
      const float width = pad + label_extent.x + gap + box + pad;
      window_list->AddRectFilled(at, ImVec2(at.x + width, at.y + height),
                                 arcade::Colour(arcade::INK, 0.78f * alpha), height * 0.5f);
      window_list->AddText(fonts.bold, label_size,
                           ImVec2(at.x + pad, std::floor(at.y + (height - label_extent.y) * 0.5f)),
                           arcade::Colour(arcade::CHART, alpha), label.c_str());
      const float box_x = at.x + pad + label_extent.x + gap;
      const float text_y = std::floor(at.y + (height - text_extent.y) * 0.5f);
      const ImU32 text_colour = arcade::Colour(arcade::WHITE, 0.92f * alpha);
      {
        // Right to left at 32 pixels a second (scaled), one copy after
        // another with a gap, so it never stops; its ends fade into the pill.
        const float spacing = std::round(36.0f * scale);
        const float lap = text_extent.x + spacing;
        const float offset =
            std::fmod(static_cast<float>(frame_time) * 32.0f * scale, lap);
        window_list->PushClipRect(ImVec2(box_x, at.y), ImVec2(box_x + box, at.y + height), true);
        const int first_vertex = window_list->VtxBuffer.Size;
        for (float x = box_x - offset; x < box_x + box; x += lap)
          window_list->AddText(ImGui::GetFont(), text_size, ImVec2(std::floor(x), text_y),
                               text_colour, credits_thanks.music.c_str());
        // The letters fade out over the window's last 14 pixels (scaled) at
        // each end.
        const float fade = 14.0f * scale;
        for (int i = first_vertex; i < window_list->VtxBuffer.Size; ++i)
        {
          ImDrawVert& vertex = window_list->VtxBuffer[i];
          const float edge = std::clamp(
              std::min(vertex.pos.x - box_x, box_x + box - vertex.pos.x) / fade, 0.0f, 1.0f);
          const ImU32 vertex_alpha = (vertex.col >> IM_COL32_A_SHIFT) & 0xFF;
          vertex.col = (vertex.col & ~IM_COL32_A_MASK) |
                       (static_cast<ImU32>(static_cast<float>(vertex_alpha) * edge + 0.5f)
                        << IM_COL32_A_SHIFT);
        }
        window_list->PopClipRect();
      }
    }

#if defined(MODERNGEKKO_FRONTEND_VERSION) && defined(MODERNGEKKO_UPDATE_REPOSITORY)
    // A new version: a small glass chip in the top right corner.
    {
      const moderngekko::frontend::UpdateCheck::Status update = update_check.Get();
      if (update.state == moderngekko::frontend::UpdateCheck::State::Available)
      {
        const float notice_width =
            ImGui::CalcTextSize(
                Format(Tr("NEW VERSION \xC2\xB7 %s"), update.latest.c_str()).c_str())
                .x +
            20.0f * scale;
        const ImVec2 at(window_origin.x + window_size.x - margin - notice_width - 8.0f * scale,
                        window_origin.y + margin * 0.6f);
        arcade::Glass(window_list, ImVec2(at.x - 6.0f * scale, at.y - 4.0f * scale),
                      ImVec2(at.x + notice_width + 6.0f * scale,
                             at.y + ImGui::GetFrameHeight() + 4.0f * scale),
                      (ImGui::GetFrameHeight() + 8.0f * scale) * 0.5f, scale, 0.55f);
        ImGui::SetCursorScreenPos(at);
        DrawNewVersionNotice(update.latest, scale);
      }
    }
#endif

    // While the Controls page waits for a key, or looking at a screenshot,
    // what the buttons do: a small glass chip in the bottom right corner.
    if (capturing_input || viewer_was_open)
    {
      const bool keys_shown = last_input == LastInput::Keyboard;
      std::vector<FooterHint> hints;
      const FooterKey enter{Tr("Enter")};
      const FooterKey escape{"Esc"};
      if (keys_shown ||
          (last_input == LastInput::Pad && (io.BackendFlags & ImGuiBackendFlags_HasGamepad)))
      {
        // Waiting for a key: Escape cancels (any of the gamepad's buttons
        // would be taken as the new one, so none is shown).
        if (capturing_input)
        {
          if (keys_shown)
            hints = {{PadButton::East, std::nullopt, Tr("Cancel"), {escape}}};
        }
        else if (viewer_was_open)
          hints = {{PadButton::LeftShoulder, PadButton::RightShoulder, Tr("Newer / older"),
                    {{"", -1}, {"", 1}}},
                   {PadButton::East, std::nullopt, Tr("Go back"), {escape}}};
        else if (popup_was_open)
          hints = {{PadButton::South, std::nullopt, Tr("Accept"), {enter}},
                   {PadButton::East, std::nullopt, Tr("Go back"), {escape}}};
        else
          hints = {{PadButton::South, std::nullopt, Tr("Accept"), {enter}},
                   {PadButton::East, std::nullopt, Tr("Go back"), {escape}}};
      }
      if (!hints.empty())
      {
        const float line_height = ImGui::GetTextLineHeight();
        const float right = window_origin.x + window_size.x - margin - 12.0f * scale;
        const float hints_width = DrawFooterHints(hints, pad_style, keys_shown, fonts.bold,
                                                  ImVec2(0.0f, 0.0f), right, false);
        // Above the bar of pages.
        const ImVec2 line_min(right - hints_width, window_origin.y + window_size.y -
                                                       arcade::CarouselHeight(scale) -
                                                       16.0f * scale - line_height);
        arcade::Glass(window_list, ImVec2(line_min.x - 12.0f * scale, line_min.y - 7.0f * scale),
                      ImVec2(right + 12.0f * scale, line_min.y + line_height + 7.0f * scale),
                      (line_height + 14.0f * scale) * 0.5f, scale, 0.6f);
        DrawFooterHints(hints, pad_style, keys_shown, fonts.bold, line_min, right, true);
      }
    }

    // The bar of pages. B (or Escape) comes back to it, on the page shown; up
    // goes into the page.
    {
      std::vector<const char*> tab_labels;
      int shown_tab = 0;
      for (std::size_t i = 0; i < LAUNCHER_PAGES.size(); ++i)
      {
        tab_labels.push_back(Tr(LAUNCHER_PAGES[i].second));
        if (LAUNCHER_PAGES[i].first == current_page)
          shown_tab = static_cast<int>(i);
      }
      const bool tab_keys = last_input == LastInput::Keyboard ||
                            (io.BackendFlags & ImGuiBackendFlags_HasGamepad) == 0;
      bool tabs_focused = false;
      const int tab = arcade::Carousel(tab_labels, shown_tab, fonts.bold, window_origin.x,
                                       window_origin.x + window_size.x,
                                       window_origin.y + window_size.y, scale, pad_style,
                                       tab_keys, focus_sidebar, &tabs_focused);
      focus_sidebar = false;
      if (tab >= 0)
      {
        const LauncherPage page = LAUNCHER_PAGES[static_cast<std::size_t>(tab)].first;
        go_to_page(page);
      }
      sidebar_was_focused = tabs_focused;
    }
    // What B closes next frame, before it goes back to the bar of pages.
    popup_was_open =
        ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    item_was_active = ImGui::IsAnyItemActive();
    viewer_was_open = current_page == LauncherPage::Screenshots && screenshot_gallery &&
                      screenshot_gallery->Viewing();
    ImGui::End();

    // The game selection screen, over the whole window while it is open.
    if (game_select.IsOpen())
    {
      const ImGuiViewport* viewport = ImGui::GetMainViewport();
      const double now = static_cast<double>(SDL_GetTicksNS()) / 1e9;
      ImGui::SetNextWindowPos(viewport->Pos);
      ImGui::SetNextWindowSize(viewport->Size);
      ImGui::SetNextWindowFocus();
      ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
      ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
      ImGui::Begin("##game_select", nullptr,
                   ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                       ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground |
                       ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollWithMouse);
      // Left and right, the arrow keys or the D-pad or the stick; choose with
      // Enter, Space or A; back with Escape or B. A gamepad still held from
      // before moves nothing.
      const bool pads = !pad_waits_for_release;
      const auto pressed = [&](std::initializer_list<ImGuiKey> keys, bool repeat) {
        for (const ImGuiKey key : keys)
        {
          const bool is_pad = key >= ImGuiKey_GamepadStart && key <= ImGuiKey_GamepadRStickDown;
          if ((!is_pad || pads) && ImGui::IsKeyPressed(key, repeat))
            return true;
        }
        return false;
      };
      GameSelectInput input;
      input.left = pressed({ImGuiKey_LeftArrow, ImGuiKey_A, ImGuiKey_GamepadDpadLeft,
                            ImGuiKey_GamepadLStickLeft},
                           true);
      input.right = pressed({ImGuiKey_RightArrow, ImGuiKey_D, ImGuiKey_GamepadDpadRight,
                             ImGuiKey_GamepadLStickRight},
                            true);
      input.choose = pressed({ImGuiKey_Enter, ImGuiKey_KeypadEnter, ImGuiKey_Space,
                              ImGuiKey_GamepadFaceDown},
                             false);
      input.back = pressed({ImGuiKey_Escape, ImGuiKey_GamepadFaceRight}, false);
      input.mouse = io.MousePos;
      input.mouse_moved = io.MouseDelta.x != 0.0f || io.MouseDelta.y != 0.0f;
      input.clicked = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
      game_select.Place(viewport->Pos, viewport->Size);
      const GameSelectEvent event = game_select.Update(input, now);
      for (const moderngekko::frontend::SoundEffect* sound : game_select.TakeSounds())
        music.PlayEffect(*sound);
      GameSelectTexts texts;
      texts.title = Tr("SELECT YOUR GAME");
      texts.switch_games = Tr("Switch");
      texts.choose = Tr("Choose");
      texts.back = Tr("Go back");
      texts.enter_key = Tr("Enter");
      texts.not_installed = Tr("NOT INSTALLED");
      const bool japanese =
          moderngekko::frontend::ActiveLanguage() == moderngekko::frontend::Language::Japanese;
      texts.vertical_title = japanese;
      texts.small_hints = japanese;
      game_select.Draw(ImGui::GetWindowDrawList(), viewport->Pos, viewport->Size, now,
                       game_select_font, fonts.bold, texts, last_input != LastInput::Pad,
                       pad_style);
      ImGui::End();
      ImGui::PopStyleVar(2);
      if (event == GameSelectEvent::Chosen)
      {
        const GameSlot* slot = slot_of(game_select.Chosen() == GameSelectSide::Left ?
                                           game_select.Layout().left_game :
                                           game_select.Layout().right_game);
        if (slot && slot->metadata)
        {
          choose_game(*slot);
          summary_stale = true;
          if (ensure_controller())
          {
            launch_mode = LaunchMode::Solo;
            launch_from_black = true;
            done = true;
          }
        }
      }
      else if (event == GameSelectEvent::Closed)
      {
        // Back on the PLAY page, as it was; a gamepad's B still held moves
        // nothing there.
        pad_waits_for_release = true;
      }
    }

    // Why the game failed, once the launcher is back: a window of the
    // launcher's, as narrow as its other questions, over everything else.
    if (!session.process && !session_error.empty() && !fading &&
        !ImGui::IsPopupOpen("##session_error"))
      ImGui::OpenPopup("##session_error");
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing,
                            ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(460 * scale, 0.0f));
    if (ImGui::BeginPopupModal("##session_error", nullptr,
                               ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoTitleBar))
    {
      ImGui::PushFont(fonts.bold, 0.0f);
      ImGui::TextUnformatted(session_error_title.c_str());
      ImGui::PopFont();
      ImGui::Spacing();
      ImGui::PushTextWrapPos(0.0f);
      ImGui::TextUnformatted(session_error.c_str());
      ImGui::PopTextWrapPos();
      ImGui::Spacing();
      bool close = false;
      if (ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();
      if (ImGui::Button(Tr("OK")) || popup_cancel)
        close = true;
      // The details are in the log: its folder opens, for the player to
      // look at it or attach it to a report.
      if (!session_error_log.empty())
      {
        ImGui::SameLine();
        if (ImGui::Button(Tr("Open the log folder")))
          OpenFolder(session_error_log.parent_path());
      }
      if (close)
      {
        ImGui::CloseCurrentPopup();
        session_error.clear();
        session_error_log.clear();
        // The gamepad's A or B, still held, moves nothing behind it.
        pad_waits_for_release = true;
      }
      ImGui::EndPopup();
    }

    // The launcher going to black before the game, or coming back after.
    if (fading)
    {
      const ImGuiViewport* viewport = ImGui::GetMainViewport();
      const double now = static_cast<double>(SDL_GetTicksNS()) / 1e9;
      DrawLoadingScreen(ImGui::GetForegroundDrawList(), viewport->Pos, viewport->Size, transition,
                        now, loading_logo, scale, loading_text(now));
      // Or opening.
      DrawLauncherSplash(ImGui::GetForegroundDrawList(), viewport->Pos, viewport->Size, splash,
                         now, splash_art, scale, fonts.bold, MODERNGEKKO_FRONTEND_NAME,
                         splash_credit);
    }

    // A window over the pages that closed this frame (a popup, a selector's
    // list) switches off like an old TV where it was, instead of vanishing.
    // The unseen list of a selector's step (far off the window) doesn't count.
    {
      const ImGuiContext& context = *ImGui::GetCurrentContext();
      const ImGuiWindow* top = nullptr;
      bool last_still_open = false;
      for (const ImGuiPopupData& popup : context.OpenPopupStack)
      {
        if (!popup.Window || !popup.Window->Active || popup.Window->Pos.x < -5000.0f)
          continue;
        top = popup.Window;
        last_still_open = last_still_open || popup.Window->ID == last_popup_id;
      }
      const double popup_now = static_cast<double>(SDL_GetTicksNS()) / 1e9;
      if (last_popup_id != 0 && !last_still_open)
      {
        popup_switch_off.Start(popup_now, last_popup_min, last_popup_max);
        // A window closing sounds (Resources/title/close.wav); a selector's
        // list, closing as a value is chosen, doesn't.
        if (!last_popup_was_list && title_scene.CloseSound())
          music.PlayEffect(*title_scene.CloseSound());
      }
      last_popup_id = top ? top->ID : 0;
      last_popup_was_list = top && std::string_view(top->Name).starts_with("##Combo");
      if (top)
      {
        last_popup_min = top->Pos;
        last_popup_max = ImVec2(top->Pos.x + top->Size.x, top->Pos.y + top->Size.y);
      }
      popup_switch_off.Draw(ImGui::GetForegroundDrawList(), 14.0f * scale, popup_now, scale);
    }
    ImGui::Render();
    const Uint64 stats_draw_start = SDL_GetTicksNS();
    const double draw_now = static_cast<double>(SDL_GetTicksNS()) / 1e9;
    const std::optional<moderngekko::frontend::ui::launch_motion::Frame> launching =
        transition.Launch(draw_now);
    // The whole interface (not the black or the flash over it) coming in
    // after the title screen, or going as the launch starts: every vertex,
    // whatever colours it was drawn with.
    if (has_title)
    {
      const float interface_alpha =
          title_intro.Pages(draw_now) * (launching ? launching->pages : 1.0f);
      if (interface_alpha < 1.0f)
        FadeDrawData(ImGui::GetDrawData(), interface_alpha, ImGui::GetForegroundDrawList());
    }
    SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
    SDL_SetRenderDrawColor(renderer, 4, 9, 5, 255);  // ImGuiCol_WindowBg of the theme
    SDL_RenderClear(renderer);
    if (has_title && launching)
      title_scene.RenderLaunch(renderer, draw_now, *launching);
    else if (has_title)
      title_scene.Render(renderer, draw_now, title_intro.Move(draw_now));
    else
      RenderBackground(renderer, background, draw_now);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
    const Uint64 stats_present_start = SDL_GetTicksNS();
    SDL_RenderPresent(renderer);
    if (print_stats)
    {
      const Uint64 stats_end = SDL_GetTicksNS();
      ++frame_stats.frames;
      frame_stats.blur += stats_interface_start - stats_blur_start;
      frame_stats.interface += stats_draw_start - stats_interface_start;
      frame_stats.draw += stats_present_start - stats_draw_start;
      frame_stats.present += stats_end - stats_present_start;
      if (stats_end - frame_stats.since >= 5'000'000'000ULL && frame_stats.frames > 0)
      {
        const double frames = static_cast<double>(frame_stats.frames);
        const double seconds = static_cast<double>(stats_end - frame_stats.since) / 1e9;
        const auto ms = [&](Uint64 total) {
          return static_cast<double>(total) / 1e6 / frames;
        };
        std::cout << std::fixed << std::setprecision(2) << "launcher stats: "
                  << frames / seconds << " fps; per frame, ms: blur " << ms(frame_stats.blur)
                  << ", interface " << ms(frame_stats.interface) << ", drawing "
                  << ms(frame_stats.draw) << ", present " << ms(frame_stats.present) << '\n'
                  << std::defaultfloat;
        frame_stats = FrameStats{};
        frame_stats.since = stats_end;
      }
    }

    // PLAY, Host or Join was chosen this frame: the game starts, and the
    // launcher waits for it from the next frame (start_game).
    if (launch_mode != LaunchMode::None)
    {
      if (extraction_thread.joinable())
        extraction_thread.join();
      // The loading screen shows the title screen's logo, the same for every
      // game, on a soft light (its black would be lost on the black screen);
      // without a title screen, the game's logo as the game selection
      // screen has it.
      loading_logo = {};
      const LauncherImage& title_logo = title_scene.Logo();
      const TitleScene::SceneLogo scene_logo = title_scene.LaunchLogo();
      if (has_title && scene_logo.texture && scene_logo.aspect > 0.0f)
      {
        // The scene's logo, which the launch animation rushes at (no
        // tagline under it).
        const ImVec2 view = ImGui::GetMainViewport()->Size;
        SDL_SetTextureAlphaModFloat(scene_logo.texture, 1.0f);
        loading_logo.texture =
            static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(scene_logo.texture));
        loading_logo.width = std::min(view.x * 0.46f, view.y * 0.36f / scene_logo.aspect);
        loading_logo.height = loading_logo.width * scene_logo.aspect;
        loading_logo.uv_min = scene_logo.uv_min;
        loading_logo.uv_max = scene_logo.uv_max;
        loading_logo.backlight = true;
        loading_logo.sized_for = view.y;
      }
      else if (has_title && title_logo.texture && title_logo.aspect > 0.0f)
      {
        const ImVec2 view = ImGui::GetMainViewport()->Size;
        const ImVec2 uv_min = title_logo.content_min;
        const ImVec2 uv_max = title_logo.content_max;
        const float shown_aspect = title_logo.aspect * (uv_max.y - uv_min.y) /
                                   std::max(0.001f, uv_max.x - uv_min.x);
        loading_logo.texture =
            static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(title_logo.texture));
        loading_logo.width = std::min(view.x * 0.46f, view.y * 0.36f / shown_aspect);
        loading_logo.height = loading_logo.width * shown_aspect;
        loading_logo.uv_min = uv_min;
        loading_logo.uv_max = uv_max;
        loading_logo.backlight = true;
        loading_logo.sized_for = view.y;
      }
      else if (moderngekko::frontend::PlaysSeveralGames() && current_metadata &&
               game_select.Load(renderer, game_select_folder,
                                ImGui::GetMainViewport()->Size.y *
                                    ImGui::GetIO().DisplayFramebufferScale.y))
      {
        loading_logo = game_select.LogoFor(current_metadata.metadata->disc_id,
                                           ImGui::GetMainViewport()->Size.y);
        loading_logo.sized_for = ImGui::GetMainViewport()->Size.y;
      }
      // Resources/title/launch.wav as the game starts, then loading-game.wav
      // over and over (from a little before launch.wav ends) until the game
      // shows, and nothing else.
      if (has_title)
      {
        double loop_after = 0.0;
        if (const moderngekko::frontend::SoundEffect* launch = title_scene.LaunchSound())
        {
          music.PlayEffect(*launch);
          loop_after = std::max(0.0, moderngekko::frontend::SoundSeconds(*launch) - 0.75);
        }
        if (const moderngekko::frontend::SoundEffect* loading = title_scene.GameLoadingSound())
          music.PlayLoop(*loading, loop_after);
      }
      if (!start_game(launch_mode, launch_from_black))
      {
        result = 1;
        music.StopLoop(0.2);
      }
      launch_mode = LaunchMode::None;
      launch_from_black = false;
      done = false;
    }
  }

  if (extraction_thread.joinable())
    extraction_thread.join();

  music.Stop();
  ImGui_ImplSDLRenderer3_Shutdown();
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
  if (controller_tester.gamepad)
    SDL_CloseGamepad(controller_tester.gamepad);
  for (const LauncherImage* art : {&pad_art, &playstation_art, &keyboard_art})
  {
    if (art->texture)
      SDL_DestroyTexture(art->texture);
  }
  if (banner.texture)
    SDL_DestroyTexture(banner.texture);
  layered_banner.Unload();
  title_scene.Unload();
  if (background.texture)
    SDL_DestroyTexture(background.texture);
  // Its thread stops and its pictures go before the renderer.
  screenshot_gallery.reset();
  if (splash_art.texture)
    SDL_DestroyTexture(splash_art.texture);
  SDL_DestroyRenderer(renderer);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return result;
}
