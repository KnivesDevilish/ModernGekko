#pragma once

// The Netplay lobby window, with the launcher's look: the lobby artwork on the
// left and, on the right, the addresses to invite friends with, the four
// controller seats, this computer's controllers and the Ready/Start buttons.
//
// It is drawn from plain data (LobbyView) and reports what was clicked
// (LobbyActions), so it needs nothing from Dolphin: netplay_session.cpp fills
// the view from the netplay client and server every frame and carries out the
// actions.

#include "launcher_arcade.hpp"
#include "launcher_text.hpp"
#include "launcher_ui.hpp"
#include "netplay_address.hpp"
#include "netplay_router.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace moderngekko::frontend::ui
{
// One address of this computer, and the network it works on.
struct LobbyAddress
{
  AddressKind kind = AddressKind::Home;
  std::string address;  // "ip:port"

  bool operator==(const LobbyAddress&) const = default;
};

// A controller seat (P1 to P4), or a connected player who holds none.
struct LobbySeat
{
  bool taken = false;
  std::string name;
  unsigned ping = 0;
  bool ready = false;
  bool same_game = true;
  bool you = false;   // a player on this computer
  bool host = false;  // the player who opened the room
};

// A gamepad connected to this computer.
struct LobbyController
{
  std::string label;
  bool selected = false;
  bool enabled = true;  // false when every free seat is already taken
};

// A line of the lobby's chat: a player's message ("name: message"), yours,
// or something that happened (someone joined or left).
struct LobbyChatLine
{
  std::string text;
  bool yours = false;
  bool event = false;
};

struct LobbyView
{
  bool hosting = false;
  std::string cpu_core;  // the host's core; a client plays whichever the host picked
  unsigned buffer = 0;
  bool automatic_buffer = false;
  // Friends join with an invite code instead of an address.
  bool invite_code = false;
  std::string code;                     // the room's code; empty while the host waits for it
  bool invite_server_failed = false;    // host: the invite server stopped answering
  std::vector<LobbyAddress> addresses;  // host with an address: this computer's addresses
  RouterPort router_port = RouterPort::Unknown;  // host: what its router did with the port
  std::string host_address;             // client with an address: the one it connected to
  std::array<LobbySeat, 4> seats;       // P1 to P4
  std::vector<LobbySeat> without_seat;  // connected players who hold no seat
  bool gamecube_ports = true;           // seats play on GameCube ports, not Wii Remotes
  std::vector<LobbyController> controllers;
  bool local_ready = false;
  bool can_start = false;
  std::string status;  // the last netplay event, such as "Player2 joined"
  std::string error;
  std::vector<LobbyChatLine> chat;  // oldest first
};

// What the lobby remembers between frames.
struct LobbyState
{
  bool show_addresses = false;  // addresses and codes hidden until asked, for streams
  std::string copied;           // the address or code copied last...
  double copied_at = -1.0e9;    // ...and when, in ImGui::GetTime() seconds
  std::array<char, 200> chat_input{};  // the message being written
  std::size_t chat_seen = 0;           // lines shown: more go to the bottom
};

struct LobbyActions
{
  bool toggle_ready = false;
  bool start = false;
  int toggled_controller = -1;  // index into LobbyView::controllers
  std::string chat;             // a message to send
};

inline constexpr ImVec4 LOBBY_AMBER(1.0f, 0.75f, 0.3f, 1.0f);
inline constexpr ImVec4 LOBBY_RED(1.0f, 0.42f, 0.38f, 1.0f);
inline constexpr ImVec4 LOBBY_FREE_SEAT(0.5f, 0.5f, 0.52f, 1.0f);
inline constexpr ImVec4 LOBBY_DARK_TEXT(0.04f, 0.05f, 0.02f, 1.0f);

// Where an address works, as the invite section labels it.
inline const char* LobbyAddressLabel(AddressKind kind)
{
  switch (kind)
  {
  case AddressKind::Tailscale:
    return Tr("Internet (Tailscale)");
  case AddressKind::Public:
    return Tr("Internet (public)");
  default:
    return Tr("At home");
  }
}

// The Show/Hide switch on the right of a section's heading line.
inline void DrawShowAddressesSwitch(LobbyState& state)
{
  const char* label = state.show_addresses ? Tr("Hide") : Tr("Show");
  ImGui::SameLine();
  const ImVec2 padding(ImGui::GetStyle().FramePadding.x * 0.6f, 0.0f);
  const float width = ImGui::CalcTextSize(label).x + padding.x * 2.0f;
  const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
  ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), right - width));
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, padding);
  ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.0f, 1.0f, 1.0f, 0.06f));
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(1.0f, 1.0f, 1.0f, 0.10f));
  ImGui::PushStyleColor(ImGuiCol_Text, LAUNCHER_ACCENT);
  if (ImGui::Button((std::string(label) + "##show_addresses").c_str()))
    state.show_addresses = !state.show_addresses;
  ImGui::PopStyleColor(4);
  ImGui::PopStyleVar();
}

// The address as the lobby shows it: hidden unless Show was clicked.
inline std::string LobbyShownAddress(const LobbyState& state, const std::string& address)
{
  return state.show_addresses ? SpacedAddress(address) : MaskedAddress(address);
}

// Copy at the right end of the current line (right is the line's end, from
// GetCursorPosX() + GetContentRegionAvail().x at its start). It puts value on
// the clipboard even while it is hidden, and says Copied for a moment.
inline void DrawCopyButton(const std::string& value, float right, LobbyState& state)
{
  const bool copied = state.copied == value && ImGui::GetTime() - state.copied_at < 1.5;
  const float width =
      std::max(ImGui::CalcTextSize(Tr("Copy")).x, ImGui::CalcTextSize(Tr("Copied")).x) +
      ImGui::GetStyle().FramePadding.x * 2.0f;
  ImGui::SameLine(std::max(ImGui::GetCursorPosX(), right - width));
  ImGui::PushID(value.c_str());
  if (copied)
    ImGui::PushStyleColor(ImGuiCol_Text, LAUNCHER_ACCENT);
  if (ImGui::Button(copied ? Tr("Copied") : Tr("Copy"), ImVec2(width, 0.0f)))
  {
    ImGui::SetClipboardText(value.c_str());
    state.copied = value;
    state.copied_at = ImGui::GetTime();
  }
  if (copied)
    ImGui::PopStyleColor();
  ImGui::PopID();
}

// One address on one line: where it works, the address, and Copy ("ip:port").
inline void DrawAddressRow(const char* label, const std::string& address, float label_width,
                           LobbyState& state)
{
  const float start = ImGui::GetCursorPosX();
  const float right = start + ImGui::GetContentRegionAvail().x;
  ImGui::AlignTextToFramePadding();
  ImGui::TextDisabled("%s", label);
  ImGui::SameLine(start + label_width);
  ImGui::TextUnformatted(LobbyShownAddress(state, address).c_str());
  DrawCopyButton(address, right, state);
}

// "a1b2c3d4" -> "a1b2 c3d4", easier to read out; hidden, eight bullets.
inline std::string LobbyShownCode(const LobbyState& state, const std::string& code)
{
  if (!state.show_addresses)
  {
    constexpr std::string_view four = "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2";
    return std::string(four) + " " + std::string(four);
  }
  return code.size() == 8 ? code.substr(0, 4) + " " + code.substr(4) : code;
}

// The invite code on one line: the label, the code in large type, and Copy
// when copy is set (the host's own room).
inline void DrawInviteCodeRow(const std::string& code, bool copy, LobbyState& state, ImFont* bold,
                              float scale)
{
  const float start = ImGui::GetCursorPosX();
  const float right = start + ImGui::GetContentRegionAvail().x;
  ImGui::AlignTextToFramePadding();
  ImGui::TextDisabled("%s", Tr("Invite code"));
  ImGui::SameLine(start + ImGui::CalcTextSize(Tr("Invite code")).x + 24.0f * scale);
  ImGui::PushFont(bold, ImGui::GetStyle().FontSizeBase * 1.2f);
  ImGui::TextUnformatted(LobbyShownCode(state, code).c_str());
  ImGui::PopFont();
  if (copy)
    DrawCopyButton(code, right, state);
}

// One row of the players table: the seat's port, the player, ping and state.
inline void DrawSeatRow(const char* port, bool seated, const LobbySeat& seat, ImFont* bold,
                        float scale)
{
  ImGui::TableNextRow(ImGuiTableRowFlags_None, ImGui::GetFrameHeight());
  ImGui::TableNextColumn();
  DrawStatusPill(port, seated && seat.taken ? LAUNCHER_ACCENT : LOBBY_FREE_SEAT, scale, false);
  // Text level with the pills' labels.
  const float text_offset = 3.0f * scale;
  ImGui::TableNextColumn();
  ImGui::SetCursorPosY(ImGui::GetCursorPosY() + text_offset);
  if (!seat.taken)
  {
    ImGui::TextDisabled("%s", Tr("Free"));
    return;
  }
  ImGui::PushFont(bold, 0.0f);
  ImGui::TextUnformatted(seat.name.c_str());
  ImGui::PopFont();
  const char* tag = seat.you ? Tr("(you)") : seat.host ? Tr("(host)") : nullptr;
  if (tag)
  {
    ImGui::SameLine();
    ImGui::TextDisabled("%s", tag);
  }
  ImGui::TableNextColumn();
  ImGui::SetCursorPosY(ImGui::GetCursorPosY() + text_offset);
  const ImVec4 ping_color =
      seat.ping < 60 ? LAUNCHER_ACCENT : seat.ping < 120 ? LOBBY_AMBER : LOBBY_RED;
  ImGui::TextColored(ping_color, "%u ms", seat.ping);
  ImGui::TableNextColumn();
  if (!seat.same_game)
    DrawStatusPill(Tr("OTHER GAME"), LOBBY_RED, scale, false);
  else
    DrawStatusPill(seat.ready ? Tr("READY") : Tr("NOT READY"),
                   seat.ready ? LAUNCHER_ACCENT : LOBBY_AMBER, scale, false);
}

enum class LobbyButtonLook
{
  Primary,  // the next thing to do: lime, dark label
  Ready,    // Ready, which clicking again cancels: dark green, lime label
  Plain,    // Start while it can't be used yet
};

inline bool DrawLobbyButton(const char* label, ImVec2 size, LobbyButtonLook look, ImFont* bold)
{
  int colors = 4;
  switch (look)
  {
  case LobbyButtonLook::Primary:
    ImGui::PushStyleColor(ImGuiCol_Button, LAUNCHER_ACCENT);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 1.0f, 0.40f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.62f, 0.90f, 0.10f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, LOBBY_DARK_TEXT);
    break;
  case LobbyButtonLook::Ready:
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.19f, 0.06f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.18f, 0.25f, 0.08f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.22f, 0.30f, 0.09f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, LAUNCHER_ACCENT);
    break;
  case LobbyButtonLook::Plain:
    colors = 0;
    break;
  }
  ImGui::PushFont(bold, ImGui::GetStyle().FontSizeBase * 1.1f);
  const bool clicked = ImGui::Button(label, size);
  ImGui::PopFont();
  ImGui::PopStyleColor(colors);
  return clicked;
}

// Host: whether friends in other houses can reach this computer, from what
// its router said (netplay_router.hpp). Nothing when no router answered.
inline void DrawRouterPortLine(RouterPort router_port)
{
  switch (router_port)
  {
  case RouterPort::Checking:
    ImGui::TextDisabled("%s", Tr("Checking your router..."));
    break;
  case RouterPort::Opened:
    ImGui::TextColored(LAUNCHER_ACCENT, "%s",
                       Tr("Your router opened the port: friends can reach you."));
    break;
  case RouterPort::Shared:
    ImGui::TextColored(LOBBY_AMBER, "%s",
                       Tr("Shared connection (CGNAT): if friends can't get in, let another "
                          "player host."));
    break;
  case RouterPort::Refused:
    ImGui::TextColored(LOBBY_AMBER, "%s",
                       Tr("Your router kept the port closed: if friends can't get in, let "
                          "another player host."));
    break;
  case RouterPort::Unknown:
    break;
  }
}

// The lobby's title, large and dark, over the light background's left part
// (`width` wide, from the cursor; the background puts its picture under it):
// centred in that width, the top of its capitals level with the top of the
// card beside it, and leaning forward, as the game's own titles do. A narrow
// window gets a smaller title.
inline void DrawLobbyTitle(float width, ImFont* bold)
{
  static constexpr const char* TITLE = "NETPLAY";
  static constexpr float LEAN = 0.2f;  // sideways per pixel up (about 11 degrees)
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  float size = ImGui::GetStyle().FontSizeBase * 3.6f;
  ImGui::PushFont(bold, size);
  const float widest = width * 0.85f;
  if (const float wide = ImGui::CalcTextSize(TITLE).x; wide > widest)
  {
    ImGui::PopFont();
    size *= widest / wide;
    ImGui::PushFont(bold, size);
  }
  const ImFontGlyph* capital = ImGui::GetFontBaked()->FindGlyphNoFallback('N');
  const float capitals_top = capital ? capital->Y0 : 0.0f;
  const float baseline = capital ? capital->Y1 : ImGui::GetFontSize() * 0.8f;
  const ImVec2 extent = ImGui::CalcTextSize(TITLE);
  // Leaning moves the top of the capitals right; half of that back, so the
  // title still looks centred.
  const ImVec2 position(origin.x + (width - extent.x) * 0.5f -
                            (baseline - capitals_top) * LEAN * 0.5f,
                        origin.y - capitals_top);
  ImDrawList* draw_list = ImGui::GetWindowDrawList();
  const int first_vertex = draw_list->VtxBuffer.Size;
  draw_list->AddText(position, IM_COL32(17, 17, 19, 255), TITLE);
  // The lean: each point of the letters goes right by how far it is above
  // the baseline.
  for (int i = first_vertex; i < draw_list->VtxBuffer.Size; ++i)
    draw_list->VtxBuffer[i].pos.x += (position.y + baseline - draw_list->VtxBuffer[i].pos.y) * LEAN;
  ImGui::PopFont();
}

// Speed lines across a part of the window (from min to max), running right
// like the riders: thin teal streaks, the room's colour, brighter at their
// head, each in its own lane at its own speed.
inline void DrawLobbyStreaks(ImDrawList* list, ImVec2 min, ImVec2 max, double seconds,
                             float scale)
{
  static constexpr int STREAKS = 11;
  const float width = max.x - min.x;
  const float height = max.y - min.y;
  if (width <= 0.0f || height <= 0.0f)
    return;
  list->PushClipRect(min, max, true);
  for (int i = 0; i < STREAKS; ++i)
  {
    // Lanes and speeds that don't line up: a streak every 1.2 to 2.4 s.
    const float lane = std::fmod(0.07f + static_cast<float>(i) * 0.618034f, 1.0f);
    const float period = 1.2f + 0.2f * static_cast<float>((i * 5) % 7);
    const float length = (110.0f + 30.0f * static_cast<float>((i * 3) % 5)) * scale;
    const float thick = (i % 3 == 0 ? 2.5f : 1.5f) * scale;
    const float at = static_cast<float>(std::fmod(seconds / period + i * 0.37, 1.0));
    const float head = min.x - length + (width + length * 2.0f) * at;
    const float y = min.y + height * lane;
    const ImU32 clear = IM_COL32(40, 170, 175, 0);
    const ImU32 bright = IM_COL32(40, 170, 175, i % 3 == 0 ? 170 : 115);
    list->AddRectFilledMultiColor(ImVec2(head - length, y), ImVec2(head, y + thick), clear,
                                  bright, bright, clear);
  }
  list->PopClipRect();
}

// The lobby's title with the title screen's scene: its logo, floating a
// little, over NETPLAY in dark leaning capitals on a green-yellow band, and
// what the lobby is for under it, in the open part of the window
// (`width` x `height` from the cursor), the speed lines running behind.
inline void DrawLobbyHeading(float width, float height, const LauncherImage& logo, ImFont* bold,
                             float scale)
{
  namespace arcade = frontend::ui::arcade;
  ImDrawList* list = ImGui::GetWindowDrawList();
  const ImVec2 origin = ImGui::GetCursorScreenPos();
  const double seconds = ImGui::GetTime();
  const float base = ImGui::GetStyle().FontSizeBase;

  // The band's and the line's sizes, then the logo as large as the rest
  // leaves room for.
  const char* title = "NETPLAY";
  const std::string subtitle = arcade::Capitals(Tr("Online multiplayer \xC2\xB7 up to 4 players"));
  float title_size = base * 2.6f;
  const float widest = width * 0.8f;
  if (const float wide = arcade::TextSize(bold, title_size, title).x; wide > widest)
    title_size *= widest / wide;
  float subtitle_size = base * 0.95f;
  if (const float wide = arcade::TextSize(bold, subtitle_size, subtitle.c_str()).x; wide > width)
    subtitle_size *= width / wide;
  const ImVec2 title_extent = arcade::TextSize(bold, title_size, title);
  const ImVec2 subtitle_extent = arcade::TextSize(bold, subtitle_size, subtitle.c_str());
  const float band_height = title_extent.y * 1.05f;
  const float gap = 10.0f * scale;
  const float lower = band_height + gap + subtitle_extent.y;

  const ImVec2 part_min = logo.content_min;
  const ImVec2 part_max = logo.content_max;
  const float part_aspect =
      part_max.x > part_min.x ? logo.aspect * (part_max.y - part_min.y) / (part_max.x - part_min.x)
                              : 0.0f;
  float logo_width = width * 0.9f;
  if (part_aspect > 0.0f)
    logo_width = std::min(logo_width, (height - lower - gap * 2.0f) / part_aspect);
  const bool with_logo = logo.texture && part_aspect > 0.0f && logo_width >= 120.0f * scale;
  const float logo_height = with_logo ? logo_width * part_aspect : 0.0f;
  const float total = logo_height + (with_logo ? gap * 2.0f : 0.0f) + lower;
  float y = origin.y + std::max(0.0f, (height - total) * 0.5f);

  DrawLobbyStreaks(list, origin, ImVec2(origin.x + width, origin.y + height), seconds, scale);
  if (with_logo)
  {
    // Up and down by 4 pixels every 3.4 seconds, as the title screen's
    // riders float.
    const float bob = std::sin(static_cast<float>(seconds) * 6.2831853f / 3.4f) * 4.0f * scale;
    const float x = origin.x + (width - logo_width) * 0.5f;
    list->AddImage(ImTextureRef(static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(logo.texture))),
                   ImVec2(x, y + bob), ImVec2(x + logo_width, y + bob + logo_height), part_min,
                   part_max);
    y += logo_height + gap * 2.0f;
  }
  // NETPLAY on its band, centred, the band leaning like the letters.
  const float pad = title_size * 0.32f;
  const float band_width = title_extent.x + pad * 2.0f;
  const float band_x = origin.x + (width - band_width) * 0.5f;
  arcade::AddLeaningBand(list, ImVec2(band_x, y), ImVec2(band_x + band_width, y + band_height),
                         arcade::Colour(arcade::CHART), 0.3f);
  arcade::AddLeaningText(list, bold, title_size,
                         ImVec2(band_x + pad - title_size * 0.08f,
                                y + (band_height - title_extent.y) * 0.5f),
                         arcade::Colour(arcade::INK), title, 0.16f);
  y += band_height + gap;
  arcade::AddLeaningText(list, bold, subtitle_size,
                         ImVec2(origin.x + (width - subtitle_extent.x) * 0.5f, y),
                         IM_COL32(17, 52, 56, 235), subtitle.c_str(), 0.16f);
}

// A thin green-yellow edge down the left of the card just begun (BeginChild),
// as the launcher's description strip and FPS counter have.
inline void DrawCardEdge(float scale)
{
  const ImVec2 min = ImGui::GetWindowPos();
  const ImVec2 max(min.x + 3.0f * scale, min.y + ImGui::GetWindowHeight());
  ImDrawList* list = ImGui::GetWindowDrawList();
  list->PushClipRect(min, ImVec2(min.x + ImGui::GetWindowWidth(), max.y), false);
  list->AddRectFilled(min, max, ImGui::GetColorU32(LAUNCHER_ACCENT), 14.0f * scale,
                      ImDrawFlags_RoundCornersLeft);
  list->PopClipRect();
}

// The chat, at the cursor, `log_height` of messages (newest at the bottom,
// yours in the accent colour, players joining and leaving dimmed) and a line
// to write in: Enter or SEND sends it (LobbyActions::chat).
inline void DrawLobbyChat(const LobbyView& view, LobbyState& state, LobbyActions& actions,
                          float log_height)
{
  const ImGuiStyle& style = ImGui::GetStyle();
  ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.22f));
  ImGui::BeginChild("##chat_log", ImVec2(0.0f, log_height), ImGuiChildFlags_None);
  ImGui::PushTextWrapPos(0.0f);
  if (view.chat.empty())
    ImGui::TextDisabled("%s", Tr("No messages yet."));
  for (const LobbyChatLine& line : view.chat)
  {
    if (line.event)
      ImGui::TextDisabled("%s", line.text.c_str());
    else if (line.yours)
      ImGui::TextColored(LAUNCHER_ACCENT, "%s", line.text.c_str());
    else
      ImGui::TextUnformatted(line.text.c_str());
  }
  ImGui::PopTextWrapPos();
  if (view.chat.size() != state.chat_seen)
  {
    ImGui::SetScrollHereY(1.0f);
    state.chat_seen = view.chat.size();
  }
  ImGui::EndChild();
  ImGui::PopStyleColor();
  const float send_width = ImGui::CalcTextSize(Tr("SEND")).x + style.FramePadding.x * 4.0f;
  ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - send_width - style.ItemSpacing.x);
  const bool entered = ImGui::InputTextWithHint("##chat_input", Tr("Write a message"),
                                                state.chat_input.data(), state.chat_input.size(),
                                                ImGuiInputTextFlags_EnterReturnsTrue);
  if (entered)
    ImGui::SetKeyboardFocusHere(-1);  // keep writing
  ImGui::SameLine();
  const bool clicked = ImGui::Button(Tr("SEND"), ImVec2(send_width, 0.0f));
  if ((entered || clicked) && state.chat_input[0] != '\0')
  {
    actions.chat = state.chat_input.data();
    state.chat_input.fill('\0');
  }
}

// The whole lobby window, filling the SDL window. over_background: a
// background picture is drawn under it (lobby-background.png), so the
// window lets it show; the panels keep their colour. on_card: that
// background is a light one (the title screen's scene, or the one in layers,
// lobby-background/): its left part is left to be seen, with the lobby's
// title over it, and the lobby goes on a dark card beside it, where its text
// can be read. logo: with the title screen's scene, the title is its logo
// over NETPLAY on a band (DrawLobbyHeading) instead of NETPLAY alone.
inline LobbyActions DrawLobby(const LobbyView& view, LobbyState& state, const LauncherImage& art,
                              ImFont* bold, float scale, bool over_background = false,
                              bool on_card = false, const LauncherImage* logo = nullptr)
{
  LobbyActions actions;
  const ImGuiStyle& style = ImGui::GetStyle();
  const ImGuiViewport* viewport = ImGui::GetMainViewport();
  ImGui::SetNextWindowPos(viewport->WorkPos);
  ImGui::SetNextWindowSize(viewport->WorkSize);
  if (over_background)
    ImGui::SetNextWindowBgAlpha(0.0f);
  // On the card: a margin all round, so the background frames it; thinner
  // in a short window (a small screen), where the lobby needs the height.
  const bool roomy = viewport->WorkSize.y >= 660.0f * scale;
  const float margin = (roomy ? 28.0f : 12.0f) * scale;
  if (on_card)
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(margin, margin));
  ImGui::Begin("Netplay", nullptr,
               ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                   ImGuiWindowFlags_NoSavedSettings);
  if (on_card)
    ImGui::PopStyleVar();

  // Left: the artwork, as tall as the window. A narrow window shrinks it
  // (never crops it) so the lobby keeps a usable width, and hides it when it
  // would be too small to make out.
  const float height = ImGui::GetContentRegionAvail().y;
  const float gap = 18.0f * scale;
  bool art_drawn = false;
  if (art.texture && art.aspect > 0.0f)
  {
    const float room = ImGui::GetContentRegionAvail().x - gap - 480.0f * scale;
    const float width = std::min(height / art.aspect, room);
    if (width >= 160.0f * scale)
    {
      const ImVec2 size(width, width * art.aspect);
      const ImVec2 position = ImGui::GetCursorScreenPos();
      ImGui::GetWindowDrawList()->AddImageRounded(
          ImTextureRef(static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(art.texture))),
          position, ImVec2(position.x + size.x, position.y + size.y), ImVec2(0.0f, 0.0f),
          ImVec2(1.0f, 1.0f), IM_COL32_WHITE, style.ChildRounding);
      ImGui::Dummy(ImVec2(size.x, height));
      ImGui::SameLine(0.0f, gap);
      art_drawn = true;
    }
  }
  // On the card, without artwork: the background's left part, with its
  // picture, stays clear, while the lobby keeps a usable width. The title
  // goes there, over the picture, and not on the card as well.
  bool title_outside = false;
  bool chat_outside = false;
  if (on_card && !art_drawn)
  {
    const float available = ImGui::GetContentRegionAvail().x;
    const float open = std::min(available * 0.4f, available - 560.0f * scale - gap);
    if (open >= 120.0f * scale)
    {
      const ImVec2 column = ImGui::GetCursorPos();
      const bool chat_beside = open >= 240.0f * scale;
      const float chat_height = std::min(height * 0.52f, 330.0f * scale);
      if (logo && logo->texture)
        DrawLobbyHeading(open, chat_beside ? height - chat_height - gap : height, *logo, bold,
                         scale);
      else
        DrawLobbyTitle(open, bold);
      // The chat, at the bottom of that part, on a card like the lobby's,
      // leaving the picture above it.
      if (chat_beside)
      {
        ImGui::SetCursorPos(ImVec2(column.x, column.y + height - chat_height));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.067f, 0.067f, 0.075f, 0.88f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f * scale, 12.0f * scale));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 14.0f * scale);
        ImGui::BeginChild("##chat_card", ImVec2(open, chat_height),
                          ImGuiChildFlags_NavFlattened | ImGuiChildFlags_AlwaysUseWindowPadding);
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor();
        if (logo && logo->texture)
          DrawCardEdge(scale);
        ImGui::TextDisabled("%s", Tr("CHAT"));
        DrawLobbyChat(view, state, actions,
                      ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing());
        ImGui::EndChild();
        chat_outside = true;
      }
      ImGui::SetCursorPos(column);
      ImGui::Dummy(ImVec2(open, height));
      ImGui::SameLine(0.0f, gap);
      title_outside = true;
    }
  }

  // Right: the lobby, on the background or on its card.
  const ImVec2 card_padding = roomy ? ImVec2(22.0f * scale, 18.0f * scale)
                                    : ImVec2(16.0f * scale, 10.0f * scale);
  if (on_card)
  {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.067f, 0.067f, 0.075f, 0.88f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, card_padding);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 14.0f * scale);
  }
  else
  {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
  }
  ImGui::BeginChild("##lobby", ImVec2(0.0f, height),
                    ImGuiChildFlags_NavFlattened |
                        (on_card ? ImGuiChildFlags_AlwaysUseWindowPadding : 0));
  if (on_card)
    ImGui::PopStyleVar(2);
  ImGui::PopStyleColor();
  if (on_card && logo && logo->texture)
    DrawCardEdge(scale);

  const char* role = view.hosting ? Tr("HOST") : Tr("CONNECTED");
  const std::string core = view.hosting
                               ? Format(Tr("CPU core for every player: %s"), view.cpu_core.c_str())
                               : std::string(Tr("CPU core: the host's choice"));
  const std::string buffer = Format(Tr("Input buffer: %u frames%s"), view.buffer,
                                    view.automatic_buffer ? " (auto)" : "");
  if (title_outside)
  {
    // The title is beside the card: the card starts with the settings, and
    // the role at their right.
    const ImVec2 line = ImGui::GetCursorPos();
    DrawStatusPill(role, LAUNCHER_ACCENT, scale, true);
    const float role_left = ImGui::GetItemRectMin().x - ImGui::GetWindowPos().x;
    const float below_role = ImGui::GetCursorPosY();
    ImGui::SetCursorPos(line);
    ImGui::AlignTextToFramePadding();
    ImGui::PushTextWrapPos(role_left - style.ItemSpacing.x * 2.0f);
    ImGui::TextDisabled("%s  \xC2\xB7  %s", core.c_str(), buffer.c_str());
    ImGui::PopTextWrapPos();
    ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), below_role));
  }
  else
  {
    ImGui::PushFont(bold, style.FontSizeBase * 1.35f);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Netplay");
    ImGui::PopFont();
    ImGui::SameLine();
    DrawStatusPill(role, LAUNCHER_ACCENT, scale, true);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s  \xC2\xB7  %s", core.c_str(), buffer.c_str());
    ImGui::PopTextWrapPos();
  }
  ImGui::Spacing();

  if (view.hosting && view.invite_code)
  {
    BeginSection("##invite", Tr("INVITE YOUR FRIENDS"));
    // A code the server has since forgotten no longer brings anyone in, so
    // a failure hides it.
    const bool code_works = !view.code.empty() && !view.invite_server_failed;
    if (code_works)
      DrawShowAddressesSwitch(state);
    ImGui::PushTextWrapPos(0.0f);
    if (view.invite_server_failed)
    {
      ImGui::TextColored(LOBBY_RED, "%s",
                         Tr("The invite server did not answer. Check the internet connection, "
                            "or close the room and host with Direct IP."));
    }
    else if (code_works)
    {
      DrawInviteCodeRow(view.code, true, state, bold, scale);
      ImGui::TextDisabled("%s", Tr("Your friends type it in Join Netplay, under Invite code. "
                                   "Anyone who sees it can join: keep it off your stream."));
      DrawRouterPortLine(view.router_port);
    }
    else
    {
      ImGui::AlignTextToFramePadding();
      ImGui::TextDisabled("%s", Tr("Asking the invite server for a code..."));
    }
    ImGui::PopTextWrapPos();
    EndSection();
  }
  else if (view.hosting)
  {
    BeginSection("##invite", Tr("INVITE YOUR FRIENDS"));
    if (!view.addresses.empty())
      DrawShowAddressesSwitch(state);
    float label_width = 0.0f;
    for (const LobbyAddress& address : view.addresses)
      label_width = std::max(label_width, ImGui::CalcTextSize(LobbyAddressLabel(address.kind)).x);
    label_width += 24.0f * scale;
    for (const LobbyAddress& address : view.addresses)
      DrawAddressRow(LobbyAddressLabel(address.kind), address.address, label_width, state);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", view.addresses.empty()
                                  ? Tr("No network found. Connect this computer to your Wi-Fi "
                                       "or to Tailscale.")
                                  : Tr("Your friends type this address in Join Netplay."));
    if (!view.addresses.empty())
      DrawRouterPortLine(view.router_port);
    ImGui::PopTextWrapPos();
    EndSection();
  }
  else
  {
    BeginSection("##host", Tr("HOST"));
    DrawShowAddressesSwitch(state);
    if (view.invite_code)
      DrawInviteCodeRow(view.code, false, state, bold, scale);
    else
      ImGui::TextUnformatted(LobbyShownAddress(state, view.host_address).c_str());
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", Tr("Waiting for the host to start the match."));
    ImGui::PopTextWrapPos();
    EndSection();
  }

  const int taken = static_cast<int>(
      std::ranges::count_if(view.seats, [](const LobbySeat& seat) { return seat.taken; }));
  BeginSection("##players", Format(Tr("PLAYERS  \xC2\xB7  %d / 4"), taken).c_str());
  if (ImGui::BeginTable("##players_table", 4, ImGuiTableFlags_None))
  {
    ImGui::TableSetupColumn("port", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch);
    ImGui::TableSetupColumn("ping", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("state", ImGuiTableColumnFlags_WidthFixed);
    for (std::size_t i = 0; i < view.seats.size(); ++i)
    {
      ImGui::PushID(static_cast<int>(i));
      DrawSeatRow(Format("P%d", static_cast<int>(i + 1)).c_str(), true, view.seats[i], bold,
                  scale);
      ImGui::PopID();
    }
    // Players without a controller seat still have to be ready to start.
    for (std::size_t i = 0; i < view.without_seat.size(); ++i)
    {
      ImGui::PushID(static_cast<int>(view.seats.size() + i));
      DrawSeatRow("\xE2\x80\x94", false, view.without_seat[i], bold, scale);
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  EndSection();

  BeginSection("##local", Tr("THIS COMPUTER"));
  if (!view.gamecube_ports)
    ImGui::TextDisabled("%s", Tr("Local sideways Wii Remotes"));
  if (view.controllers.empty())
  {
    ImGui::TextDisabled("%s", view.gamecube_ports
                                  ? Tr("No controller connected: you play with the keyboard.")
                                  : Tr("No controller connected."));
  }
  for (std::size_t i = 0; i < view.controllers.size(); ++i)
  {
    const LobbyController& controller = view.controllers[i];
    bool selected = controller.selected;
    ImGui::PushID(static_cast<int>(i));
    ImGui::BeginDisabled(!controller.enabled);
    if (ImGui::Checkbox(controller.label.c_str(), &selected))
      actions.toggled_controller = static_cast<int>(i);
    ImGui::EndDisabled();
    ImGui::PopID();
    if (i == 0 && view.gamecube_ports)
    {
      ImGui::SameLine(0.0f, 16.0f * scale);
      ImGui::TextDisabled("%s", Tr("(the first one also answers to the keyboard)"));
    }
  }
  EndSection();

  // Without room beside the lobby: the chat in it, before the buttons, a few
  // lines (the lobby scrolls if it must).
  if (!chat_outside)
  {
    BeginSection("##chat", Tr("CHAT"));
    DrawLobbyChat(view, state, actions, ImGui::GetTextLineHeightWithSpacing() * 4.0f);
    EndSection();
  }

  // Bottom: Ready (and Start for the host), then the last event or what is
  // still missing, anchored to the bottom of the window when there is room.
  std::string note = view.status;
  const char* missing = nullptr;
  if (view.hosting && !view.can_start)
    missing = Tr("Two controller slots and every machine ready are required");
  else if (!view.hosting && !view.local_ready)
    missing = Tr("Press I'M READY when your controller is set.");
  if (missing)
    note += (note.empty() ? "" : "  \xC2\xB7  ") + std::string(missing);
  const float wrap_width = ImGui::GetContentRegionAvail().x;
  float notes_height = 0.0f;
  for (const std::string* text : std::array<const std::string*, 2>{&view.error, &note})
  {
    if (!text->empty())
      notes_height +=
          ImGui::CalcTextSize(text->c_str(), nullptr, false, wrap_width).y + style.ItemSpacing.y;
  }
  const float buttons_height = 46.0f * scale;
  // On the card, its padding stays below them.
  const float bottom = ImGui::GetWindowHeight() - (on_card ? card_padding.y : 0.0f);
  ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(),
                                bottom - buttons_height - style.ItemSpacing.y - notes_height));

  const char* ready_label = view.local_ready ? Tr("READY  \xC2\xB7  CANCEL") : Tr("I'M READY");
  const LobbyButtonLook ready_look =
      view.local_ready ? LobbyButtonLook::Ready : LobbyButtonLook::Primary;
  if (view.hosting)
  {
    const float half = (ImGui::GetContentRegionAvail().x - style.ItemSpacing.x) * 0.5f;
    if (DrawLobbyButton(ready_label, ImVec2(half, buttons_height), ready_look, bold))
      actions.toggle_ready = true;
    ImGui::SameLine();
    ImGui::BeginDisabled(!view.can_start);
    if (DrawLobbyButton(Tr("START MATCH"), ImVec2(-1.0f, buttons_height),
                        view.can_start ? LobbyButtonLook::Primary : LobbyButtonLook::Plain, bold))
      actions.start = true;
    ImGui::EndDisabled();
  }
  else if (DrawLobbyButton(ready_label, ImVec2(-1.0f, buttons_height), ready_look, bold))
  {
    actions.toggle_ready = true;
  }

  ImGui::PushTextWrapPos(0.0f);
  if (!view.error.empty())
    ImGui::TextColored(LOBBY_RED, "%s", view.error.c_str());
  if (!note.empty())
    ImGui::TextDisabled("%s", note.c_str());
  ImGui::PopTextWrapPos();

  ImGui::EndChild();
  ImGui::End();
  return actions;
}
}  // namespace moderngekko::frontend::ui
