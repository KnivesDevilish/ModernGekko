// The Netplay lobby's avatars: plates the lobby draws itself, with no
// pictures (DrawAvatarPlate, tools/netplay_lobby_ui.hpp), listed in
// Resources/title/avatars.txt:
//
//   # a comment
//   <id> <top colour> <bottom colour> <label> <name>
//
// id: lowercase letters, digits and '-', up to 32; the colours #RRGGBB, the
// plate's top and bottom; label: 1 to 3 letters or digits, big on the plate;
// name: the rest of the line, as the lobby lists it. Lines that don't fit
// are skipped, and an id seen before too.
//
// Each player's choice travels to the others as a chat message the lobby
// never shows (AvatarMessage): everyone in a room has the same build, which
// Netplay already checks.
#pragma once

#include <cstdint>
#include <istream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace moderngekko::frontend
{
struct LobbyAvatar
{
  std::string id;
  std::uint32_t top = 0;     // 0xRRGGBB
  std::uint32_t bottom = 0;  // 0xRRGGBB
  std::string label;
  std::string name;
};

inline bool ValidAvatarId(std::string_view id)
{
  if (id.empty() || id.size() > 32)
    return false;
  for (const char c : id)
  {
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-'))
      return false;
  }
  return true;
}

namespace avatar_parts
{
inline std::optional<std::uint32_t> ParseAvatarColour(std::string_view text)
{
  if (text.size() != 7 || text[0] != '#')
    return std::nullopt;
  std::uint32_t value = 0;
  for (std::size_t i = 1; i < text.size(); ++i)
  {
    const char c = text[i];
    int digit = -1;
    if (c >= '0' && c <= '9')
      digit = c - '0';
    else if (c >= 'a' && c <= 'f')
      digit = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F')
      digit = c - 'A' + 10;
    if (digit < 0)
      return std::nullopt;
    value = value << 4 | static_cast<std::uint32_t>(digit);
  }
  return value;
}

inline bool ValidAvatarLabel(std::string_view label)
{
  if (label.empty() || label.size() > 3)
    return false;
  for (const char c : label)
  {
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')))
      return false;
  }
  return true;
}
}  // namespace avatar_parts

inline std::vector<LobbyAvatar> ParseLobbyAvatars(std::istream& in)
{
  std::vector<LobbyAvatar> avatars;
  std::string line;
  while (std::getline(in, line))
  {
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    std::istringstream words(line);
    std::string id, top, bottom, label;
    if (!(words >> id) || id[0] == '#')
      continue;
    words >> top >> bottom >> label;
    std::string name;
    std::getline(words >> std::ws, name);
    while (!name.empty() && (name.back() == ' ' || name.back() == '\t'))
      name.pop_back();
    const auto top_colour = avatar_parts::ParseAvatarColour(top);
    const auto bottom_colour = avatar_parts::ParseAvatarColour(bottom);
    if (!ValidAvatarId(id) || !top_colour || !bottom_colour || !avatar_parts::ValidAvatarLabel(label) ||
        name.empty() || name.size() > 40)
      continue;
    bool seen = false;
    for (const LobbyAvatar& avatar : avatars)
      seen = seen || avatar.id == id;
    if (!seen)
      avatars.push_back({id, *top_colour, *bottom_colour, label, name});
  }
  return avatars;
}

inline const LobbyAvatar* FindLobbyAvatar(const std::vector<LobbyAvatar>& avatars,
                                          std::string_view id)
{
  for (const LobbyAvatar& avatar : avatars)
  {
    if (avatar.id == id)
      return &avatar;
  }
  return nullptr;
}

// The hidden chat message that tells the room a player's avatar, and back.
inline constexpr std::string_view AVATAR_MESSAGE = "\x1F" "avatar:";

inline std::string AvatarMessage(std::string_view id)
{
  return std::string(AVATAR_MESSAGE) + std::string(id);
}

// Whether a chat message is one of those (hidden, even when not valid), and
// the avatar it names when it is valid ("" for none).
inline bool IsAvatarMessage(std::string_view message)
{
  return message.substr(0, AVATAR_MESSAGE.size()) == AVATAR_MESSAGE;
}
inline std::optional<std::string> AvatarFromMessage(std::string_view message)
{
  if (!IsAvatarMessage(message))
    return std::nullopt;
  const std::string_view id = message.substr(AVATAR_MESSAGE.size());
  if (!id.empty() && !ValidAvatarId(id))
    return std::nullopt;
  return std::string(id);
}
}  // namespace moderngekko::frontend
