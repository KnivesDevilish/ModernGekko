// The Netplay lobby's stickers: small pictures the lobby draws itself (no
// files, DrawSticker in tools/netplay_lobby_ui.hpp) that a player sends to
// the chat, from its sticker button or F1 to F8. A sticker travels as a
// chat message the lobby never shows (StickerMessage), like an avatar
// (tools/lobby_avatars.hpp): everyone in a room has the same build.
#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace moderngekko::frontend
{
// Every sticker, in the order the lobby offers them; the first eight answer
// to F1 to F8.
inline constexpr std::array<std::string_view, 10> STICKERS = {
    "gg", "go", "nice", "rematch", "trophy", "boost", "lol", "heart", "flag", "first"};

inline bool ValidSticker(std::string_view id)
{
  for (const std::string_view sticker : STICKERS)
  {
    if (sticker == id)
      return true;
  }
  return false;
}

inline constexpr std::string_view STICKER_MESSAGE = "\x1F" "sticker:";

inline std::string StickerMessage(std::string_view id)
{
  return std::string(STICKER_MESSAGE) + std::string(id);
}

// Whether a chat message is a sticker (hidden, even when not a known one),
// and which, when it is one.
inline bool IsStickerMessage(std::string_view message)
{
  return message.substr(0, STICKER_MESSAGE.size()) == STICKER_MESSAGE;
}
inline std::optional<std::string> StickerFromMessage(std::string_view message)
{
  if (!IsStickerMessage(message))
    return std::nullopt;
  const std::string_view id = message.substr(STICKER_MESSAGE.size());
  if (!ValidSticker(id))
    return std::nullopt;
  return std::string(id);
}
}  // namespace moderngekko::frontend
