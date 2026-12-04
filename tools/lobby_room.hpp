// A Netplay room past its four seats: up to ROOM_PEOPLE people, the ones in
// seats race and the rest watch (spectators run the match as it is played,
// with no controller). The host moves people between the two, one at a time
// or a turn at once (NextTurn), and sets the room's rules (RoomRules), which
// travel as a chat message the lobby never shows, like an avatar
// (tools/lobby_avatars.hpp): everyone in a room has the same build.
#pragma once

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace moderngekko::frontend
{
inline constexpr std::size_t ROOM_SEATS = 4;
inline constexpr std::size_t ROOM_PEOPLE = 8;

// A player as the chat knows them: Dolphin writes another player's message
// as "name[id]: message".
struct RoomPlayer
{
  unsigned pid = 0;
  std::string name;
};

struct ChatSender
{
  unsigned pid = 0;
  std::string_view message;  // what they wrote, inside the line given
};

// Who wrote a chat line, and what. A name may hold "[1]: " itself, so the
// line goes to the player whose whole "name[id]: " starts it, the longest
// when more than one does: a player can't pass for another one that way.
// None for a line that is no player's (a note from Dolphin).
inline std::optional<ChatSender> FindChatSender(std::string_view line,
                                                const std::vector<RoomPlayer>& players)
{
  std::optional<ChatSender> found;
  std::size_t longest = 0;
  for (const RoomPlayer& player : players)
  {
    const std::string start = player.name + "[" + std::to_string(player.pid) + "]: ";
    if (start.size() > longest && line.substr(0, start.size()) == start)
    {
      longest = start.size();
      found = ChatSender{player.pid, line.substr(start.size())};
    }
  }
  return found;
}

// The host's rules, sent when they change and to whoever joins.
struct RoomRules
{
  // What spectators write reaches only spectators: the players in seats
  // don't see it.
  bool spectator_chat_private = false;

  bool operator==(const RoomRules&) const = default;
};

inline constexpr std::string_view RULES_MESSAGE = "\x1F" "rules:";

inline std::string RulesMessage(const RoomRules& rules)
{
  return std::string(RULES_MESSAGE) + "spectator-chat=" +
         (rules.spectator_chat_private ? "spectators" : "everyone");
}

// Whether a chat message is the host's rules (hidden, even when not valid),
// and which, when it is: "name=value" pairs split by ';'. A name this
// version doesn't know is passed over; a bad pair spoils the message.
inline bool IsRulesMessage(std::string_view message)
{
  return message.substr(0, RULES_MESSAGE.size()) == RULES_MESSAGE;
}
inline std::optional<RoomRules> RulesFromMessage(std::string_view message)
{
  if (!IsRulesMessage(message))
    return std::nullopt;
  message.remove_prefix(RULES_MESSAGE.size());
  RoomRules rules;
  while (!message.empty())
  {
    const std::size_t end = message.find(';');
    const std::string_view rule = message.substr(0, end);
    message = end == std::string_view::npos ? std::string_view() : message.substr(end + 1);
    const std::size_t equals = rule.find('=');
    if (equals == std::string_view::npos || equals == 0)
      return std::nullopt;
    const std::string_view name = rule.substr(0, equals);
    const std::string_view value = rule.substr(equals + 1);
    if (name == "spectator-chat")
    {
      if (value == "everyone")
        rules.spectator_chat_private = false;
      else if (value == "spectators")
        rules.spectator_chat_private = true;
      else
        return std::nullopt;
    }
  }
  return rules;
}

// Someone in the room, for the turns.
struct TurnMember
{
  unsigned pid = 0;
  unsigned seats = 0;     // 0: watching
  bool can_race = true;   // a spectator without the same game can't take a seat
  double since = 0.0;     // when they took their seats, or began to watch
};

// Who goes to watch and who takes a seat (one each), in that order: the
// seats are freed first.
struct TurnChange
{
  std::vector<unsigned> to_watch;
  std::vector<unsigned> to_race;

  bool Empty() const { return to_watch.empty() && to_race.empty(); }
};

// The next turn: the spectators who have waited longest take seats, as many
// as there are seats; when the free ones aren't enough, the players who have
// raced longest go to watch first. Ties go by id, the earlier first.
inline TurnChange NextTurn(const std::vector<TurnMember>& members,
                           std::size_t seat_count = ROOM_SEATS)
{
  std::vector<TurnMember> racing;
  std::vector<TurnMember> waiting;
  std::size_t taken = 0;
  for (const TurnMember& member : members)
  {
    if (member.seats > 0)
    {
      racing.push_back(member);
      taken += member.seats;
    }
    else if (member.can_race)
    {
      waiting.push_back(member);
    }
  }
  const auto earlier = [](const TurnMember& a, const TurnMember& b) {
    return a.since != b.since ? a.since < b.since : a.pid < b.pid;
  };
  std::ranges::sort(racing, earlier);
  std::ranges::sort(waiting, earlier);

  TurnChange change;
  std::size_t free = seat_count > taken ? seat_count - taken : 0;
  const std::size_t coming = std::min(waiting.size(), seat_count);
  for (const TurnMember& member : racing)
  {
    if (free >= coming)
      break;
    change.to_watch.push_back(member.pid);
    free += member.seats;
  }
  for (std::size_t i = 0; i < coming && i < free; ++i)
    change.to_race.push_back(waiting[i].pid);
  return change;
}
}  // namespace moderngekko::frontend
