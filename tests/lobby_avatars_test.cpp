// The Netplay lobby's avatar list (tools/lobby_avatars.hpp): lines read with
// their colours, label and name; comments, bad lines and repeated ids
// skipped; and the hidden chat message that carries a player's choice. Also
// the stickers' hidden message (tools/lobby_stickers.hpp).
#include "lobby_avatars.hpp"
#include "lobby_stickers.hpp"

#include <cstdio>
#include <sstream>

using namespace moderngekko::frontend;

int main()
{
  std::istringstream list(
      "# The lobby's avatars\n"
      "sonic   #2F6BFF #0b1f6b SO  Sonic\r\n"
      "\n"
      "eggman  #e8352e #3d1414 EG  Dr. Eggman  \n"
      "e10g    #4caf50 #1b3d1f E10 E-10000G\n"
      "sonic   #000000 #000000 XX  Another Sonic\n"  // seen before
      "Bad     #000000 #000000 B   Capital id\n"
      "bad     #00000  #000000 B   Short colour\n"
      "bad     #000000 #00000g B   Not hex\n"
      "bad     #000000 #000000 ABCD Long label\n"
      "bad     #000000 #000000 A-B Not letters\n"
      "bad     #000000 #000000 B\n");  // no name
  const std::vector<LobbyAvatar> avatars = ParseLobbyAvatars(list);
  if (avatars.size() != 3)
    return 1;
  if (avatars[0].id != "sonic" || avatars[0].top != 0x2F6BFF || avatars[0].bottom != 0x0B1F6B ||
      avatars[0].label != "SO" || avatars[0].name != "Sonic")
    return 2;
  if (avatars[1].name != "Dr. Eggman" || avatars[2].label != "E10" || avatars[2].name != "E-10000G")
    return 3;
  if (FindLobbyAvatar(avatars, "eggman") != &avatars[1] || FindLobbyAvatar(avatars, "tails"))
    return 4;

  if (!ValidAvatarId("e-10000g") || ValidAvatarId("") || ValidAvatarId("Sonic") ||
      ValidAvatarId("a b") || ValidAvatarId(std::string(33, 'a')))
    return 5;

  // The hidden message: there and back; none is an empty id; a message
  // that only starts like one, or names a bad id, isn't a choice (but is
  // still hidden); a player's own words never are.
  if (AvatarFromMessage(AvatarMessage("sonic")) != std::optional<std::string>("sonic") ||
      AvatarFromMessage(AvatarMessage("")) != std::optional<std::string>(""))
    return 6;
  if (AvatarFromMessage(AvatarMessage("Bad id")) || !IsAvatarMessage(AvatarMessage("Bad id")))
    return 7;
  if (IsAvatarMessage("avatar:sonic") || AvatarFromMessage("hello"))
    return 8;

  // Stickers: only the known ones; their message there and back, hidden
  // even when it names none of them; and never an avatar's.
  if (!ValidSticker("gg") || !ValidSticker("first") || ValidSticker("GG") || ValidSticker(""))
    return 9;
  if (StickerFromMessage(StickerMessage("trophy")) != std::optional<std::string>("trophy") ||
      StickerFromMessage(StickerMessage("pizza")) || !IsStickerMessage(StickerMessage("pizza")))
    return 10;
  if (IsStickerMessage(AvatarMessage("sonic")) || IsAvatarMessage(StickerMessage("gg")) ||
      IsStickerMessage("sticker:gg"))
    return 11;

  std::puts("lobby avatars and stickers: ok");
  return 0;
}
