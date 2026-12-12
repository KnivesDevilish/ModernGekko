#include "netplay_session.hpp"

#include "game_files_hash.hpp"
#include "launcher_banner.hpp"
#include "launcher_handoff.hpp"
#include "launcher_music.hpp"
#include "launcher_sound.hpp"
#include "launcher_text.hpp"
#include "launcher_title.hpp"
#include "launcher_ui.hpp"
#include "lobby_avatars.hpp"
#include "lobby_room.hpp"
#include "lobby_stickers.hpp"
#include "netplay_address.hpp"
#include "netplay_compatibility.hpp"
#include "netplay_lobby_ui.hpp"
#include "netplay_router.hpp"
#include "runner_alerts.hpp"
#include "runner_exit_code.hpp"

#include "Common/ENet.h"
#include "Common/TraversalClient.h"
#include "Core/Boot/Boot.h"
#include "Core/Config/MainSettings.h"
#include "Core/Config/NetplaySettings.h"
#include "Core/Config/WiimoteSettings.h"
#include "Core/HW/Wiimote.h"
#include "Core/IOS/FS/FileSystem.h"
#include "Core/NetPlay/NetPlayClient.h"
#include "Core/NetPlay/NetPlayServer.h"
#include "Core/PowerPC/PowerPC.h"
#include "UICommon/GameFile.h"
#include "UICommon/UICommon.h"
#include "runtime/dolphin_runtime_internal.hpp"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "text_paths.hpp"

namespace fs = std::filesystem;

namespace moderngekko::frontend {
namespace {
// The system's first preferred language, such as "es" (as in the launcher).
std::string SystemLanguageCode() {
  int count = 0;
  SDL_Locale **locales = SDL_GetPreferredLocales(&count);
  std::string language =
      locales && count > 0 && locales[0]->language ? locales[0]->language : "";
  SDL_free(locales);
  return language;
}

#ifdef MODERNGEKKO_GAMECUBE_CONTROLLERS
// The game reads GameCube controllers. The server hands out seats in its Wii
// Remote table, which also sets the room size and when Start is allowed, so
// the host gives each seat the GameCube port with the same number and the Wii
// Remotes stay off in the game, as in solo play.
constexpr bool GAMECUBE_PORTS = true;
#else
constexpr bool GAMECUBE_PORTS = false;
#endif

#ifdef MODERNGEKKO_DEFAULT_WINDOW_TITLE
constexpr const char *LOBBY_WINDOW_TITLE =
    MODERNGEKKO_DEFAULT_WINDOW_TITLE " - Netplay";
// The name the system's volume mixer shows for the lobby's music.
constexpr const char *LOBBY_APP_NAME = MODERNGEKKO_DEFAULT_WINDOW_TITLE;
#else
constexpr const char *LOBBY_WINDOW_TITLE = "ModernGekko - Netplay";
constexpr const char *LOBBY_APP_NAME = "ModernGekko";
#endif

// Dolphin's traversal server ports (its main one, and the one it uses to
// test the router), unless invite_server names another main port.
constexpr u16 INVITE_SERVER_PORT = 6262;
constexpr u16 INVITE_SERVER_ALT_PORT = 6226;

const char *CPUCoreLabel(PowerPC::CPUCore core) {
  switch (core) {
  case PowerPC::CPUCore::StaticRecomp:
    return "StaticRecomp";
  case PowerPC::CPUCore::JITARM64:
    return "JITARM64";
  case PowerPC::CPUCore::JIT64:
    return "JIT64";
  default:
    return "Interpreter";
  }
}

// For the log: why the invite server (Dolphin's traversal server) stopped
// answering, or never did.
const char *TraversalFailureText(Common::TraversalClient::FailureReason reason) {
  using Reason = Common::TraversalClient::FailureReason;
  switch (reason) {
  case Reason::BadHost:
    return "its name could not be looked up (no internet connection, or DNS)";
  case Reason::VersionTooOld:
    return "it refused this version of the protocol";
  case Reason::ServerForgotAboutUs:
    return "it forgot this computer";
  case Reason::SocketSendError:
    return "this computer could not send to it (network or firewall)";
  case Reason::ResendTimeout:
    return "it did not answer (blocked by a firewall or the network, or down)";
  }
  return "unknown failure";
}

// Why joining with an invite code failed. Dolphin's alert says it when the
// invite server answered for the room (its text, in English: Dolphin's
// texts aren't translated here): "Invalid host" when no room has the code,
// "Traversal server timed out connecting to the host" when the room's host
// didn't answer the invite server. With no such alert, either the invite
// server never answered this computer, or it did and the host answered too,
// but the two computers couldn't reach each other: some connections (a
// shared address from the internet provider, mobile data) don't let them.
NetplayExitCode InviteFailure(const std::string &alert,
                              bool invite_server_answered) {
  if (alert == "Invalid host")
    return NetplayExitCode::InviteCodeFailed;
  if (alert.find("timed out connecting to the host") != std::string::npos)
    return NetplayExitCode::InviteHostSilent;
  if (!invite_server_answered)
    return NetplayExitCode::InviteServerUnreachable;
  return NetplayExitCode::InviteConnectionBlocked;
}

// The address this computer reaches the internet from, the one its router
// knows it by: a UDP socket "connected" to a public address sends nothing,
// but the system picks the address it would send from. Empty without a
// network. ENet must be initialized (the server is).
std::string PrimaryLocalAddress() {
  const ENetSocket probe = enet_socket_create(ENET_SOCKET_TYPE_DATAGRAM);
  if (probe == ENET_SOCKET_NULL)
    return {};
  std::string result;
  ENetAddress remote{};
  if (enet_address_set_host_ip(&remote, "1.1.1.1") == 0) {
    remote.port = 53;
    ENetAddress local{};
    std::array<char, 64> ip{};
    if (enet_socket_connect(probe, &remote) == 0 &&
        enet_socket_get_address(probe, &local) == 0 &&
        enet_address_get_host_ip(&local, ip.data(), ip.size()) == 0)
      result = ip.data();
  }
  enet_socket_destroy(probe);
  return result;
}

struct ControllerOption {
  std::string label;
  std::string device;
};

std::vector<ControllerOption> EnumerateControllers() {
  std::vector<ControllerOption> result;
  std::unordered_map<std::string, int> device_ids;
  int count = 0;
  SDL_JoystickID *joystick_ids = SDL_GetJoysticks(&count);
  for (int i = 0; i < count; ++i) {
    const SDL_JoystickID joystick_id = joystick_ids[i];
    if (!SDL_IsGamepad(joystick_id))
      continue;
    const char *name_value = SDL_GetGamepadNameForID(joystick_id);
    const std::string name =
        name_value && *name_value ? name_value : "Unknown Controller";
    const int device_id = device_ids[name]++;
    result.push_back({device_id == 0
                          ? name
                          : name + " (" + std::to_string(device_id + 1) + ")",
                      "SDL/" + std::to_string(device_id) + "/" + name});
  }
  SDL_free(joystick_ids);
  return result;
}

// What the lobby plays a sound for (LobbyWindow::Play): someone joining or
// leaving, getting ready or not, and a chat message from someone else.
enum class LobbySound { Joined, Left, Ready, NotReady, Chat };

class SessionUI final : public NetPlay::NetPlayUI {
public:
  explicit SessionUI(std::shared_ptr<UICommon::GameFile> game)
      : m_game(std::move(game)) {}

  void SetClient(NetPlay::NetPlayClient *client) {
    std::lock_guard lock(m_mutex);
    m_client = client;
  }

  void SetHosting(bool hosting) {
    std::lock_guard lock(m_mutex);
    m_hosting = hosting;
  }

  void SetRuntime(Runtime *runtime) {
    std::lock_guard lock(m_mutex);
    m_runtime = runtime;
  }

  bool TakeStartRequest() { return m_start_requested.exchange(false); }

  std::unique_ptr<BootSessionData> TakeBootData() {
    std::lock_guard lock(m_mutex);
    return std::move(m_boot_data);
  }

  std::string Error() {
    std::lock_guard lock(m_mutex);
    return m_error;
  }

  std::string Status() {
    std::lock_guard lock(m_mutex);
    return m_status;
  }

  u32 BufferSize() const { return m_buffer_size.load(); }

  bool ConnectionLost() const { return m_connection_lost.load(); }

  // Host with an invite code: the code once the invite server has handed it
  // out, and whether the server stopped answering.
  std::string InviteCode() {
    std::lock_guard lock(m_mutex);
    return m_invite_code;
  }
  bool InviteServerFailed() const { return m_invite_server_failed.load(); }

  // Host: the room's UDP port on the router, opened while the room is open
  // (netplay_router.hpp), and closed with CloseRouterPort before networking
  // shuts down.
  void OpenRouterPort(u16 port) {
    m_router_port = std::make_unique<RouterPortOpener>(port);
  }
  void CloseRouterPort() { m_router_port.reset(); }
  RouterPort RouterPortState() const {
    return m_router_port ? m_router_port->State() : RouterPort::Unknown;
  }

  void ClearReadyState() {
    if (m_client)
      m_client->SetReady(false);
  }

  void BootGame(const std::string &,
                std::unique_ptr<BootSessionData> boot_session_data) override {
    std::lock_guard lock(m_mutex);
    m_boot_data = std::move(boot_session_data);
  }

  void StopGame() override {
    std::lock_guard lock(m_mutex);
    if (m_runtime)
      m_runtime->RequestStop();
  }

  bool IsHosting() const override { return m_hosting; }

  void Update() override {}

  // A chat message from another player ("name[id]: message"), shown as
  // "name: message" with their avatar, and an eye when they were watching;
  // or a note from Dolphin. Hidden messages (an avatar, a sticker, the
  // host's rules) are kept, not shown as words.
  void AppendChat(const std::string &msg) override {
    // Who wrote it (lobby_room.hpp): the room's players, as they are now.
    NetPlay::NetPlayClient *client = nullptr;
    {
      std::lock_guard lock(m_mutex);
      client = m_client;
    }
    std::vector<NetPlay::Player> players;
    if (client)
      players = client->GetPlayersSnapshot();
    std::vector<RoomPlayer> room;
    for (const NetPlay::Player &player : players)
      room.push_back({player.pid, player.name});
    const std::optional<ChatSender> sender = FindChatSender(msg, room);
    const auto writer =
        sender ? std::ranges::find(players, static_cast<NetPlay::PlayerId>(sender->pid),
                                   &NetPlay::Player::pid)
               : players.end();
    if (writer == players.end()) {
      // A hidden message before the lobby knew the room says nothing.
      if (msg.find('\x1F') != std::string::npos)
        return;
      AddChat({msg, false, false, {}, {}, ui::LobbyClockSeconds(), false});
      QueueSound(LobbySound::Chat);
      return;
    }
    const NetPlay::PlayerId pid = writer->pid;
    const bool spectator = writer->controller_count == 0;
    const std::string_view said = sender->message;
    // With the host's rule on, a player in a seat doesn't hear spectators.
    const bool heard = !spectator || !Rules().spectator_chat_private ||
                       !client || client->GetAssignedControllerCount() == 0;
    if (IsRulesMessage(said)) {
      // Only the host's count.
      if (const std::optional<RoomRules> rules = RulesFromMessage(said);
          rules && writer->IsHost()) {
        std::lock_guard lock(m_mutex);
        m_rules = *rules;
      }
      return;
    }
    if (IsStickerMessage(said)) {
      // A sticker: shown under the sender's name, one per half second
      // from each player at most.
      const std::optional<std::string> sticker = StickerFromMessage(said);
      if (!sticker)
        return;
      const auto now = std::chrono::steady_clock::now();
      {
        std::lock_guard lock(m_mutex);
        auto &last = m_last_sticker[pid];
        if (now - last < std::chrono::milliseconds(500))
          return;
        last = now;
      }
      AddChat({writer->name + ":", false, false, AvatarOf(pid), *sticker,
               ui::LobbyClockSeconds(), spectator});
      if (heard)
        QueueSound(LobbySound::Chat);
      return;
    }
    if (IsAvatarMessage(said)) {
      if (const std::optional<std::string> avatar = AvatarFromMessage(said)) {
        std::lock_guard lock(m_mutex);
        if (avatar->empty())
          m_player_avatars.erase(pid);
        else
          m_player_avatars[pid] = *avatar;
      }
      return;
    }
    AddChat({writer->name + ": " + std::string(said), false, false, AvatarOf(pid), {},
             ui::LobbyClockSeconds(), spectator});
    if (heard)
      QueueSound(LobbySound::Chat);
  }

  // A message this player sent (Dolphin doesn't send it back); spectator:
  // this player was watching.
  void AddOwnChat(const std::string &name, const std::string &message,
                  const std::string &avatar, bool spectator) {
    AddChat({name + ": " + message, true, false, avatar, {}, ui::LobbyClockSeconds(),
             spectator});
  }
  // A sticker this player sent.
  void AddOwnSticker(const std::string &name, const std::string &sticker,
                     const std::string &avatar, bool spectator) {
    AddChat({name + ":", true, false, avatar, sticker, ui::LobbyClockSeconds(), spectator});
  }
  // Something that happened in the room, such as a player going to watch.
  void AddEvent(const std::string &line) {
    AddChat({line, false, true, {}, {}, ui::LobbyClockSeconds(), false});
  }

  // The host's rules, as it last told the room (the host sets its own).
  RoomRules Rules() {
    std::lock_guard lock(m_mutex);
    return m_rules;
  }
  void SetRules(const RoomRules &rules) {
    std::lock_guard lock(m_mutex);
    m_rules = rules;
  }
  // Someone joined: the host tells the room its rules again, for them.
  bool TakeRulesRequest() { return m_rules_requested.exchange(false); }

  // For the turns: whether each player was in a seat, and since when
  // (LobbyClockSeconds), kept from one lobby to the next. The lobby's thread
  // only.
  std::unordered_map<NetPlay::PlayerId, std::pair<bool, double>> &SeatedSince() {
    return m_seated_since;
  }

  // Another player's avatar, as they last told the room; empty for none.
  std::string AvatarOf(NetPlay::PlayerId pid) {
    std::lock_guard lock(m_mutex);
    const auto found = m_player_avatars.find(pid);
    return found == m_player_avatars.end() ? std::string() : found->second;
  }
  // Forgets the avatars of players no longer in the room (an id can be
  // given again to someone else).
  void KeepAvatarsOf(const std::vector<NetPlay::Player> &players) {
    std::lock_guard lock(m_mutex);
    std::erase_if(m_player_avatars, [&](const auto &entry) {
      return std::ranges::find(players, entry.first, &NetPlay::Player::pid) ==
             players.end();
    });
  }
  // Someone joined: everyone tells the room their avatar again, for them.
  bool TakeAvatarRequest() { return m_avatar_requested.exchange(false); }

  std::vector<ui::LobbyChatLine> Chat() {
    std::lock_guard lock(m_mutex);
    return m_chat;
  }

  void OnMsgChangeGame(const NetPlay::SyncIdentifier &,
                       const std::string &name) override {
    std::lock_guard lock(m_mutex);
    m_status = Format(Tr("Game: %s"), name.c_str());
  }

  void OnMsgChangeGBARom(int, const NetPlay::GBAConfig &) override {}

  void OnMsgStartGame() override { m_start_requested = true; }

  void OnMsgStopGame() override { StopGame(); }

  void OnMsgPowerButton() override { StopGame(); }

  void OnPlayerConnect(const std::string &player) override {
    const std::string line = Format(Tr("%s joined"), player.c_str());
    {
      std::lock_guard lock(m_mutex);
      m_status = line;
    }
    AddChat({line, false, true, {}, {}, ui::LobbyClockSeconds(), false});
    QueueSound(LobbySound::Joined);
    m_avatar_requested = true;
    m_rules_requested = true;
  }

  void OnPlayerDisconnect(const std::string &player) override {
    const std::string line = Format(Tr("%s left"), player.c_str());
    {
      std::lock_guard lock(m_mutex);
      m_status = line;
    }
    AddChat({line, false, true, {}, {}, ui::LobbyClockSeconds(), false});
    QueueSound(LobbySound::Left);
  }

  // The sounds for what happened on the netplay thread since the last call,
  // for the lobby's window to play.
  std::vector<LobbySound> TakeSounds() {
    std::lock_guard lock(m_mutex);
    return std::exchange(m_sounds, {});
  }

  void OnPadBufferChanged(u32 buffer) override { m_buffer_size = buffer; }

  void OnHostInputAuthorityChanged(bool) override {}

  void OnDesync(u32 frame, const std::string &player) override {
    {
      std::lock_guard lock(m_mutex);
      m_error = player.empty()
                    ? Format(Tr("Desync at frame %u"), frame)
                    : Format(Tr("Desync at frame %u reported for %s"), frame,
                             player.c_str());
    }
    StopGame();
  }

  void OnConnectionLost() override {
    std::cerr << "netplay: the connection to the host was lost\n";
    m_connection_lost = true;
    {
      std::lock_guard lock(m_mutex);
      m_error = Tr("Connection to the netplay host was lost");
    }
    StopGame();
  }

  void OnConnectionError(const std::string &message) override {
    std::cerr << "netplay: " << message << '\n';
    std::lock_guard lock(m_mutex);
    m_error = message;
  }

  // The invite server did not answer, or forgot this computer. The lobby
  // says so in its invite section; a code join fails before the lobby opens.
  void OnTraversalError(Common::TraversalClient::FailureReason reason) override {
    std::cerr << "netplay: invite server: " << TraversalFailureText(reason)
              << '\n';
    m_invite_server_failed = true;
  }

  // Called on the netplay thread, which is also the one that receives the
  // code from the invite server. The code itself stays out of the log, which
  // players attach to reports.
  void OnTraversalStateChanged(Common::TraversalClient::State state) override {
    if (state != Common::TraversalClient::State::Connected ||
        !Common::g_TraversalClient)
      return;
    const Common::TraversalHostId id = Common::g_TraversalClient->GetHostID();
    std::lock_guard lock(m_mutex);
    if (m_invite_code.empty())
      std::cerr << "netplay: the invite server answered"
                << (m_hosting ? "; the room's code is ready" : "") << '\n';
    m_invite_code.assign(id.data(), strnlen(id.data(), id.size()));
    m_invite_server_failed = false;
  }

  void OnGameStartAborted() override {
    std::lock_guard lock(m_mutex);
    m_error = Tr("Game start was aborted");
  }

  void OnGolferChanged(bool, const std::string &) override {}
  void OnTtlDetermined(u8) override {}
  bool IsRecording() override { return false; }

  std::shared_ptr<const UICommon::GameFile>
  FindGameFile(const NetPlay::SyncIdentifier &sync_identifier,
               NetPlay::SyncIdentifierComparison *found) override {
    const auto comparison = m_game->CompareSyncIdentifier(sync_identifier);
    if (found)
      *found = comparison;
    return m_game;
  }

  std::string FindGBARomPath(const std::array<u8, 20> &, std::string_view,
                             int) override {
    return {};
  }

  void ShowGameDigestDialog(const std::string &) override {}
  void SetGameDigestProgress(int, int) override {}
  void SetGameDigestResult(int, const std::string &) override {}
  void AbortGameDigest() override {}
  void OnIndexAdded(bool, std::string) override {}
  void OnIndexRefreshFailed(std::string) override {}

  void ShowChunkedProgressDialog(const std::string &title, u64 data_size,
                                 std::span<const int>) override {
    std::lock_guard lock(m_mutex);
    m_status = title;
    m_progress_size = data_size;
    m_progress = 0;
  }

  void HideChunkedProgressDialog() override {
    std::lock_guard lock(m_mutex);
    m_progress_size = 0;
    m_progress = 0;
  }

  void SetChunkedProgress(int, u64 progress) override {
    std::lock_guard lock(m_mutex);
    m_progress = progress;
  }

  void SetHostWiiSyncData(std::vector<u64> titles,
                          std::string redirect_folder) override {
    std::lock_guard lock(m_mutex);
    if (m_client)
      m_client->SetWiiSyncData(nullptr, std::move(titles),
                               std::move(redirect_folder));
  }

private:
  std::shared_ptr<UICommon::GameFile> m_game;
  mutable std::mutex m_mutex;
  NetPlay::NetPlayClient *m_client = nullptr;
  Runtime *m_runtime = nullptr;
  bool m_hosting = false;
  std::atomic<bool> m_start_requested{false};
  std::atomic<bool> m_connection_lost{false};
  std::atomic<bool> m_invite_server_failed{false};
  std::string m_invite_code;
  std::unique_ptr<RouterPortOpener> m_router_port;
  std::atomic<u32> m_buffer_size{5};
  std::unique_ptr<BootSessionData> m_boot_data;
  std::string m_error;
  std::string m_status;
  // The chat, the last CHAT_LINES lines.
  static constexpr std::size_t CHAT_LINES = 100;
  std::vector<ui::LobbyChatLine> m_chat;
  // Sounds not played yet (TakeSounds); a few at most.
  std::vector<LobbySound> m_sounds;
  // The other players' avatars, by player id, and whether to send ours.
  std::unordered_map<NetPlay::PlayerId, std::string> m_player_avatars;
  // When each player's last sticker came.
  std::unordered_map<NetPlay::PlayerId, std::chrono::steady_clock::time_point> m_last_sticker;
  std::atomic<bool> m_avatar_requested{false};
  // The host's rules, and whether to tell them again.
  RoomRules m_rules;
  std::atomic<bool> m_rules_requested{false};
  std::unordered_map<NetPlay::PlayerId, std::pair<bool, double>> m_seated_since;
  void QueueSound(LobbySound sound) {
    std::lock_guard lock(m_mutex);
    if (m_sounds.size() < 8)
      m_sounds.push_back(sound);
  }
  void AddChat(ui::LobbyChatLine line) {
    std::lock_guard lock(m_mutex);
    m_chat.push_back(std::move(line));
    if (m_chat.size() > CHAT_LINES)
      m_chat.erase(m_chat.begin());
  }
  u64 m_progress_size = 0;
  u64 m_progress = 0;
};

// The lobby's layout and the launcher's look it shares (netplay_lobby_ui.hpp,
// launcher_ui.hpp). Not "using namespace ui": RunLobbyWindow's SessionUI is
// also called ui.
using ui::ApplyLauncherTheme;
using ui::DrawLobby;
using ui::LauncherFonts;
using ui::LauncherImage;
using ui::LobbyActions;
using ui::LobbyAddress;
using ui::LobbySeat;
using ui::LobbyState;
using ui::LobbyView;

// The folder of this executable, where the build puts Resources/ (the lobby
// artwork) and Sys/ (the fallback font).
fs::path ExecutableDirectory() {
  if (const char *base = SDL_GetBasePath())
    return fs::path(reinterpret_cast<const char8_t *>(base));
  std::error_code ec;
  return fs::current_path(ec);
}

// The addresses of this computer that friends can connect to, home network
// first, and in it first the one this computer reaches the internet from
// (primary, from PrimaryLocalAddress): the one friends at home can reach
// when the computer has more than one. Container and virtual machine
// adapters are left out.
std::vector<LobbyAddress> HostAddresses(const NetPlay::NetPlayServer &server,
                                        const std::string &primary) {
  std::vector<LobbyAddress> addresses;
  for (const std::string &interface_name : server.GetInterfaceSet()) {
    const std::string host = server.GetInterfaceHost(interface_name);
    const std::string_view ip =
        std::string_view(host).substr(0, host.rfind(':'));
    const AddressKind kind = ClassifyAddress(interface_name, ip);
    if (kind == AddressKind::Ignore ||
        std::ranges::contains(addresses, host, &LobbyAddress::address))
      continue;
    addresses.push_back({kind, host});
  }
  const auto is_primary = [&](const LobbyAddress &address) {
    return !primary.empty() &&
           std::string_view(address.address).substr(0, address.address.rfind(':')) ==
               primary;
  };
  const auto order = [&](const LobbyAddress &address) {
    return std::tuple(address.kind, !is_primary(address),
                      std::string_view(address.address));
  };
  std::ranges::sort(addresses, [&](const LobbyAddress &a, const LobbyAddress &b) {
    return order(a) < order(b);
  });
  return addresses;
}

// For a report: the addresses the host's lobby shows. A public address
// identifies the player's connection, so the log only says there is one.
void LogHostAddresses(const std::vector<LobbyAddress> &addresses,
                      const std::string &primary) {
  std::string line = "netplay: this computer's addresses:";
  if (addresses.empty())
    line += " none (no network)";
  for (std::size_t i = 0; i < addresses.size(); ++i) {
    const LobbyAddress &address = addresses[i];
    line += i == 0 ? " " : ", ";
    switch (address.kind) {
    case AddressKind::Public:
      line += "a public address (left out here)";
      break;
    case AddressKind::Tailscale:
      line += address.address + " (Tailscale)";
      break;
    default:
      line += address.address + " (home)";
      break;
    }
  }
  std::cerr << line << "; reaches the internet from "
            << (primary.empty() ? std::string("none") : primary) << '\n';
}

class LobbyWindow {
public:
  // music_volume is config.ini's, 0 (off) to 100. fullscreen: Start in
  // fullscreen, as the game: the lobby fills the screen too.
  bool Open(WindowSystem window_system, int music_volume, bool fullscreen) {
#if defined(__linux__)
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER,
                window_system == WindowSystem::Wayland ? "wayland" : "x11");
#endif
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
      return false;
    const SDL_DisplayID display = SDL_GetPrimaryDisplay();
    const float display_scale = SDL_GetDisplayContentScale(display);
    m_scale = display_scale > 0.0f ? display_scale : 1.0f;
    // The artwork's height sets the window's proportions; a small screen
    // gets a smaller window, and the lobby scrolls if it must. The size
    // can't be changed after. With the background in layers, or the title
    // screen's scene, 16:9 like their pictures, and a little larger: the
    // lobby shares it with the picture.
    const fs::path resources = ExecutableDirectory() / "Resources";
    const bool layered = fs::exists(resources / "lobby-background" / "layout.txt") ||
                         fs::exists(resources / "title" / LOBBY_SCENE);
    int width = static_cast<int>((layered ? 1200 : 1000) * m_scale);
    int height = static_cast<int>((layered ? 675 : 640) * m_scale);
    // Fullscreen: the lobby as its window has it, made larger to fill the
    // screen.
    if (fullscreen) {
      SDL_Rect bounds{};
      if (SDL_GetDisplayBounds(display, &bounds) && width > 0 && height > 0) {
        const float zoom = std::min(static_cast<float>(bounds.w) / static_cast<float>(width),
                                    static_cast<float>(bounds.h) / static_cast<float>(height));
        if (zoom > 1.0f)
          m_scale *= zoom;
      }
    }
    SDL_Rect usable{};
    if (SDL_GetDisplayUsableBounds(display, &usable) && usable.w > 0 &&
        usable.h > 0) {
      width = std::min(width, usable.w * 9 / 10);
      height = std::min(height, usable.h * 9 / 10);
    }
    TellLauncherWindowOpening();
    // Hidden until the launcher's loading screen has gone (ShowWhenLauncherGone).
    m_window = SDL_CreateWindow(
        LOBBY_WINDOW_TITLE, width, height,
        SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN |
            (fullscreen ? SDL_WINDOW_FULLSCREEN : SDL_WindowFlags{0}));
    if (!m_window)
      return false;
    ui::SetWindowIcon(m_window, ExecutableDirectory());
    m_renderer = ui::CreateLauncherRenderer(m_window);
    if (!m_renderer)
      return false;
    SDL_SetRenderVSync(m_renderer, 1);
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    // The keyboard and any gamepad move through the lobby, as in the
    // launcher.
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    io.IniFilename = nullptr;
    // The launcher's look: its theme, its fonts and the lobby artwork.
    ImGui::StyleColorsDark();
    ApplyLauncherTheme(ImGui::GetStyle());
    ImGui::GetStyle().ScaleAllSizes(m_scale);
    ImGui::GetStyle().FontScaleDpi = m_scale;
    const fs::path release_directory = ExecutableDirectory();
    m_fonts = ui::LoadInterfaceFont(release_directory, 18.0f);
    // The countdown's numbers: the game selection screen's face (the first
    // .ttf or .otf in Resources/game-select, Teko in SR-Source), as in the
    // in-game menu; bold without one.
    {
      std::error_code error;
      std::vector<fs::path> faces;
      for (const auto &entry : fs::directory_iterator(
               release_directory / "Resources" / "game-select", error)) {
        std::string extension = text::PathText(entry.path().extension());
        for (char &c : extension)
          c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (entry.is_regular_file(error) && (extension == ".ttf" || extension == ".otf"))
          faces.push_back(entry.path());
      }
      std::sort(faces.begin(), faces.end());
      if (!faces.empty())
        m_digits = io.Fonts->AddFontFromFileTTF(text::PathText(faces.front()).c_str(), 18.0f);
    }
    // The lobby's sounds: the launcher's (a missing one is just silent), and
    // the countdown's beeps, made here.
    const fs::path sounds = release_directory / "Resources";
    m_sounds.joined = LoadSoundEffect(sounds / "game-select" / "open.wav");
    m_sounds.left = LoadSoundEffect(sounds / "game-select" / "back.wav");
    m_sounds.ready = LoadSoundEffect(sounds / "game-select" / "choose-right.wav");
    m_sounds.not_ready = LoadSoundEffect(sounds / "game-select" / "choose-left.wav");
    m_sounds.chat = LoadSoundEffect(sounds / "title" / "page.wav");
    m_sounds.beep = Beep(880.0, 0.22);
    m_sounds.go = Beep(1318.5, 0.6, true);
    // The avatars to choose from (none without the list).
    {
      std::ifstream avatars(release_directory / "Resources" / "title" / "avatars.txt");
      if (avatars)
        m_avatars = ParseLobbyAvatars(avatars);
    }
    ImGui_ImplSDL3_InitForSDLRenderer(m_window, m_renderer);
    ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_AutoAll);
    ImGui_ImplSDLRenderer3_Init(m_renderer);
    m_art = ui::LoadLauncherImage(m_renderer, release_directory,
                                  "lobby-art.png", "lobby art");
    // Behind everything: the lobby's scene from the title screen's pictures
    // (Resources/title/lobby.txt: its white room, the grids running, and
    // its logo beside the lobby); else the background in layers (Resources/
    // lobby-background/, its flag waving as in the PLAY banner) or, without
    // them, the flat picture, with a floor that slides as in the launcher.
    if (!m_scene.Load(m_renderer, release_directory, LOBBY_LAYERS_LARGEST_WIDTH, LOBBY_SCENE,
                      false) &&
        !m_layers.Load(m_renderer,
                       release_directory / "Resources" / "lobby-background",
                       LOBBY_LAYERS_LARGEST_WIDTH))
      m_background = ui::LoadLauncherImage(m_renderer, release_directory,
                                           "lobby-background.png",
                                           "lobby background", true);
    m_open = true;
    ShowWhenLauncherGone();
    // Resources/lobby-music.ogg (or .mp3) loops while the lobby is open (from
    // when it shows: the launcher's loading sound is over); the game has its
    // own sound.
    m_music.Play(ui::MusicFile(release_directory / "Resources", "lobby-music"),
                 music_volume);
    return true;
  }

  // The lobby is ready: the launcher's loading screen may go (after its
  // least time), and the window shows once it has, so it never covers it
  // (launcher_handoff.hpp); 45 seconds at most, should the launcher not
  // say.
  void ShowWhenLauncherGone() {
    TellLauncherGameShown();
    const auto since = std::chrono::steady_clock::now();
    while (!LauncherSteppedAside() &&
           std::chrono::steady_clock::now() - since < std::chrono::seconds(45)) {
      SDL_PumpEvents();
      SDL_Delay(20);
    }
    SDL_ShowWindow(m_window);
    SDL_RaiseWindow(m_window);
  }

  ~LobbyWindow() { Close(); }

  float Scale() const { return m_scale; }
  ImFont *Bold() const { return m_fonts.bold; }
  // The countdown's numbers' face; none without one (DrawLobbyCountdown
  // then uses bold).
  ImFont *Digits() const { return m_digits; }

  // Over the lobby's music, at its volume (none at 0, or without music).
  void Play(LobbySound sound) {
    const std::shared_ptr<const SoundEffect> *effect = nullptr;
    switch (sound) {
    case LobbySound::Joined:
      effect = &m_sounds.joined;
      break;
    case LobbySound::Left:
      effect = &m_sounds.left;
      break;
    case LobbySound::Ready:
      effect = &m_sounds.ready;
      break;
    case LobbySound::NotReady:
      effect = &m_sounds.not_ready;
      break;
    case LobbySound::Chat:
      effect = &m_sounds.chat;
      break;
    }
    if (effect && *effect)
      m_music.PlayEffect(**effect);
  }
  const std::vector<LobbyAvatar> &Avatars() const { return m_avatars; }

  // A countdown beep; go: GO's.
  void PlayBeep(bool go) { m_music.PlayEffect(go ? m_sounds.go : m_sounds.beep); }
  const LauncherImage &Art() const { return m_art; }
  // The logo the lobby's title shows, with the title screen's scene; none
  // without it.
  const LauncherImage *Logo() const {
    return m_scene.Loaded() ? &m_scene.Logo() : nullptr;
  }
  bool HasBackground() const {
    return m_scene.Loaded() || m_layers.Loaded() || m_background.texture != nullptr;
  }
  // A light background (the scene, or the one in layers): the lobby goes on
  // a dark card beside the picture, to be read.
  bool HasLayeredBackground() const { return m_scene.Loaded() || m_layers.Loaded(); }

  void Close() {
    if (!m_open)
      return;
    m_music.Stop();
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    if (m_art.texture)
      SDL_DestroyTexture(m_art.texture);
    m_art = {};
    m_scene.Unload();
    m_layers.Unload();
    if (m_background.texture)
      SDL_DestroyTexture(m_background.texture);
    m_background = {};
    m_fonts = {};
    m_digits = nullptr;
    SDL_DestroyRenderer(m_renderer);
    SDL_DestroyWindow(m_window);
    SDL_Quit();
    m_renderer = nullptr;
    m_window = nullptr;
    m_open = false;
  }

  bool Frame() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      ImGui_ImplSDL3_ProcessEvent(&event);
      if (event.type == SDL_EVENT_QUIT ||
          event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
        return false;
    }
    ImGui_ImplSDLRenderer3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    return true;
  }

  void Present() {
    ImGui::Render();
    const ImGuiIO &io = ImGui::GetIO();
    SDL_SetRenderScale(m_renderer, io.DisplayFramebufferScale.x,
                       io.DisplayFramebufferScale.y);
    SDL_SetRenderDrawColor(m_renderer, 8, 8, 9, 255);
    SDL_RenderClear(m_renderer);
    const double now = static_cast<double>(SDL_GetTicksNS()) / 1e9;
    if (m_scene.Loaded()) {
      // The whole picture, leaning a little with the mouse.
      m_scene.TrackMouse(io.MousePos, io.DisplaySize, io.DeltaTime);
      m_scene.Render(m_renderer, now, 1.0f);
    } else if (m_layers.Loaded())
      m_layers.DrawCover(m_renderer, now);
    else
      ui::RenderBackground(m_renderer, m_background, now);
    ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), m_renderer);
    SDL_RenderPresent(m_renderer);
  }

private:
  SDL_Window *m_window = nullptr;
  SDL_Renderer *m_renderer = nullptr;
  float m_scale = 1.0f;
  LauncherFonts m_fonts;
  // The layers' pictures are shrunk to this width at most (they are made
  // 1920 wide; a 4K screen gets them as they are, scaled up).
  static constexpr float LOBBY_LAYERS_LARGEST_WIDTH = 3840.0f;
  // The lobby's scene in Resources/title (launcher_title_layout.hpp).
  static constexpr const char *LOBBY_SCENE = "lobby.txt";
  LauncherImage m_art;
  ui::TitleScene m_scene;
  ui::LayeredBanner m_layers;
  LauncherImage m_background;
  MusicPlayer m_music{LOBBY_APP_NAME};
  ImFont *m_digits = nullptr;
  std::vector<LobbyAvatar> m_avatars;
  struct Sounds {
    std::shared_ptr<const SoundEffect> joined, left, ready, not_ready, chat;
    SoundEffect beep, go;
  } m_sounds;
  bool m_open = false;
};

// A controller ticked or unticked in the lobby: the generated controller
// profile and config.ini follow, and the server learns the new count (not
// while watching: the controllers are for when the player races).
void ToggleController(const ControllerOption &controller,
                      RuntimeConfig &runtime_config,
                      ConfigResult &frontend_config, NetplayOptions &options,
                      NetPlay::NetPlayClient &client, bool watching) {
  const bool selected =
      !std::ranges::contains(options.controllers, controller.device);
#ifdef MODERNGEKKO_GAMECUBE_CONTROLLERS
  // A keyboard-only player who ticks a gamepad switches to it rather than
  // taking a second seat; the gamepad's port keeps the keys.
  if (selected && options.controllers.size() == 1 &&
      options.controllers.front() == KeyboardDevice())
    options.controllers.clear();
#endif
  if (selected)
    options.controllers.push_back(controller.device);
  else if (options.controllers.size() > 1)
    std::erase(options.controllers, controller.device);
  frontend_config.controllers = options.controllers;
  frontend_config.controller = options.controllers.front();
  std::string error;
  if (GenerateControllerConfig(runtime_config.user_directory,
                               options.controllers, &error) &&
      SaveConfig(runtime_config.user_directory, frontend_config, &error) &&
      !watching) {
    client.SetLocalControllerCount(static_cast<u8>(options.controllers.size()));
    client.SetReady(false);
  }
}

// The lobby, in `window`, until the match starts (true: the window stays,
// on GO, for RunNetplayLobby to close as the game's opens) or the player
// leaves (false).
bool RunLobbyWindow(LobbyWindow &window, RuntimeConfig &runtime_config,
                    ConfigResult &frontend_config, NetplayOptions &options,
                    SessionUI &ui, NetPlay::NetPlayClient &client,
                    NetPlay::NetPlayServer *server) {
  if (!window.Open(runtime_config.window_system,
                   frontend_config.music_volume, frontend_config.fullscreen))
    return false;

  std::vector<ControllerOption> available = EnumerateControllers();
  // The host's addresses, refreshed with the controllers (each lookup asks
  // the system for its network adapters).
  // With an invite code the lobby shows the code, not the addresses.
  std::vector<LobbyAddress> addresses;
  std::string primary_address;
  if (server && !options.invite_code) {
    primary_address = PrimaryLocalAddress();
    addresses = HostAddresses(*server, primary_address);
    LogHostAddresses(addresses, primary_address);
  }
  LobbyState lobby_state;
  auto last_refresh = std::chrono::steady_clock::now();
  // The race countdown, from when the server says the match starts (every
  // player hears it then); the game starts when it is over. Meanwhile the
  // lobby takes no clicks.
  std::optional<std::chrono::steady_clock::time_point> countdown_from;
  int countdown_heard = 4;
  bool game_started = false;
  // Who was ready the frame before, to hear it change.
  std::unordered_map<NetPlay::PlayerId, bool> was_ready;
  // This player's avatar, if the list has it; told to the room as the lobby
  // opens, when it changes and when someone joins.
  if (!FindLobbyAvatar(window.Avatars(), frontend_config.netplay_avatar))
    frontend_config.netplay_avatar.clear();
  bool avatar_told = false;
  // Host: the room's rules (lobby_room.hpp), kept from one lobby to the next
  // (SessionUI::Rules), told as the lobby opens, when they change and when
  // someone joins.
  RoomRules rules = ui.Rules();
  bool rules_told = false;
  // Who was in a seat the frame before, to tell the chat when someone goes
  // to watch or takes a seat; since when is kept for the turns
  // (SessionUI::SeatedSince), across matches.
  std::unordered_map<NetPlay::PlayerId, bool> was_seated;
  auto &seated_since = ui.SeatedSince();
  bool running = true;
  while (running) {
    if (!window.Frame())
      break;

    const auto now = std::chrono::steady_clock::now();
    if (now - last_refresh >= std::chrono::seconds(1)) {
      available = EnumerateControllers();
      if (server && !options.invite_code) {
        const std::string primary = PrimaryLocalAddress();
        std::vector<LobbyAddress> refreshed = HostAddresses(*server, primary);
        // A network joined or left while the lobby is open.
        if (refreshed != addresses)
          LogHostAddresses(refreshed, primary);
        addresses = std::move(refreshed);
      }
      last_refresh = now;
    }

    const std::vector<NetPlay::Player> players = client.GetPlayersSnapshot();
    const NetPlay::PadMappingArray wiimote_mapping =
        client.GetWiimoteMappingSnapshot();
    const u8 assigned = client.GetAssignedControllerCount();
    if (assigned > 0 && options.controllers.size() > assigned) {
      options.controllers.resize(assigned);
      frontend_config.controllers = options.controllers;
      frontend_config.controller = options.controllers.front();
      std::string ignored;
      SaveConfig(runtime_config.user_directory, frontend_config, &ignored);
    }

    // Host: every seat also owns the GameCube port with the same number. The
    // server sends the ports to all players, as Dolphin does for its pad
    // mapping, before anyone can be ready to start.
    if (GAMECUBE_PORTS && server) {
      const NetPlay::PadMappingArray seats = server->GetWiimoteMapping();
      if (server->GetPadMapping() != seats)
        server->SetPadMapping(seats);
    }

    for (const LobbySound sound : ui.TakeSounds())
      window.Play(sound);
    ui.KeepAvatarsOf(players);
    if ((!avatar_told || ui.TakeAvatarRequest()) && !window.Avatars().empty()) {
      if (!frontend_config.netplay_avatar.empty())
        client.SendChatMessage(AvatarMessage(frontend_config.netplay_avatar));
      avatar_told = true;
    }
    if ((!rules_told || ui.TakeRulesRequest()) && server) {
      ui.SetRules(rules);
      client.SendChatMessage(RulesMessage(rules));
      rules_told = true;
    }

    // Seats and spectators: the chat says who moved, and the host keeps
    // since when each one races or watches.
    const double clock = ui::LobbyClockSeconds();
    for (const NetPlay::Player &player : players) {
      const bool seated = player.controller_count > 0;
      const auto before = was_seated.find(player.pid);
      if (before != was_seated.end() && before->second != seated)
        ui.AddEvent(Format(seated ? Tr("%s takes a seat") : Tr("%s goes to watch"),
                           player.name.c_str()));
      auto &since = seated_since[player.pid];
      if (since.second == 0.0 || since.first != seated)
        since = {seated, clock};
    }
    was_seated.clear();
    for (const NetPlay::Player &player : players)
      was_seated[player.pid] = player.controller_count > 0;
    std::erase_if(seated_since, [&](const auto &entry) {
      return !was_seated.contains(entry.first);
    });
    std::vector<TurnMember> members;
    for (const NetPlay::Player &player : players) {
      members.push_back(
          {player.pid, player.controller_count,
           player.game_status == NetPlay::SyncIdentifierComparison::SameGame,
           seated_since[player.pid].second});
    }
    if (!countdown_from) {
      for (const NetPlay::Player &player : players) {
        const auto before = was_ready.find(player.pid);
        if (before != was_ready.end() && before->second != player.ready)
          window.Play(player.ready ? LobbySound::Ready : LobbySound::NotReady);
      }
    }
    was_ready.clear();
    for (const NetPlay::Player &player : players)
      was_ready[player.pid] = player.ready;

    if (ui.TakeStartRequest() && !countdown_from)
      countdown_from = now;
    double countdown_elapsed = 0.0;
    if (countdown_from) {
      countdown_elapsed =
          std::chrono::duration<double>(now - *countdown_from).count();
      const int step = ui::CountdownStep(countdown_elapsed);
      if (step >= 0 && step != countdown_heard) {
        window.PlayBeep(step == 0);
        countdown_heard = step;
      }
      if (step < 0 && !game_started) {
        game_started = true;
        client.StartGame(text::PathText(runtime_config.game_root) + "/sys/main.dol");
        // StartGame turns on an emulated Wii Remote for every seat. The seats
        // play on GameCube ports here, so the Wii Remotes go back off on every
        // machine alike (the current-run layer outranks netplay's settings).
        if (GAMECUBE_PORTS) {
          for (int i = 0; i < 4; ++i)
            Config::SetCurrent(Config::GetInfoForWiimoteSource(i),
                               WiimoteSource::None);
        }
      }
    }
    auto boot_data = ui.TakeBootData();
    if (boot_data) {
      detail::SetBootSessionData(std::move(boot_data));
      return true;
    }

    // What the lobby shows, from the client's and the server's state.
    LobbyView view;
    view.hosting = server != nullptr;
    if (server)
      view.cpu_core = CPUCoreLabel(detail::SelectedCPUCore());
    view.buffer = ui.BufferSize();
    view.automatic_buffer = server && options.buffer == "auto";
    view.invite_code = options.invite_code;
    view.router_port = server ? ui.RouterPortState() : RouterPort::Unknown;
    if (options.invite_code) {
      // A joining player's address is the host's code.
      view.code = server ? ui.InviteCode() : options.address;
      view.invite_server_failed = server && ui.InviteServerFailed();
    } else {
      view.addresses = addresses;
      if (!server)
        view.host_address =
            options.address + ':' + std::to_string(options.port);
    }
    const auto seat_of = [&](const NetPlay::Player &player) {
      LobbySeat seat;
      seat.taken = true;
      seat.pid = player.pid;
      seat.name = player.name;
      seat.ping = player.ping;
      seat.ready = player.ready;
      // Unknown until the player's copy of the game has been compared.
      seat.same_game =
          player.game_status == NetPlay::SyncIdentifierComparison::SameGame ||
          player.game_status == NetPlay::SyncIdentifierComparison::Unknown;
      seat.you = client.IsLocalPlayer(player.pid);
      seat.host = player.IsHost();
      seat.avatar = seat.you ? frontend_config.netplay_avatar : ui.AvatarOf(player.pid);
      return seat;
    };
    for (std::size_t i = 0; i < view.seats.size() && i < wiimote_mapping.size();
         ++i) {
      const auto player =
          std::ranges::find(players, wiimote_mapping[i], &NetPlay::Player::pid);
      if (wiimote_mapping[i] != 0 && player != players.end())
        view.seats[i] = seat_of(*player);
    }
    for (const NetPlay::Player &player : players) {
      if (!std::ranges::contains(wiimote_mapping, player.pid))
        view.spectators.push_back(seat_of(player));
    }
    view.free_seats = static_cast<std::size_t>(
        std::ranges::count(wiimote_mapping, NetPlay::PlayerId{0}));
    view.gamecube_ports = GAMECUBE_PORTS;
    const auto local_player =
        std::ranges::find_if(players, [&](const NetPlay::Player &player) {
          return client.IsLocalPlayer(player.pid);
        });
    // A spectator holds no seat: its controllers are for when it races.
    const bool watching =
        local_player != players.end() && local_player->controller_count == 0;
    view.watching = watching;
    view.your_pid = local_player != players.end() ? local_player->pid : 0;
    view.can_take_turns = server && !NextTurn(members).Empty();
    view.spectator_chat_private = ui.Rules().spectator_chat_private;
    std::size_t total_assigned = 0;
    for (const NetPlay::Player &player : players)
      total_assigned += player.controller_count;
    const std::size_t local_limit =
        watching ? 4 : std::min<std::size_t>(4, assigned + 4 - total_assigned);
    for (const ControllerOption &controller : available) {
      const bool selected =
          std::ranges::contains(options.controllers, controller.device);
      view.controllers.push_back(
          {controller.label, selected,
           selected || options.controllers.size() < local_limit});
    }
    view.local_ready = local_player != players.end() && local_player->ready;
    view.can_start = server && server->CanStart();
    view.status = ui.Status();
    view.error = ui.Error();
    view.chat = ui.Chat();
    view.avatars = window.Avatars();
    view.your_avatar = frontend_config.netplay_avatar;
    view.your_name = local_player != players.end() ? local_player->name
                                                   : frontend_config.netplay_nickname;

    LobbyActions actions =
        DrawLobby(view, lobby_state, window.Art(), window.Bold(),
                  window.Scale(), window.HasBackground(),
                  window.HasLayeredBackground(), window.Logo(), window.Digits());
    if (countdown_from) {
      ui::DrawLobbyCountdown(ImGui::GetForegroundDrawList(),
                             ImGui::GetIO().DisplaySize, countdown_elapsed,
                             window.Digits(), window.Bold(), window.Scale());
      actions = {};
    }
    if (actions.toggled_controller >= 0 &&
        static_cast<std::size_t>(actions.toggled_controller) < available.size())
      ToggleController(available[actions.toggled_controller], runtime_config,
                       frontend_config, options, client, watching);
    if (actions.toggle_ready)
      client.SetReady(!view.local_ready);
    if (actions.avatar && *actions.avatar != frontend_config.netplay_avatar) {
      // Kept in config.ini, and told to the room ("" tells it none).
      frontend_config.netplay_avatar = *actions.avatar;
      std::string ignored;
      SaveConfig(runtime_config.user_directory, frontend_config, &ignored);
      client.SendChatMessage(AvatarMessage(frontend_config.netplay_avatar));
    }
    if (!actions.sticker.empty() && ValidSticker(actions.sticker)) {
      client.SendChatMessage(StickerMessage(actions.sticker));
      ui.AddOwnSticker(local_player != players.end() ? local_player->name
                                                     : std::string(Tr("You")),
                       actions.sticker, frontend_config.netplay_avatar, watching);
    }
    if (!actions.chat.empty()) {
      client.SendChatMessage(actions.chat);
      ui.AddOwnChat(local_player != players.end() ? local_player->name
                                                  : std::string(Tr("You")),
                    actions.chat, frontend_config.netplay_avatar, watching);
    }
    // To watch, or to a seat: this computer asks for its own (all its
    // controllers to race); the host moves another player (one seat).
    if (actions.move) {
      const auto pid = static_cast<NetPlay::PlayerId>(actions.move->pid);
      const u8 seats = static_cast<u8>(options.controllers.size());
      if (client.IsLocalPlayer(pid))
        client.SetLocalControllerCount(actions.move->race ? seats : 0);
      else if (server)
        client.SetControllerCountFor(pid, actions.move->race ? 1 : 0);
    }
    // The next turn (lobby_room.hpp): the seats are freed first.
    if (actions.next_turn && server) {
      const TurnChange change = NextTurn(members);
      for (const unsigned pid : change.to_watch)
        client.SetControllerCountFor(static_cast<NetPlay::PlayerId>(pid), 0);
      for (const unsigned pid : change.to_race)
        client.SetControllerCountFor(static_cast<NetPlay::PlayerId>(pid), 1);
    }
    if (actions.spectator_chat_private && server) {
      rules.spectator_chat_private = *actions.spectator_chat_private;
      ui.SetRules(rules);
      client.SendChatMessage(RulesMessage(rules));
    }
    if (actions.start && server)
      server->RequestStartGame();
    // LEAVE, or the host's CLOSE ROOM: as closing the window.
    if (actions.leave)
      running = false;
    window.Present();

    if (ui.ConnectionLost())
      running = false;
  }
  return false;
}
} // namespace

int RunNetplayLobby(RuntimeConfig runtime_config, ConfigResult frontend_config,
                    NetplayOptions options) {
  if (options.controllers.empty())
    return static_cast<int>(NetplayExitCode::InvalidConfiguration);

  std::cerr << "netplay: initializing Dolphin services\n";
  UICommon::SetUserDirectory(text::PathText(runtime_config.user_directory));
  UICommon::Init();
  detail::SetExternalUICommon(true);
  // The lobby speaks the launcher's language (config.ini, or the system's).
  ActiveLanguage() = ResolveLanguage(frontend_config.language, SystemLanguageCode());

  Config::SetBase(Config::MAIN_CPU_THREAD, true);
  // The server sends the host's core to every player when the match starts,
  // so the host's choice in config.ini (Settings) is the one everyone plays.
  Config::SetBase(Config::MAIN_CPU_CORE, detail::SelectedCPUCore());
  Config::SetBase(Config::NETPLAY_SAVEDATA_LOAD, true);
  Config::SetBase(Config::NETPLAY_SAVEDATA_WRITE, true);
  Config::SetBase(Config::NETPLAY_SAVEDATA_SYNC_ALL_WII, false);
  Config::SetBase(Config::NETPLAY_SYNC_CODES, false);
  Config::SetBase(Config::NETPLAY_STRICT_SETTINGS_SYNC, true);
  Config::SetBase(Config::NETPLAY_NETWORK_MODE, std::string("fixeddelay"));
  Config::SetBase(Config::NETPLAY_USE_INDEX, false);
  // The host sends the Wii's 16:9 setting when the match starts, before
  // Runtime::Create runs, so the choice must already be in place here.
  detail::ApplyAspectRatio(runtime_config.graphics.aspect_ratio,
                           runtime_config.graphics.custom_aspect_width,
                           runtime_config.graphics.custom_aspect_height);

  auto game = std::make_shared<UICommon::GameFile>(
      text::PathText(runtime_config.game_root / "sys/main.dol"));
  if (!game->IsValid()) {
    detail::SetExternalUICommon(false);
    UICommon::Shutdown();
    return static_cast<int>(NetplayExitCode::InvalidConfiguration);
  }

  const GameInspectResult inspected =
      InspectGame(runtime_config.game_root, {.hash_assets = false});
  if (!inspected) {
    detail::SetExternalUICommon(false);
    UICommon::Shutdown();
    return static_cast<int>(NetplayExitCode::InvalidConfiguration);
  }
  // Every player's game files must match, so all of files/ is hashed. That
  // is several GB; each file's hash is remembered until the file changes, so
  // only the first lobby (or one after the files changed) reads them all.
  // Meanwhile the launcher's loading screen shows how far it has got, and
  // the log says it every 10%.
  const auto files_check_started = std::chrono::steady_clock::now();
  std::size_t files_read = 0;
  GameMetadata metadata = *inspected.metadata;
  int files_percent = -1;
  int files_logged = -1;
  const auto files_progress = [&](std::uintmax_t read, std::uintmax_t to_read) {
    const int percent = to_read == 0 ? 100 : static_cast<int>(read * 100 / to_read);
    if (files_percent < 0)
      std::cerr << "netplay: checking the game files, " << (to_read >> 20)
                << " MB to read (only the first time, or after they change)\n";
    if (percent != files_percent)
    {
      files_percent = percent;
      TellLauncherFilesChecked(percent);
    }
    if (percent / 10 > files_logged / 10 && percent < 100)
    {
      files_logged = percent;
      std::cerr << "netplay: game files checked: " << percent << "%\n";
    }
    return true;
  };
  const auto files_hash = CachedDirectorySha256(
      metadata.root / "files",
      runtime_config.user_directory / "Cache" / "game-files.sha256", &files_read,
      files_progress);
  if (!files_hash) {
    detail::SetExternalUICommon(false);
    UICommon::Shutdown();
    return static_cast<int>(NetplayExitCode::InvalidConfiguration);
  }
  metadata.assets_sha256 = *files_hash;
  std::cerr << "netplay: game files checked in "
            << std::chrono::duration_cast<std::chrono::milliseconds>(
                   std::chrono::steady_clock::now() - files_check_started)
                   .count()
            << " ms (" << files_read << " read)\n";
  std::cerr << "netplay: validating compatibility\n";
  NetPlay::SetCompatibilityFingerprint(
      CompatibilityFingerprint(runtime_config, metadata));
  std::cerr << "netplay: compatibility validated\n";

  SessionUI ui(game);
  const NetPlay::NetTraversalConfig direct{};
  // Invite codes come from the invite server (Dolphin's traversal server):
  // config.ini's invite_server, "host" or "host:port".
  NetPlay::NetTraversalConfig invite{};
  if (options.invite_code) {
    std::string invite_host = options.invite_server;
    u16 invite_port = INVITE_SERVER_PORT;
    if (const auto split = SplitHostAndPort(options.invite_server)) {
      invite_host = split->host;
      invite_port = split->port;
    }
    invite = NetPlay::NetTraversalConfig{true, invite_host, invite_port,
                                         INVITE_SERVER_ALT_PORT};
    std::cerr << "netplay: invite server " << invite_host << ':' << invite_port
              << '\n';
  }
  std::unique_ptr<NetPlay::NetPlayServer> server;
  std::unique_ptr<NetPlay::NetPlayClient> client;
  if (options.role == NetplayRole::Host) {
    std::cerr << "netplay: opening host on UDP port " << options.port
              << (options.invite_code ? " (invite code)" : " (direct IP)") << '\n';
    ui.SetHosting(true);
    server = std::make_unique<NetPlay::NetPlayServer>(
        options.port, false, &ui, options.invite_code ? invite : direct);
    if (!server->is_connected) {
      std::cerr << "netplay: UDP port " << options.port
                << " could not be opened (another program may be using it)\n";
      server.reset();
      detail::SetExternalUICommon(false);
      UICommon::Shutdown();
      return static_cast<int>(NetplayExitCode::Failed);
    }
    // Up to eight in the room: past the four seats, they watch.
    server->SetMaxPlayers(ROOM_PEOPLE);
    server->SetHostInputAuthority(false);
    server->SetAdaptiveBuffer(options.buffer == "auto");
    if (options.buffer != "auto")
      server->AdjustPadBufferSize(
          static_cast<unsigned int>(std::stoul(options.buffer)));
    server->ChangeGame(game->GetSyncIdentifier(),
                       inspected.metadata->game_name);
    client = std::make_unique<NetPlay::NetPlayClient>(
        "127.0.0.1", server->GetPort(), &ui, options.nickname, direct,
        static_cast<u8>(options.controllers.size()));
  } else {
    if (options.invite_code)
      std::cerr << "netplay: joining with an invite code\n";
    else if (ClassifyAddress("", options.address) == AddressKind::Public)
      std::cerr << "netplay: connecting to a public address (left out here), "
                   "UDP port "
                << options.port << '\n';
    else
      std::cerr << "netplay: connecting to " << options.address << ':'
                << options.port << '\n';
    // A code nobody answers to raises one of Dolphin's alerts, a message box
    // in English on Windows: only the log keeps it, with its reason ("timed
    // out connecting to the host"...), and the launcher explains the
    // failure.
    const auto connect_started = std::chrono::steady_clock::now();
    TakeQuietAlert();
    QuietAlerts() = true;
    client = std::make_unique<NetPlay::NetPlayClient>(
        options.address, options.port, &ui, options.nickname,
        options.invite_code ? invite : direct,
        static_cast<u8>(options.controllers.size()));
    QuietAlerts() = false;
    if (!client->IsConnected())
      std::cerr << "netplay: no connection after "
                << std::chrono::duration_cast<std::chrono::milliseconds>(
                       std::chrono::steady_clock::now() - connect_started)
                       .count()
                << " ms\n";
  }

  if (!client->IsConnected()) {
    const NetPlay::ConnectionError connection_error =
        client->GetConnectionError();
    // With an invite code: whether the invite server ever answered this
    // computer, and Dolphin's alert, if one came, tell why no one let it in.
    const bool invite_server_answered =
        Common::g_TraversalClient &&
        Common::g_TraversalClient->GetState() ==
            Common::TraversalClient::State::Connected;
    const NetplayExitCode invite_failure =
        InviteFailure(TakeQuietAlert(), invite_server_answered);
    if (options.invite_code &&
        connection_error == NetPlay::ConnectionError::NoError)
      std::cerr << "netplay: invite code: "
                << (invite_failure == NetplayExitCode::InviteCodeFailed
                        ? "no room has it"
                    : invite_failure == NetplayExitCode::InviteHostSilent
                        ? "the room's host did not answer the invite server"
                    : invite_failure == NetplayExitCode::InviteServerUnreachable
                        ? "the invite server did not answer"
                        : "the room answered, but the two computers could not "
                          "reach each other")
                << '\n';
    client.reset();
    server.reset();
    detail::SetExternalUICommon(false);
    UICommon::Shutdown();
    switch (connection_error) {
    case NetPlay::ConnectionError::VersionMismatch:
      return static_cast<int>(NetplayExitCode::VersionMismatch);
    case NetPlay::ConnectionError::CompatibilityMismatch:
      return static_cast<int>(NetplayExitCode::CompatibilityMismatch);
    case NetPlay::ConnectionError::RoomFull:
      return static_cast<int>(NetplayExitCode::RoomFull);
    case NetPlay::ConnectionError::GameRunning:
      return static_cast<int>(NetplayExitCode::GameRunning);
    case NetPlay::ConnectionError::ServerFull:
      return static_cast<int>(NetplayExitCode::ServerFull);
    case NetPlay::ConnectionError::NameTooLong:
      return static_cast<int>(NetplayExitCode::NicknameRejected);
    case NetPlay::ConnectionError::NoError:
      return static_cast<int>(options.invite_code
                                  ? invite_failure
                                  : NetplayExitCode::HostUnavailable);
    }
  }
  ui.SetClient(client.get());
  std::cerr << "netplay: connected; opening lobby\n";
  // Friends in other houses reach the host through its router: asked to open
  // the room's port meanwhile, in the background.
  if (server)
    ui.OpenRouterPort(server->GetPort());

  int result = 0;
  bool remain = true;
  while (remain) {
    LobbyWindow window;
    const bool boot = RunLobbyWindow(window, runtime_config, frontend_config,
                                     options, ui, *client, server.get());
    if (!boot)
      break;

    // The lobby stays, on GO, until the game's window opens, so nothing of
    // the desktop shows between the two (in fullscreen above all).
    RuntimeConfig game_config = runtime_config;
    // The game's ports this computer's players hold, in order (none when
    // watching): the mods' meters and sounds follow them.
    game_config.netplay = true;
    game_config.netplay_ports.clear();
    const auto pad_map = client->GetPadMapping();
    for (std::size_t port = 0; port < pad_map.size(); ++port) {
      if (pad_map[port] == client->GetLocalPlayerId())
        game_config.netplay_ports.push_back(static_cast<int>(port));
    }
    game_config.window_opening = [&window,
                                  opening = runtime_config.window_opening] {
      window.Close();
      if (opening)
        opening();
    };
    auto created = Runtime::Create(game_config);
    window.Close();
    if (!created) {
      result = 1;
      break;
    }
    ui.SetRuntime(created.runtime.get());
    const RuntimeRunResult run_result = created.runtime->Run();
    ui.SetRuntime(nullptr);
    client->Stop();
    client->StopGame();
    created.runtime.reset();
    ui.ClearReadyState();
    if (run_result.error)
      result = 1;
    // Quit game in the in-game menu closes the lobby and the launcher too.
    if (run_result.reason == RuntimeExitReason::Quit) {
      result = RUNNER_EXIT_QUIT;
      break;
    }
    remain = !ui.ConnectionLost();
  }

  client.reset();
  server.reset();
  ui.CloseRouterPort();
  detail::SetExternalUICommon(false);
  UICommon::Shutdown();
  return result;
}
} // namespace moderngekko::frontend
