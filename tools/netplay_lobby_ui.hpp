#pragma once

// The Netplay lobby window, with the launcher's look: the lobby artwork on the
// left and, on the right, the addresses to invite friends with, the four
// controller seats and the spectators, this computer's controllers and the
// Ready/Start buttons.
//
// It is drawn from plain data (LobbyView) and reports what was clicked
// (LobbyActions), so it needs nothing from Dolphin: netplay_session.cpp fills
// the view from the netplay client and server every frame and carries out the
// actions.

#include "launcher_arcade.hpp"
#include "launcher_text.hpp"
#include "launcher_ui.hpp"
#include "lobby_avatars.hpp"
#include "lobby_room.hpp"
#include "lobby_stickers.hpp"
#include "netplay_address.hpp"
#include "netplay_router.hpp"

#include <imgui.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>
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

// A controller seat (P1 to P4), or a spectator: a connected player who holds
// none and watches the match.
struct LobbySeat
{
  bool taken = false;
  unsigned pid = 0;  // the player's netplay id
  std::string name;
  unsigned ping = 0;
  bool ready = false;
  bool same_game = true;
  bool you = false;   // a player on this computer
  bool host = false;  // the player who opened the room
  std::string avatar;  // the avatar the player chose (lobby_avatars.hpp); empty for none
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
  std::string avatar;  // a player's line: the writer's avatar then; empty for none
  std::string sticker;  // a sticker sent (lobby_stickers.hpp) instead of words
  double received = 0.0;  // when the line came, in LobbyClockSeconds()
  bool spectator = false;  // the writer was watching then
};

// The clock chat lines are stamped with, in seconds.
inline double LobbyClockSeconds()
{
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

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
  std::vector<LobbySeat> spectators;    // connected players who hold no seat
  std::size_t free_seats = 0;
  unsigned your_pid = 0;
  bool watching = false;                // this computer holds no seat
  bool can_take_turns = false;          // host: NEXT TURN would move someone
  bool spectator_chat_private = false;  // the host's rule (RoomRules)
  bool gamecube_ports = true;           // seats play on GameCube ports, not Wii Remotes
  std::vector<LobbyController> controllers;
  bool local_ready = false;
  bool can_start = false;
  std::string status;  // the last netplay event, such as "Player2 joined"
  std::string error;
  std::vector<LobbyChatLine> chat;  // oldest first
  // The avatars to choose from (Resources/title/avatars.txt), this player's
  // choice and name (for a plate without an avatar).
  std::vector<LobbyAvatar> avatars;
  std::string your_avatar;
  std::string your_name;
};

// What the lobby remembers between frames.
struct LobbyState
{
  bool show_addresses = false;  // addresses and codes hidden until asked, for streams
  std::string copied;           // the address or code copied last...
  double copied_at = -1.0e9;    // ...and when, in ImGui::GetTime() seconds
  std::array<char, 200> chat_input{};  // the message being written
  std::size_t chat_seen = 0;           // lines shown: more go to the bottom
  double last_sticker = -1.0e9;        // when this player last sent one (ImGui time)
};

// A WATCH or RACE button: that player goes to watch, or takes a seat.
struct LobbyMove
{
  unsigned pid = 0;
  bool race = false;
};

struct LobbyActions
{
  bool toggle_ready = false;
  bool start = false;
  int toggled_controller = -1;  // index into LobbyView::controllers
  std::string chat;             // a message to send
  std::optional<std::string> avatar;  // an avatar chosen ("" for none)
  std::string sticker;                // a sticker to send
  std::optional<LobbyMove> move;      // the host: anyone; a player: themselves
  bool next_turn = false;             // host: the next turn (NextTurn)
  std::optional<bool> spectator_chat_private;  // host: the rule changed
  bool leave = false;                 // LEAVE (the host's CLOSE ROOM)
};

inline constexpr ImVec4 LOBBY_AMBER(1.0f, 0.75f, 0.3f, 1.0f);
inline constexpr ImVec4 LOBBY_RED(1.0f, 0.42f, 0.38f, 1.0f);
inline constexpr ImVec4 LOBBY_FREE_SEAT(0.5f, 0.5f, 0.52f, 1.0f);
// Spectators: a screen's cool blue.
inline constexpr ImVec4 LOBBY_SPECTATOR(0.55f, 0.78f, 1.0f, 1.0f);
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

// The first letter (UTF-8 character) of a name, in capitals.
inline std::string AvatarInitial(std::string_view name)
{
  if (name.empty())
    return "?";
  const auto lead = static_cast<unsigned char>(name[0]);
  const std::size_t length = lead < 0x80 ? 1 : lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : lead >= 0xC0 ? 2 : 1;
  return arcade::Capitals(name.substr(0, std::min(length, name.size())));
}

// An avatar's plate, `size` square from min: a square with two corners cut,
// its two colours from top to bottom, three light stripes, its label big
// in leaning letters (in `display`, the game selection screen's face, else
// bold) and a thin edge, green-yellow for this player's. Without an avatar:
// a grey plate with the first letter of `name`.
inline void DrawAvatarPlate(ImDrawList* list, ImVec2 min, float size, const LobbyAvatar* avatar,
                            std::string_view name, ImFont* display, ImFont* bold, bool yours,
                            float scale)
{
  if (!list || size <= 0.0f)
    return;
  const ImVec2 max(min.x + size, min.y + size);
  const float cut = size * 0.22f;
  const ImVec2 points[6] = {ImVec2(min.x, min.y),       ImVec2(max.x - cut, min.y),
                            ImVec2(max.x, min.y + cut), ImVec2(max.x, max.y),
                            ImVec2(min.x + cut, max.y), ImVec2(min.x, max.y - cut)};
  const auto rgb = [](std::uint32_t colour) {
    return ImVec4(static_cast<float>(colour >> 16 & 0xFF) / 255.0f,
                  static_cast<float>(colour >> 8 & 0xFF) / 255.0f,
                  static_cast<float>(colour & 0xFF) / 255.0f, 1.0f);
  };
  const ImVec4 top = avatar ? rgb(avatar->top) : ImVec4(0.32f, 0.33f, 0.35f, 1.0f);
  const ImVec4 bottom = avatar ? rgb(avatar->bottom) : ImVec4(0.12f, 0.12f, 0.14f, 1.0f);
  const int first = list->VtxBuffer.Size;
  list->AddConvexPolyFilled(points, 6, IM_COL32_WHITE);
  arcade::ShadeY(list, first, min.y, max.y, top, bottom);
  // Three light stripes, leaning like the letters.
  list->PushClipRect(ImVec2(min.x + 1.0f, min.y + 1.0f), ImVec2(max.x - 1.0f, max.y - 1.0f), true);
  for (int i = 0; i < 3; ++i)
  {
    const float x = min.x + size * (0.30f + 0.24f * static_cast<float>(i));
    list->AddLine(ImVec2(x + size * 0.18f, min.y + size * 0.08f),
                  ImVec2(x - size * 0.18f, max.y - size * 0.08f), IM_COL32(255, 255, 255, 30),
                  std::max(1.0f, size * 0.06f));
  }
  list->PopClipRect();
  // The label.
  const std::string label = avatar ? avatar->label : AvatarInitial(name);
  ImFont* font = avatar && display ? display : bold;
  if (font)
  {
    float text_size = size * (font == display ? 0.78f : 0.56f);
    ImVec2 extent = arcade::TextSize(font, text_size, label.c_str());
    if (extent.x > size * 0.8f)
    {
      text_size *= size * 0.8f / extent.x;
      extent = arcade::TextSize(font, text_size, label.c_str());
    }
    const ImVec2 at(min.x + (size - extent.x) * 0.5f - text_size * 0.06f,
                    min.y + (size - extent.y) * 0.5f);
    const float shadow = std::max(1.0f, size * 0.04f);
    arcade::AddLeaningText(list, font, text_size, ImVec2(at.x + shadow, at.y + shadow),
                           IM_COL32(0, 0, 0, 150), label.c_str(), 0.14f);
    arcade::AddLeaningText(list, font, text_size, at, IM_COL32_WHITE, label.c_str(), 0.14f);
  }
  list->AddPolyline(points, 6,
                    yours ? arcade::Colour(arcade::CHART) : IM_COL32(255, 255, 255, 64),
                    ImDrawFlags_Closed, (yours ? 2.0f : 1.0f) * scale);
}

// An eye `width` wide on `centre`, the spectators' mark: two lids and the
// pupil, with a glint.
inline void DrawSpectatorEye(ImDrawList* list, ImVec2 centre, float width, ImU32 colour)
{
  if (!list || width <= 0.0f)
    return;
  const float half = width * 0.5f;
  // The lids' control points: the eye is a little over half as tall as wide.
  const float lid = width * 0.6f;
  list->PathLineTo(ImVec2(centre.x - half, centre.y));
  list->PathBezierQuadraticCurveTo(ImVec2(centre.x, centre.y - lid),
                                   ImVec2(centre.x + half, centre.y));
  list->PathBezierQuadraticCurveTo(ImVec2(centre.x, centre.y + lid),
                                   ImVec2(centre.x - half, centre.y));
  list->PathStroke(colour, ImDrawFlags_Closed, std::max(1.0f, width * 0.1f));
  list->AddCircleFilled(centre, width * 0.2f, colour);
  list->AddCircleFilled(ImVec2(centre.x - width * 0.07f, centre.y - width * 0.07f), width * 0.06f,
                        IM_COL32(16, 18, 22, 230));
}

// A spectator's row has this where a seat's has its port: the eye on a
// pill as wide as P1's, in the spectators' blue.
inline void DrawSpectatorPill(float scale)
{
  const ImVec2 padding(10.0f * scale, 3.0f * scale);
  const ImVec2 text_size = ImGui::CalcTextSize("P4");
  const ImVec2 size(text_size.x + padding.x * 2.0f, text_size.y + padding.y * 2.0f);
  const ImVec2 position = ImGui::GetCursorScreenPos();
  ImVec4 background = LOBBY_SPECTATOR;
  background.w = 0.14f;
  ImDrawList* list = ImGui::GetWindowDrawList();
  list->AddRectFilled(position, ImVec2(position.x + size.x, position.y + size.y),
                      ImGui::GetColorU32(background), size.y * 0.5f);
  DrawSpectatorEye(list, ImVec2(position.x + size.x * 0.5f, position.y + size.y * 0.5f),
                   std::min(size.x - padding.x, text_size.y * 1.15f),
                   ImGui::GetColorU32(LOBBY_SPECTATOR));
  ImGui::Dummy(size);
}

// The stickers' pictures (lobby_stickers.hpp), drawn here in the launcher's
// colours: the green-yellow, the dark ink, white and the room's teal, with
// the leaning letters and speed lines of its title screen, each cut out with
// a white edge like a sticker. Their words follow the lobby's language.
namespace sticker_parts
{
inline ImVec2 At(ImVec2 centre, float size, float x, float y)
{
  return ImVec2(centre.x + x * size, centre.y + y * size);
}

// Turns what was drawn since `first` around `centre` by `angle` radians,
// and scales it by `scale`.
inline void Transform(ImDrawList* list, int first, ImVec2 centre, float angle, float scale)
{
  const float c = std::cos(angle) * scale;
  const float s = std::sin(angle) * scale;
  for (int i = first; i < list->VtxBuffer.Size; ++i)
  {
    ImVec2& p = list->VtxBuffer[i].pos;
    const float x = p.x - centre.x;
    const float y = p.y - centre.y;
    p = ImVec2(centre.x + x * c - y * s, centre.y + x * s + y * c);
  }
}

// Text in the middle of a width, as big as fits up to `most`: Teko (display)
// for Latin letters, bold for Japanese.
inline void CentredText(ImDrawList* list, ImFont* display, ImFont* bold, ImVec2 centre, float width,
                        float most, ImU32 colour, const char* text, float lean = 0.14f)
{
  bool japanese = false;
  for (const char* c = text; *c; ++c)
    japanese = japanese || static_cast<unsigned char>(*c) >= 0xE0;
  ImFont* font = japanese || !display ? bold : display;
  if (!font)
    return;
  float size = most * (font == display ? 1.0f : 0.72f);
  ImVec2 extent = arcade::TextSize(font, size, text);
  if (extent.x > width)
  {
    size *= width / extent.x;
    extent = arcade::TextSize(font, size, text);
  }
  arcade::AddLeaningText(list, font, size,
                         ImVec2(centre.x - extent.x * 0.5f - size * lean * 0.3f,
                                centre.y - extent.y * 0.5f),
                         colour, text, lean);
}

inline void Star(ImDrawList* list, ImVec2 centre, float outer, float inner, int points, float turn,
                 ImU32 colour)
{
  for (int i = 0; i < points * 2; ++i)
  {
    const auto corner = [&](int k) {
      const float angle = turn + static_cast<float>(k) * 3.14159265f / static_cast<float>(points);
      const float radius = k % 2 == 0 ? outer : inner;
      return ImVec2(centre.x + std::cos(angle) * radius, centre.y + std::sin(angle) * radius);
    };
    list->AddTriangleFilled(centre, corner(i), corner(i + 1), colour);
  }
}

inline void Heart(ImDrawList* list, ImVec2 centre, float size, float grow, ImU32 colour)
{
  const float r = size * (0.2f + grow);
  list->AddCircleFilled(At(centre, size, -0.17f, -0.1f), r, colour, 32);
  list->AddCircleFilled(At(centre, size, 0.17f, -0.1f), r, colour, 32);
  list->AddTriangleFilled(At(centre, size, -0.36f - grow, -0.02f), At(centre, size, 0.36f + grow, -0.02f),
                          At(centre, size, 0.0f, 0.36f + grow * 1.4f), colour);
}

// A flame leaning right, its tip flickering with `now`.
inline void Flame(ImDrawList* list, ImVec2 centre, float size, float grow, float flicker, ImU32 colour)
{
  const float tip = 0.46f + grow + flicker;
  list->PathClear();
  list->PathLineTo(At(centre, size, 0.0f, 0.3f + grow));
  list->PathBezierCubicCurveTo(At(centre, size, -0.32f - grow, 0.28f + grow),
                               At(centre, size, -0.28f - grow, -0.08f),
                               At(centre, size, 0.12f, -tip));
  list->PathBezierCubicCurveTo(At(centre, size, 0.06f, -0.1f), At(centre, size, 0.34f + grow, 0.0f),
                               At(centre, size, 0.0f, 0.3f + grow));
  list->PathFillConcave(colour);
}

inline void Badge(ImDrawList* list, ImVec2 centre, float size, ImU32 fill, ImU32 ring)
{
  list->AddCircleFilled(centre, size * 0.5f, IM_COL32_WHITE, 48);
  list->AddCircleFilled(centre, size * 0.44f, fill, 48);
  list->AddCircle(centre, size * 0.41f, ring, 48, std::max(1.5f, size * 0.035f));
}
}  // namespace sticker_parts

// A sticker, `size` square around `centre`. age: seconds since it came (it
// pops in and wiggles for a moment); now: any running clock in seconds (the
// flame flickers, the flag waves). display: Teko, for its words; bold for
// Japanese.
inline void DrawSticker(ImDrawList* list, ImVec2 centre, float size, std::string_view id, double age,
                        double now, ImFont* display, ImFont* bold)
{
  namespace part = sticker_parts;
  if (!list || size <= 0.0f || !ValidSticker(id))
    return;
  const ImU32 ink = arcade::Colour(arcade::INK);
  const ImU32 lime = arcade::Colour(arcade::CHART);
  const ImU32 white = IM_COL32_WHITE;
  const ImU32 teal = IM_COL32(40, 170, 175, 255);
  const ImU32 gold = IM_COL32(255, 200, 40, 255);
  const float t = static_cast<float>(now);
  const int first = list->VtxBuffer.Size;
  const auto at = [&](float x, float y) { return part::At(centre, size, x, y); };
  const auto speed_lines = [&](float y0, float y1, ImU32 colour) {
    for (int i = 0; i < 3; ++i)
    {
      const float y = y0 + (y1 - y0) * static_cast<float>(i) / 2.0f;
      const float shift = std::fmod(t * 0.9f + static_cast<float>(i) * 0.37f, 1.0f) * 0.08f;
      list->AddLine(at(-0.5f + shift, y), at(-0.3f + shift, y), colour, std::max(1.0f, size * 0.035f));
    }
  };

  if (id == "gg" || id == "go")
  {
    // A leaning band, cut out in white: GG in dark letters on green-yellow;
    // LET'S GO in green-yellow on dark, after three chevrons.
    const bool gg = id == "gg";
    const float half_height = gg ? 0.24f : 0.2f;
    speed_lines(-half_height + 0.04f, half_height - 0.04f, teal);
    arcade::AddLeaningBand(list, at(-0.4f - 0.06f, -half_height - 0.06f), at(0.46f + 0.06f, half_height + 0.06f),
                           white, 0.35f);
    arcade::AddLeaningBand(list, at(-0.4f, -half_height), at(0.46f, half_height), gg ? lime : ink, 0.35f);
    if (gg)
    {
      part::CentredText(list, display, bold, at(0.03f, 0.0f), size * 0.66f, size * 0.62f, ink, "GG");
    }
    else
    {
      for (int i = 0; i < 3; ++i)
      {
        const float x = -0.34f + static_cast<float>(i) * 0.07f;
        list->AddTriangleFilled(at(x, -0.09f), at(x + 0.06f, 0.0f), at(x, 0.09f),
                                arcade::Colour(arcade::CHART, 0.45f + 0.18f * static_cast<float>(i)));
      }
      part::CentredText(list, display, bold, at(0.12f, 0.0f), size * 0.56f, size * 0.42f, lime,
                        Tr("LET'S GO!"));
    }
  }
  else if (id == "nice")
  {
    part::Star(list, centre, size * 0.5f, size * 0.38f, 12, -1.5708f, white);
    part::Star(list, centre, size * 0.44f, size * 0.33f, 12, -1.5708f, IM_COL32(255, 210, 58, 255));
    part::CentredText(list, display, bold, at(0.0f, 0.01f), size * 0.62f, size * 0.36f, ink,
                      Tr("NICE!"));
  }
  else if (id == "rematch")
  {
    // A teal plate with two corners cut, a turning arrow over it.
    const auto plate = [&](float grow, ImU32 colour) {
      const float cut = 0.12f;
      const ImVec2 points[6] = {at(-0.46f - grow, -0.2f - grow), at(0.46f - cut + grow, -0.2f - grow),
                                at(0.46f + grow, -0.2f + cut - grow), at(0.46f + grow, 0.3f + grow),
                                at(-0.46f + cut - grow, 0.3f + grow), at(-0.46f - grow, 0.3f - cut + grow)};
      list->AddConvexPolyFilled(points, 6, colour);
    };
    plate(0.05f, white);
    plate(0.0f, teal);
    part::CentredText(list, display, bold, at(0.0f, 0.06f), size * 0.8f, size * 0.32f, white,
                      Tr("REMATCH?"));
    // The arrow going round, its head at the arc's end, pointing on.
    const ImVec2 hub = at(0.0f, -0.3f);
    const float radius = size * 0.14f;
    const float start = 3.5f, end = 6.3f;
    const ImVec2 out(std::cos(end), std::sin(end));
    const ImVec2 along(-out.y, out.x);
    const ImVec2 tip_base(hub.x + out.x * radius, hub.y + out.y * radius);
    const auto head = [&](float grow, ImU32 colour) {
      const float half = size * (0.07f + grow);
      const float length = size * (0.1f + grow * 1.6f);
      list->AddTriangleFilled(ImVec2(tip_base.x + out.x * half, tip_base.y + out.y * half),
                              ImVec2(tip_base.x - out.x * half, tip_base.y - out.y * half),
                              ImVec2(tip_base.x + along.x * length, tip_base.y + along.y * length),
                              colour);
    };
    list->PathArcTo(hub, radius, start, end, 24);
    list->PathStroke(white, ImDrawFlags_None, size * 0.1f);
    head(0.035f, white);
    list->PathArcTo(hub, radius, start, end, 24);
    list->PathStroke(lime, ImDrawFlags_None, size * 0.05f);
    head(0.0f, lime);
  }
  else if (id == "trophy")
  {
    part::Badge(list, centre, size, ink, lime);
    // The cup: its bowl, handles, stem and base, in gold.
    list->AddCircle(at(-0.2f, -0.13f), size * 0.08f, gold, 24, size * 0.045f);
    list->AddCircle(at(0.2f, -0.13f), size * 0.08f, gold, 24, size * 0.045f);
    list->PathArcTo(at(0.0f, -0.22f), size * 0.21f, 0.0f, 3.14159265f, 24);
    list->PathFillConvex(gold);
    list->AddRectFilled(at(-0.21f, -0.24f), at(0.21f, -0.2f), IM_COL32(255, 226, 120, 255));
    list->AddRectFilled(at(-0.035f, -0.02f), at(0.035f, 0.14f), gold);
    list->AddRectFilled(at(-0.15f, 0.13f), at(0.15f, 0.2f), gold, size * 0.02f);
    list->AddRectFilled(at(-0.19f, 0.2f), at(0.19f, 0.26f), IM_COL32(190, 120, 10, 255), size * 0.02f);
    part::Star(list, at(0.0f, -0.1f), size * 0.08f, size * 0.035f, 5, -1.5708f, lime);
  }
  else if (id == "boost")
  {
    part::Badge(list, centre, size, ink, lime);
    speed_lines(-0.12f, 0.16f, lime);
    const float flicker = std::sin(t * 13.0f) * 0.03f + std::sin(t * 7.3f) * 0.02f;
    part::Flame(list, at(0.05f, 0.02f), size, 0.0f, flicker, IM_COL32(255, 122, 26, 255));
    part::Flame(list, at(0.06f, 0.09f), size * 0.6f, 0.0f, flicker * 1.4f, IM_COL32(255, 226, 92, 255));
  }
  else if (id == "lol")
  {
    list->AddCircleFilled(centre, size * 0.5f, white, 48);
    list->AddCircleFilled(centre, size * 0.44f, IM_COL32(255, 210, 58, 255), 48);
    // Two tears of laughter.
    for (const float side : {-1.0f, 1.0f})
    {
      const ImVec2 tear = at(side * 0.38f, 0.12f);
      list->AddCircleFilled(tear, size * 0.06f, teal, 16);
      list->AddTriangleFilled(ImVec2(tear.x - size * 0.06f, tear.y), ImVec2(tear.x + size * 0.06f, tear.y),
                              ImVec2(tear.x - side * size * 0.03f, tear.y - size * 0.13f), teal);
    }
    part::CentredText(list, display, bold, at(0.0f, 0.0f), size * 0.66f, size * 0.42f, ink, Tr("LOL"));
  }
  else if (id == "heart")
  {
    part::Heart(list, centre, size, 0.05f, white);
    part::Heart(list, centre, size, 0.0f, IM_COL32(255, 79, 138, 255));
    list->AddCircleFilled(at(-0.2f, -0.15f), size * 0.06f, IM_COL32(255, 255, 255, 150), 16);
  }
  else if (id == "flag")
  {
    // A chequered flag waving on its pole.
    constexpr int COLUMNS = 5;
    constexpr int ROWS = 4;
    const float left = -0.28f, right = 0.42f, top = -0.36f, bottom = 0.08f;
    const auto wave = [&](int column) {
      return std::sin(t * 4.0f - static_cast<float>(column) * 0.9f) * 0.04f;
    };
    for (int column = 0; column < COLUMNS; ++column)
    {
      const float x0 = left + (right - left) * static_cast<float>(column) / COLUMNS;
      const float x1 = left + (right - left) * static_cast<float>(column + 1) / COLUMNS;
      const float w0 = column == 0 ? 0.0f : wave(column);
      const float w1 = wave(column + 1);
      for (int row = 0; row < ROWS; ++row)
      {
        const float y0 = top + (bottom - top) * static_cast<float>(row) / ROWS;
        const float y1 = top + (bottom - top) * static_cast<float>(row + 1) / ROWS;
        list->AddQuadFilled(at(x0, y0 + w0), at(x1, y0 + w1), at(x1, y1 + w1), at(x0, y1 + w0),
                            (column + row) % 2 == 0 ? ink : white);
      }
    }
    list->AddRectFilled(at(-0.36f, -0.42f), at(-0.29f, 0.44f), white, size * 0.02f);
    list->AddRectFilled(at(-0.345f, -0.4f), at(-0.305f, 0.42f), ink);
    list->AddCircleFilled(at(-0.325f, -0.42f), size * 0.045f, lime, 16);
  }
  else if (id == "first")
  {
    // #1 on a gold plate with two corners cut, a sparkle on each side.
    const auto plate = [&](float grow, ImU32 colour) {
      const float cut = 0.14f;
      const ImVec2 points[6] = {at(-0.38f - grow, -0.34f - grow), at(0.38f - cut + grow, -0.34f - grow),
                                at(0.38f + grow, -0.34f + cut - grow), at(0.38f + grow, 0.34f + grow),
                                at(-0.38f + cut - grow, 0.34f + grow), at(-0.38f - grow, 0.34f - cut + grow)};
      list->AddConvexPolyFilled(points, 6, colour);
    };
    plate(0.06f, white);
    const int shade = list->VtxBuffer.Size;
    plate(0.0f, white);
    arcade::ShadeY(list, shade, centre.y - size * 0.34f, centre.y + size * 0.34f,
                   ImVec4(1.0f, 0.86f, 0.3f, 1.0f), ImVec4(0.8f, 0.48f, 0.04f, 1.0f));
    part::CentredText(list, display, bold, at(0.0f, 0.02f), size * 0.6f, size * 0.62f, ink, "#1");
    for (int i = 0; i < 2; ++i)
    {
      const float twinkle = 0.6f + 0.4f * std::sin(t * 5.0f + static_cast<float>(i) * 2.1f);
      part::Star(list, at(i == 0 ? -0.42f : 0.44f, i == 0 ? -0.36f : 0.3f), size * 0.09f * twinkle,
                 size * 0.025f, 4, 0.0f, white);
    }
  }

  // Coming in: it pops from small, a little past its size, and wiggles.
  const float a = static_cast<float>(std::max(0.0, age));
  float scale = 1.0f;
  if (a < 0.35f)
  {
    const float x = a / 0.35f - 1.0f;
    scale = 0.2f + 0.8f * (1.0f + 2.70158f * x * x * x + 1.70158f * x * x);
  }
  const float angle = -0.05f + std::sin(a * 18.0f) * 0.14f * std::exp(-a * 4.0f);
  part::Transform(list, first, centre, angle, scale);
}

// A small button in a row of the players table: RACE in green-yellow, WATCH
// plain.
inline bool DrawRowButton(const char* label, bool lime, ImFont* bold)
{
  if (lime)
  {
    ImGui::PushStyleColor(ImGuiCol_Button, LAUNCHER_ACCENT);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.80f, 1.0f, 0.40f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.62f, 0.90f, 0.10f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, LOBBY_DARK_TEXT);
  }
  ImGui::PushFont(bold, 0.0f);
  const bool clicked = ImGui::SmallButton(label);
  ImGui::PopFont();
  if (lime)
    ImGui::PopStyleColor(4);
  return clicked;
}

// The players table's columns: port, player, ping, state and a button. Set
// widths, so the seats' table and the spectators' line up.
inline void SetupSeatColumns(ImFont* bold, float scale)
{
  const float pill = 20.0f * scale;  // a pill's padding, both sides
  float state = 0.0f;
  for (const char* label : {Tr("READY"), Tr("NOT READY"), Tr("OTHER GAME"), Tr("WATCHING")})
    state = std::max(state, ImGui::CalcTextSize(label).x);
  // The buttons' labels are bold.
  ImGui::PushFont(bold, 0.0f);
  const float button =
      std::max(ImGui::CalcTextSize(Tr("WATCH")).x, ImGui::CalcTextSize(Tr("RACE")).x) +
      ImGui::GetStyle().FramePadding.x * 2.0f;
  ImGui::PopFont();
  ImGui::TableSetupColumn("port", ImGuiTableColumnFlags_WidthFixed,
                          ImGui::CalcTextSize("P4").x + pill);
  ImGui::TableSetupColumn("name", ImGuiTableColumnFlags_WidthStretch);
  ImGui::TableSetupColumn("ping", ImGuiTableColumnFlags_WidthFixed,
                          ImGui::CalcTextSize("999 ms").x);
  ImGui::TableSetupColumn("state", ImGuiTableColumnFlags_WidthFixed, state + pill);
  ImGui::TableSetupColumn("move", ImGuiTableColumnFlags_WidthFixed, button);
}

// One row of the players table: the seat's port (an eye for a spectator,
// port nullptr), the player, ping, state and, when the one looking may move
// the player, `action` (WATCH or RACE), disabled with `blocked`, which says
// why. Whether the button was clicked.
inline bool DrawSeatRow(const char* port, bool seated, const LobbySeat& seat, ImFont* bold,
                        float scale, const std::vector<LobbyAvatar>& avatars = {},
                        ImFont* display = nullptr, const char* action = nullptr,
                        const char* blocked = nullptr)
{
  ImGui::TableNextRow(ImGuiTableRowFlags_None, ImGui::GetFrameHeight());
  ImGui::TableNextColumn();
  if (port)
    DrawStatusPill(port, seated && seat.taken ? LAUNCHER_ACCENT : LOBBY_FREE_SEAT, scale, false);
  else
    DrawSpectatorPill(scale);
  // Text level with the pills' labels.
  const float text_offset = 3.0f * scale;
  ImGui::TableNextColumn();
  ImGui::SetCursorPosY(ImGui::GetCursorPosY() + text_offset);
  if (!seat.taken)
  {
    ImGui::TextDisabled("%s", Tr("Free"));
    return false;
  }
  if (!avatars.empty())
  {
    // The player's plate before the name, as tall as the row's pills.
    const float plate = ImGui::GetFrameHeight();
    const ImVec2 at(ImGui::GetCursorScreenPos().x, ImGui::GetCursorScreenPos().y - text_offset);
    DrawAvatarPlate(ImGui::GetWindowDrawList(), at, plate, FindLobbyAvatar(avatars, seat.avatar),
                    seat.name, display, bold, seat.you, scale);
    ImGui::Dummy(ImVec2(plate, 1.0f));
    ImGui::SameLine(0.0f, 8.0f * scale);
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
  else if (!seated)
    DrawStatusPill(Tr("WATCHING"), LOBBY_SPECTATOR, scale, false);
  else
    DrawStatusPill(seat.ready ? Tr("READY") : Tr("NOT READY"),
                   seat.ready ? LAUNCHER_ACCENT : LOBBY_AMBER, scale, false);
  ImGui::TableNextColumn();
  if (!action)
    return false;
  ImGui::SetCursorPosY(ImGui::GetCursorPosY() + text_offset * 0.5f);
  ImGui::BeginDisabled(blocked != nullptr);
  const bool clicked = DrawRowButton(action, !seated, bold);
  ImGui::EndDisabled();
  if (blocked && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
    ImGui::SetTooltip("%s", blocked);
  return clicked && !blocked;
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

// The role (HOST or CONNECTED) and, at its right, the button that leaves the
// room (the host's closes it), at the right of the line: in fullscreen the
// window has no close button. Where they start, as GetCursorPosX counts.
inline float DrawRoleAndLeave(const char* role, bool hosting, LobbyActions& actions, ImFont* bold,
                              float scale)
{
  const ImGuiStyle& style = ImGui::GetStyle();
  const char* leave = hosting ? Tr("CLOSE ROOM") : Tr("LEAVE");
  ImGui::PushFont(bold, 0.0f);
  const float button = ImGui::CalcTextSize(leave).x + style.FramePadding.x * 2.0f;
  ImGui::PopFont();
  const ImVec2 pill(ImGui::CalcTextSize(role).x + 20.0f * scale,
                    ImGui::GetTextLineHeight() + 6.0f * scale);
  const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
  const float left =
      std::max(ImGui::GetCursorPosX(), right - button - style.ItemSpacing.x - pill.x);
  const float line_y = ImGui::GetCursorPosY();
  ImGui::SetCursorPos(
      ImVec2(left, line_y + std::max(0.0f, (ImGui::GetFrameHeight() - pill.y) * 0.5f)));
  DrawStatusPill(role, LAUNCHER_ACCENT, scale, false);
  ImGui::SameLine();
  ImGui::SetCursorPosY(line_y);
  ImGui::PushFont(bold, 0.0f);
  if (ImGui::Button(leave))
    actions.leave = true;
  ImGui::PopFont();
  if (hosting && ImGui::IsItemHovered())
    ImGui::SetTooltip("%s", Tr("Everyone leaves the room with you."));
  return left;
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
                          float log_height, ImFont* bold = nullptr, ImFont* display = nullptr)
{
  const ImGuiStyle& style = ImGui::GetStyle();
  ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.22f));
  ImGui::BeginChild("##chat_log", ImVec2(0.0f, log_height), ImGuiChildFlags_None);
  ImGui::PushTextWrapPos(0.0f);
  if (view.chat.empty())
    ImGui::TextDisabled("%s", Tr("No messages yet."));
  const double clock = LobbyClockSeconds();
  for (const LobbyChatLine& line : view.chat)
  {
    // The host's rule: what spectators write is for spectators.
    if (line.spectator && !line.yours && view.spectator_chat_private && !view.watching)
      continue;
    if (!line.event && !view.avatars.empty())
    {
      // The writer's plate, as tall as a line, before what they wrote.
      const float plate = ImGui::GetTextLineHeight();
      DrawAvatarPlate(ImGui::GetWindowDrawList(), ImGui::GetCursorScreenPos(), plate,
                      FindLobbyAvatar(view.avatars, line.avatar), line.text, display, bold,
                      line.yours, ImGui::GetStyle().FontScaleDpi);
      ImGui::Dummy(ImVec2(plate, plate));
      ImGui::SameLine(0.0f, 6.0f * ImGui::GetStyle().FontScaleDpi);
    }
    if (line.spectator && !line.event)
    {
      // A spectator's line: the eye before it.
      const float eye = ImGui::GetTextLineHeight();
      const ImVec2 at = ImGui::GetCursorScreenPos();
      DrawSpectatorEye(ImGui::GetWindowDrawList(), ImVec2(at.x + eye * 0.5f, at.y + eye * 0.5f),
                       eye * 0.9f, ImGui::GetColorU32(LOBBY_SPECTATOR));
      ImGui::Dummy(ImVec2(eye, eye));
      ImGui::SameLine(0.0f, 4.0f * ImGui::GetStyle().FontScaleDpi);
    }
    if (line.event)
      ImGui::TextDisabled("%s", line.text.c_str());
    else if (line.yours)
      ImGui::TextColored(LAUNCHER_ACCENT, "%s", line.text.c_str());
    else
      ImGui::TextUnformatted(line.text.c_str());
    if (!line.sticker.empty())
    {
      // The sticker under the writer's name, popping in as it comes.
      const float size = ImGui::GetTextLineHeight() * 3.4f;
      const ImVec2 corner = ImGui::GetCursorScreenPos();
      ImGui::Dummy(ImVec2(size * 1.2f, size));
      DrawSticker(ImGui::GetWindowDrawList(),
                  ImVec2(corner.x + size * 0.6f + ImGui::GetTextLineHeight(), corner.y + size * 0.5f),
                  size, line.sticker, clock - line.received, clock, display, bold);
    }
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
  const float sticker_button = ImGui::GetFrameHeight();
  ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - send_width - sticker_button -
                          style.ItemSpacing.x * 2.0f);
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

  // The stickers: a button with a small heart opens them all; F1 to F8 send
  // the first eight. One a second at most, so the chat isn't flooded.
  ImGui::SameLine();
  const ImVec2 button_at = ImGui::GetCursorScreenPos();
  if (ImGui::Button("##stickers", ImVec2(sticker_button, sticker_button)))
    ImGui::OpenPopup("##sticker_picker");
  DrawSticker(ImGui::GetWindowDrawList(),
              ImVec2(button_at.x + sticker_button * 0.5f, button_at.y + sticker_button * 0.5f),
              sticker_button * 0.72f, "heart", 10.0, clock, display, bold);
  std::string chosen;
  for (int i = 0; i < 8; ++i)
  {
    if (ImGui::IsKeyPressed(static_cast<ImGuiKey>(ImGuiKey_F1 + i), false))
      chosen = std::string(STICKERS[static_cast<std::size_t>(i)]);
  }
  if (ImGui::BeginPopup("##sticker_picker"))
  {
    constexpr int COLUMNS = 5;
    const float size = ImGui::GetTextLineHeight() * 3.6f;
    const float scale = ImGui::GetStyle().FontScaleDpi;
    for (std::size_t i = 0; i < STICKERS.size(); ++i)
    {
      ImGui::PushID(static_cast<int>(i));
      if (i % COLUMNS != 0)
        ImGui::SameLine(0.0f, 8.0f * scale);
      ImGui::BeginGroup();
      const ImVec2 corner = ImGui::GetCursorScreenPos();
      if (ImGui::InvisibleButton("##sticker", ImVec2(size, size)))
      {
        chosen = std::string(STICKERS[i]);
        ImGui::CloseCurrentPopup();
      }
      const bool hot = ImGui::IsItemHovered() || ImGui::IsItemFocused();
      // The one pointed at wiggles again.
      DrawSticker(ImGui::GetWindowDrawList(), ImVec2(corner.x + size * 0.5f, corner.y + size * 0.5f),
                  size * 0.9f, STICKERS[i], hot ? std::fmod(clock, 1.2) : 10.0, clock, display, bold);
      const std::string key = i < 8 ? Format("F%d", static_cast<int>(i) + 1) : std::string();
      const float key_width = ImGui::CalcTextSize(key.c_str()).x;
      ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (size - key_width) * 0.5f);
      ImGui::TextDisabled("%s", key.empty() ? " " : key.c_str());
      ImGui::EndGroup();
      ImGui::PopID();
    }
    ImGui::EndPopup();
  }
  if (!chosen.empty() && ImGui::GetTime() - state.last_sticker >= 1.0)
  {
    actions.sticker = chosen;
    state.last_sticker = ImGui::GetTime();
  }
}

// This player's avatar, a CHANGE button, and the avatars to choose from in
// a popup: a grid of plates, None first; the one pointed at named under it.
inline void DrawAvatarChooser(const LobbyView& view, LobbyActions& actions, ImFont* bold,
                              ImFont* display, float scale)
{
  const LobbyAvatar* mine = FindLobbyAvatar(view.avatars, view.your_avatar);
  const float plate = ImGui::GetFrameHeight() * 1.25f;
  const ImVec2 at = ImGui::GetCursorScreenPos();
  DrawAvatarPlate(ImGui::GetWindowDrawList(), at, plate, mine, view.your_name, display, bold, true,
                  scale);
  ImGui::Dummy(ImVec2(plate, plate));
  ImGui::SameLine(0.0f, 10.0f * scale);
  ImGui::BeginGroup();
  ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (plate - ImGui::GetFrameHeight()) * 0.5f);
  ImGui::AlignTextToFramePadding();
  ImGui::TextDisabled("%s", Tr("Avatar"));
  ImGui::SameLine();
  ImGui::PushFont(bold, 0.0f);
  ImGui::TextUnformatted(mine ? mine->name.c_str() : Tr("None"));
  ImGui::PopFont();
  ImGui::SameLine(0.0f, 14.0f * scale);
  if (ImGui::Button(Tr("CHANGE")))
    ImGui::OpenPopup("##avatars");
  ImGui::EndGroup();

  if (!ImGui::BeginPopup("##avatars"))
    return;
  constexpr int COLUMNS = 6;
  const float size = 54.0f * scale;
  std::string pointed;
  for (int i = 0; i <= static_cast<int>(view.avatars.size()); ++i)
  {
    // 0 is None; then the list.
    const LobbyAvatar* avatar = i == 0 ? nullptr : &view.avatars[static_cast<std::size_t>(i - 1)];
    const std::string id = avatar ? avatar->id : std::string();
    ImGui::PushID(i);
    if (i % COLUMNS != 0)
      ImGui::SameLine(0.0f, 8.0f * scale);
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    if (ImGui::InvisibleButton("##avatar", ImVec2(size, size)))
    {
      actions.avatar = id;
      ImGui::CloseCurrentPopup();
    }
    const bool hot = ImGui::IsItemHovered() || ImGui::IsItemFocused();
    if (hot)
      pointed = avatar ? avatar->name : std::string(Tr("None"));
    // The one pointed at rises a little.
    const float lift = hot ? 3.0f * scale : 0.0f;
    DrawAvatarPlate(ImGui::GetWindowDrawList(), ImVec2(corner.x, corner.y - lift), size, avatar,
                    view.your_name, display, bold, hot || id == view.your_avatar, scale);
    ImGui::PopID();
  }
  ImGui::Spacing();
  ImGui::PushFont(bold, 0.0f);
  ImGui::TextUnformatted(pointed.empty() ? " " : pointed.c_str());
  ImGui::PopFont();
  ImGui::EndPopup();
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
                              bool on_card = false, const LauncherImage* logo = nullptr,
                              ImFont* display = nullptr)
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
                      ImGui::GetContentRegionAvail().y - ImGui::GetFrameHeightWithSpacing(), bold,
                      display);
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
    const float role_left = DrawRoleAndLeave(role, view.hosting, actions, bold, scale);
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
    DrawRoleAndLeave(role, view.hosting, actions, bold, scale);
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
  // The host may move anyone between the seats and the spectators; a player,
  // themselves. A computer with two seats has its button on the first.
  const auto may_move = [&](const LobbySeat& seat) {
    return seat.taken && (view.hosting || seat.you);
  };
  // Some room between the players' rows, so their plates don't touch.
  const ImVec2 row_padding(style.CellPadding.x, 6.0f * scale);
  ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, row_padding);
  if (ImGui::BeginTable("##players_table", 5, ImGuiTableFlags_None))
  {
    SetupSeatColumns(bold, scale);
    std::vector<unsigned> with_button;
    for (std::size_t i = 0; i < view.seats.size(); ++i)
    {
      const LobbySeat& seat = view.seats[i];
      const bool button = may_move(seat) && !std::ranges::contains(with_button, seat.pid);
      if (button)
        with_button.push_back(seat.pid);
      ImGui::PushID(static_cast<int>(i));
      if (DrawSeatRow(Format("P%d", static_cast<int>(i + 1)).c_str(), true, seat, bold, scale,
                      view.avatars, display, button ? Tr("WATCH") : nullptr))
        actions.move = LobbyMove{seat.pid, false};
      ImGui::PopID();
    }
    ImGui::EndTable();
  }
  ImGui::PopStyleVar();
  if (!view.spectators.empty())
  {
    // The spectators, under their heading, with the host's NEXT TURN at its
    // right.
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_Text, style.Colors[ImGuiCol_TextDisabled]);
    ImGui::PushFont(nullptr, style.FontSizeBase * 0.78f);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(
        Format(Tr("SPECTATORS  \xC2\xB7  %d"), static_cast<int>(view.spectators.size())).c_str());
    ImGui::PopFont();
    ImGui::PopStyleColor();
    if (view.hosting)
    {
      ImGui::PushFont(bold, 0.0f);
      const float width = ImGui::CalcTextSize(Tr("NEXT TURN")).x + style.FramePadding.x * 2.0f;
      ImGui::PopFont();
      ImGui::SameLine(std::max(ImGui::GetCursorPosX(),
                               ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - width));
      ImGui::BeginDisabled(!view.can_take_turns);
      if (DrawRowButton(Tr("NEXT TURN"), true, bold))
        actions.next_turn = true;
      ImGui::EndDisabled();
      if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("%s", Tr("Those who have waited longest take the seats; those who have "
                                   "raced longest go to watch to make room."));
    }
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, row_padding);
    if (ImGui::BeginTable("##spectators_table", 5, ImGuiTableFlags_None))
    {
      SetupSeatColumns(bold, scale);
      for (std::size_t i = 0; i < view.spectators.size(); ++i)
      {
        const LobbySeat& seat = view.spectators[i];
        const bool button = may_move(seat) && seat.same_game;
        ImGui::PushID(static_cast<int>(view.seats.size() + i));
        if (DrawSeatRow(nullptr, false, seat, bold, scale, view.avatars, display,
                        button ? Tr("RACE") : nullptr,
                        view.free_seats == 0 ? Tr("Every seat is taken.") : nullptr))
          actions.move = LobbyMove{seat.pid, true};
        ImGui::PopID();
      }
      ImGui::EndTable();
    }
    ImGui::PopStyleVar();
  }
  // The host's rule for the spectators' chat; the others are told when it
  // is on.
  if (view.hosting)
  {
    bool spectator_chat_private = view.spectator_chat_private;
    if (ImGui::Checkbox(Tr("Spectators chat among themselves"), &spectator_chat_private))
      actions.spectator_chat_private = spectator_chat_private;
    if (ImGui::IsItemHovered())
      ImGui::SetTooltip("%s", Tr("Players in a seat don't see what spectators write."));
  }
  else if (view.spectator_chat_private)
  {
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextDisabled("%s", Tr("Spectators' messages only reach spectators."));
    ImGui::PopTextWrapPos();
  }
  EndSection();

  BeginSection("##local", Tr("THIS COMPUTER"));
  if (!view.avatars.empty())
    DrawAvatarChooser(view, actions, bold, display, scale);
  if (view.watching)
  {
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextColored(LOBBY_SPECTATOR, "%s",
                       Tr("You're watching. When you race, you play with the controllers "
                          "ticked here."));
    ImGui::PopTextWrapPos();
  }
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
    DrawLobbyChat(view, state, actions, ImGui::GetTextLineHeightWithSpacing() * 4.0f, bold,
                  display);
    EndSection();
  }

  // Bottom: Ready (and Start for the host), then the last event or what is
  // still missing, anchored to the bottom of the window when there is room.
  std::string note = view.status;
  const char* missing = nullptr;
  if (view.hosting && !view.can_start)
    missing = Tr("Two seats taken and every racer ready are required");
  else if (!view.hosting && view.watching)
    missing = Tr("Spectators don't need to be ready.");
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
  // Ready; for a spectator, a free seat to take instead.
  const auto ready_button = [&](ImVec2 size) {
    if (!view.watching)
    {
      if (DrawLobbyButton(ready_label, size, ready_look, bold))
        actions.toggle_ready = true;
    }
    else if (view.free_seats > 0)
    {
      if (DrawLobbyButton(Tr("JOIN THE RACE"), size, LobbyButtonLook::Primary, bold))
        actions.move = LobbyMove{view.your_pid, true};
    }
    else
    {
      ImGui::BeginDisabled();
      DrawLobbyButton(Tr("WATCHING"), size, LobbyButtonLook::Plain, bold);
      ImGui::EndDisabled();
    }
  };
  if (view.hosting)
  {
    const float half = (ImGui::GetContentRegionAvail().x - style.ItemSpacing.x) * 0.5f;
    ready_button(ImVec2(half, buttons_height));
    ImGui::SameLine();
    ImGui::BeginDisabled(!view.can_start);
    if (DrawLobbyButton(Tr("START MATCH"), ImVec2(-1.0f, buttons_height),
                        view.can_start ? LobbyButtonLook::Primary : LobbyButtonLook::Plain, bold))
      actions.start = true;
    ImGui::EndDisabled();
  }
  else
  {
    ready_button(ImVec2(-1.0f, buttons_height));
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

// The race countdown when the match starts: 3, 2, 1 (COUNTDOWN_STEP_SECONDS
// each), then GO (COUNTDOWN_GO_SECONDS), and then the game starts.
inline constexpr double COUNTDOWN_STEP_SECONDS = 0.9;
inline constexpr double COUNTDOWN_GO_SECONDS = 0.6;

// What the countdown shows `elapsed` seconds after it began: 3, 2 or 1; 0 for
// GO; -1 once it is over.
inline int CountdownStep(double elapsed)
{
  if (elapsed < 0.0)
    return 3;
  const int passed = static_cast<int>(elapsed / COUNTDOWN_STEP_SECONDS);
  if (passed < 3)
    return 3 - passed;
  return elapsed < 3.0 * COUNTDOWN_STEP_SECONDS + COUNTDOWN_GO_SECONDS ? 0 : -1;
}

// The countdown over the whole lobby (`display` pixels), `elapsed` seconds
// after it began: the lobby goes dim and grey; a dark band slides in across
// it with speed lines running through, under three start lights that turn
// red one by one; each number pops in big on the band and fades. At GO the
// lights turn green-yellow, the band too, with GO! on it in dark letters and
// a flash. Once over, GO stays until the lobby closes for the game. digits:
// the numbers' face (the game selection screen's, Teko in SR-Source), or
// else bold.
inline void DrawLobbyCountdown(ImDrawList* list, ImVec2 display, double elapsed, ImFont* digits,
                               ImFont* bold, float scale)
{
  namespace arcade = frontend::ui::arcade;
  if (!list || !bold || display.x <= 0.0f || display.y <= 0.0f)
    return;
  ImFont* number_font = digits ? digits : bold;
  const auto smooth = [](float from, float to, float x) {
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
  };
  const float width = display.x;
  const float height = display.y;
  const float seconds = static_cast<float>(elapsed);
  const int step = CountdownStep(elapsed);
  const bool go = step <= 0;
  const float step_start =
      static_cast<float>(go ? 3.0 * COUNTDOWN_STEP_SECONDS : (3 - step) * COUNTDOWN_STEP_SECONDS);
  const float local = seconds - step_start;
  const float in = smooth(0.0f, 0.25f, seconds);

  // The lobby, dim and grey.
  list->AddRectFilled(ImVec2(0.0f, 0.0f), display,
                      IM_COL32(22, 24, 27, static_cast<int>(205.0f * in)));

  // The band, sliding in from the left.
  const float band_height = height * 0.26f;
  const float middle = height * 0.52f;
  const float slide = (1.0f - smooth(0.0f, 0.3f, seconds)) * width;
  const ImVec2 band_min(-60.0f * scale - slide, middle - band_height * 0.5f);
  const ImVec2 band_max(width + 60.0f * scale - slide, middle + band_height * 0.5f);

  // The start lights above it: red one by one, all green-yellow at GO.
  const float radius = height * 0.032f;
  const float light_y = band_min.y - radius * 2.4f;
  {
    // Their dark plate, like a start gantry's.
    const ImVec2 plate_min(width * 0.5f - radius * 5.0f, light_y - radius * 1.7f);
    const ImVec2 plate_max(width * 0.5f + radius * 5.0f, light_y + radius * 1.7f);
    list->AddRectFilled(plate_min, plate_max, arcade::Colour(arcade::INK, 0.94f * in),
                        radius * 1.7f);
    list->AddRect(plate_min, plate_max, arcade::Colour(arcade::CHART, 0.5f * in), radius * 1.7f,
                  0, 1.5f * scale);
  }
  for (int i = 0; i < 3; ++i)
  {
    const ImVec2 centre(width * 0.5f + static_cast<float>(i - 1) * radius * 3.2f, light_y);
    const bool lit = go || 3 - step >= i;
    const int alpha = static_cast<int>(235.0f * in);
    list->AddCircleFilled(centre, radius * 1.18f, IM_COL32(10, 11, 12, alpha));
    if (!lit)
    {
      list->AddCircleFilled(centre, radius, IM_COL32(44, 46, 50, alpha));
      list->AddCircle(centre, radius, IM_COL32(104, 108, 114, alpha), 0, 2.0f * scale);
      continue;
    }
    const ImU32 glow = go ? arcade::Colour(arcade::CHART, 0.30f) : IM_COL32(255, 59, 48, 80);
    const ImU32 fill = go ? arcade::Colour(arcade::CHART) : IM_COL32(255, 59, 48, 255);
    list->AddCircleFilled(centre, radius * 1.9f, glow);
    list->AddCircleFilled(centre, radius, fill);
    list->AddCircleFilled(ImVec2(centre.x - radius * 0.3f, centre.y - radius * 0.3f),
                          radius * 0.32f, IM_COL32(255, 255, 255, 150));
  }

  arcade::AddLeaningBand(list, band_min, band_max,
                         go ? arcade::Colour(arcade::CHART) : arcade::Colour(arcade::INK, 0.93f),
                         0.3f);
  if (!go)
  {
    const float edge = 3.0f * scale;
    list->AddRectFilled(ImVec2(band_min.x, band_min.y), ImVec2(band_max.x, band_min.y + edge),
                        arcade::Colour(arcade::CHART));
    list->AddRectFilled(ImVec2(band_min.x, band_max.y - edge), ImVec2(band_max.x, band_max.y),
                        arcade::Colour(arcade::CHART));
  }
  DrawLobbyStreaks(list, ImVec2(0.0f, band_min.y), ImVec2(width, band_max.y), elapsed * 2.2,
                   scale * 1.6f);

  // The number (or GO!), popping in big and settling, the numbers fading as
  // their second ends.
  const char* text = go ? "GO!" : step == 3 ? "3" : step == 2 ? "2" : "1";
  const float pop = 1.0f + 0.55f * (1.0f - smooth(0.0f, 0.16f, local));
  const float size = band_height * (go ? 1.2f : 1.5f) * pop;
  const float alpha =
      smooth(0.0f, 0.07f, local) *
      (go ? 1.0f
          : 1.0f - smooth(static_cast<float>(COUNTDOWN_STEP_SECONDS) - 0.18f,
                          static_cast<float>(COUNTDOWN_STEP_SECONDS), local));
  const ImVec2 extent = arcade::TextSize(number_font, size, text);
  const ImVec2 at(width * 0.5f - extent.x * 0.5f, middle - extent.y * 0.5f);
  const float shadow = 5.0f * scale;
  if (go)
  {
    arcade::AddLeaningText(list, number_font, size, ImVec2(at.x + shadow, at.y + shadow),
                           arcade::Colour(arcade::WHITE, 0.55f * alpha), text, 0.12f);
    arcade::AddLeaningText(list, number_font, size, at, arcade::Colour(arcade::INK, alpha), text,
                           0.12f);
  }
  else
  {
    arcade::AddLeaningText(list, number_font, size, ImVec2(at.x + shadow, at.y + shadow),
                           arcade::Colour(arcade::CHART, 0.9f * alpha), text, 0.12f);
    arcade::AddLeaningText(list, number_font, size, at, arcade::Colour(arcade::WHITE, alpha), text,
                           0.12f);
    // Under the band: get ready.
    const std::string caption = arcade::Capitals(Tr("Get ready"));
    const float caption_size = ImGui::GetStyle().FontSizeBase * 1.15f;
    const ImVec2 caption_extent = arcade::TextSize(bold, caption_size, caption.c_str());
    const ImVec2 caption_at(width * 0.5f - caption_extent.x * 0.5f, band_max.y + 16.0f * scale);
    const float pad = 12.0f * scale;
    arcade::AddLeaningBand(list, ImVec2(caption_at.x - pad, caption_at.y - pad * 0.5f),
                           ImVec2(caption_at.x + caption_extent.x + pad,
                                  caption_at.y + caption_extent.y + pad * 0.5f),
                           arcade::Colour(arcade::INK, 0.9f * in), 0.3f);
    arcade::AddLeaningText(list, bold, caption_size, caption_at,
                           arcade::Colour(arcade::WHITE, 0.9f * in), caption.c_str(), 0.16f);
  }
  // GO's flash.
  if (go)
    list->AddRectFilled(ImVec2(0.0f, 0.0f), display,
                        IM_COL32(255, 255, 255, static_cast<int>(90.0f * (1.0f - smooth(0.0f, 0.25f, local)))));
}
}  // namespace moderngekko::frontend::ui
