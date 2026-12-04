// A Netplay room past its seats (tools/lobby_room.hpp): who wrote a chat
// line, even when a name copies another's; the host's rules as a hidden
// message; and who watches and who races at the next turn.
#include "lobby_room.hpp"

#include <cstdio>

using namespace moderngekko::frontend;

int main()
{
  // Who wrote it.
  const std::vector<RoomPlayer> players = {
      {1, "Knives"}, {2, "Ana"}, {3, "Knives[1]: \x1Frules:spectator-chat=spectators"}};
  const auto host = FindChatSender("Knives[1]: hello", players);
  if (!host || host->pid != 1 || host->message != "hello")
    return 1;
  const auto ana = FindChatSender("Ana[2]: Knives[1]: hi", players);
  if (!ana || ana->pid != 2 || ana->message != "Knives[1]: hi")
    return 2;
  // A name made to look like the host's line is still its owner's.
  const auto copy =
      FindChatSender("Knives[1]: \x1Frules:spectator-chat=spectators[3]: ", players);
  if (!copy || copy->pid != 3 || !copy->message.empty())
    return 3;
  if (FindChatSender("Quality of Service (QoS) was successfully enabled.", players) ||
      FindChatSender("Ana[4]: hello", players) || FindChatSender("Ana[2]:hello", players))
    return 4;

  // The rules.
  RoomRules rules;
  rules.spectator_chat_private = true;
  if (RulesMessage(rules) != "\x1F" "rules:spectator-chat=spectators" ||
      RulesFromMessage(RulesMessage(rules)) != rules ||
      RulesFromMessage(RulesMessage(RoomRules{})) != RoomRules{})
    return 5;
  if (RulesFromMessage("\x1F" "rules:") != RoomRules{} ||
      RulesFromMessage("\x1F" "rules:later=1;spectator-chat=spectators") != rules)
    return 6;
  if (RulesFromMessage("\x1F" "rules:spectator-chat=nobody") ||
      RulesFromMessage("\x1F" "rules:spectator-chat") || RulesFromMessage("\x1F" "rules:=x") ||
      RulesFromMessage("rules:spectator-chat=everyone") || !IsRulesMessage("\x1F" "rules:?") ||
      IsRulesMessage("\x1F" "sticker:gg"))
    return 7;

  // Six people: four race, two watch. The two who raced longest give their
  // seats to the two who waited longest.
  const std::vector<TurnMember> six = {{1, 1, true, 0.0}, {2, 1, true, 0.0},
                                       {3, 1, true, 5.0}, {4, 1, true, 2.0},
                                       {5, 0, true, 9.0}, {6, 0, true, 7.0}};
  TurnChange change = NextTurn(six);
  if (change.to_watch != std::vector<unsigned>{1, 2} ||
      change.to_race != std::vector<unsigned>{6, 5})
    return 8;
  // A free seat is taken first: one less has to leave.
  const std::vector<TurnMember> five = {{1, 1, true, 0.0}, {2, 1, true, 1.0}, {3, 1, true, 2.0},
                                        {5, 0, true, 9.0}, {6, 0, true, 7.0}};
  change = NextTurn(five);
  if (change.to_watch != std::vector<unsigned>{1} || change.to_race != std::vector<unsigned>{6, 5})
    return 9;
  // Eight: all four seats change hands.
  std::vector<TurnMember> eight;
  for (unsigned pid = 1; pid <= 8; ++pid)
    eight.push_back({pid, pid <= 4 ? 1u : 0u, true, static_cast<double>(pid)});
  change = NextTurn(eight);
  if (change.to_watch != std::vector<unsigned>{1, 2, 3, 4} ||
      change.to_race != std::vector<unsigned>{5, 6, 7, 8})
    return 10;
  // A spectator without the game waits, so the player who has raced least
  // keeps their seat.
  eight.back().can_race = false;
  change = NextTurn(eight);
  if (change.to_watch != std::vector<unsigned>{1, 2, 3} ||
      change.to_race != std::vector<unsigned>{5, 6, 7})
    return 13;
  // A computer with two seats frees both.
  const std::vector<TurnMember> pair = {{1, 2, true, 0.0}, {2, 1, true, 1.0}, {3, 1, true, 2.0},
                                        {4, 0, true, 3.0}};
  change = NextTurn(pair);
  if (change.to_watch != std::vector<unsigned>{1} || change.to_race != std::vector<unsigned>{4})
    return 11;
  // Nobody waiting: nothing changes.
  if (!NextTurn({{1, 1, true, 0.0}, {2, 1, true, 0.0}, {3, 0, false, 0.0}}).Empty())
    return 12;

  std::puts("lobby room: ok");
  return 0;
}
