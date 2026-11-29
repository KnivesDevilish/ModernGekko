// The Controls page's button changes (tools/launcher_controls.hpp): bindings
// split into their inputs and joined again; a change of one button's gamepad
// input or key that keeps the other kind, swaps with the button that had the
// input, changes L and L-Analog together, adds a missing line, replaces a
// binding edited by hand, and leaves every other line as it was.
#include "launcher_controls.hpp"

#include <array>
#include <cstdio>
#include <string>

namespace
{
using namespace moderngekko::frontend::controls;

int failures = 0;

void Check(bool condition, const char* what)
{
  if (!condition)
  {
    std::printf("FAILED: %s\n", what);
    ++failures;
  }
}

bool Same(const std::string& got, const std::string& expected)
{
  if (got == expected)
    return true;
  std::printf("got:\n%s\nexpected:\n%s\n", got.c_str(), expected.c_str());
  return false;
}

constexpr const char* KEYBOARD = "XInput2/0/Virtual core pointer";

const std::string PROFILE =
    "[GCPad1]\n"
    "Device = SDL/0/Xbox Controller\n"
    "Options/Always Connected = True\n"
    "Buttons/A = `Button A` | `XInput2/0/Virtual core pointer:S`\n"
    "Buttons/B = `Button B` | `XInput2/0/Virtual core pointer:D`\n"
    "Buttons/X = `Button X` | `XInput2/0/Virtual core pointer:A`\n"
    "Buttons/Start = Start | `XInput2/0/Virtual core pointer:Return`\n"
    "Triggers/L = `Shoulder L` | `XInput2/0/Virtual core pointer:Shift_L`\n"
    "Triggers/L-Analog = `Shoulder L` | `XInput2/0/Virtual core pointer:Shift_L`\n"
    "Rumble/Motor = `Motor L` | `Motor R`\n"
    "[GCPad2]\n"
    "Buttons/A = `Button A`\n";

const std::array<ButtonKeys, 5> BUTTONS = {{
    {"Buttons/A"},
    {"Buttons/B"},
    {"Buttons/X"},
    {"Buttons/Start"},
    {"Triggers/L", "Triggers/L-Analog"},
}};

std::string Change(const std::string& profile, std::size_t button, BindingTerm input,
                   std::optional<std::size_t>* swapped = nullptr)
{
  const auto result = ChangeButton(profile, "[GCPad1]", BUTTONS, button, input);
  if (!result)
    return "(none)";
  if (swapped)
    *swapped = result->swapped;
  return result->profile;
}

std::string Replace(std::string text, const std::string& from, const std::string& to)
{
  const std::size_t at = text.find(from);
  if (at == std::string::npos)
  {
    std::printf("missing in the profile: %s\n", from.c_str());
    ++failures;
    return text;
  }
  return text.replace(at, from.size(), to);
}
}  // namespace

int main()
{
  // Splitting and joining.
  {
    const auto terms = SplitBinding("`Button A` | `XInput2/0/Virtual core pointer:S`");
    Check(terms && terms->size() == 2, "two inputs");
    Check(terms && (*terms)[0] == BindingTerm{"", "Button A"}, "the gamepad's input");
    Check(terms && (*terms)[1] == BindingTerm{KEYBOARD, "S"}, "the key, with its device");
    Check(terms && JoinBinding(*terms) == "`Button A` | `XInput2/0/Virtual core pointer:S`",
          "joined again");
    const auto bare = SplitBinding("Start | `XInput2/0/Virtual core pointer:Return`");
    Check(bare && (*bare)[0] == BindingTerm{"", "Start"}, "a bare name");
    const auto windows = SplitBinding("`DInput/0/Keyboard Mouse:LSHIFT`");
    Check(windows && (*windows)[0] == BindingTerm{"DInput/0/Keyboard Mouse", "LSHIFT"},
          "Windows' keyboard");
    Check(SplitBinding("") && SplitBinding("")->empty(), "an empty binding has no inputs");
    Check(!SplitBinding("`Button A` & `Button B`"), "\"&\" is edited by hand");
    Check(!SplitBinding("!`Button A`"), "\"!\" is edited by hand");
    Check(!SplitBinding("`Button A` |"), "a trailing \"|\"");
    Check(!SplitBinding("`Button A"), "an open backtick");
    Check(!SplitBinding("toggle(`Button A`)"), "a function");
  }

  // A's gamepad input: the key stays, the rest of the file too.
  {
    std::optional<std::size_t> swapped;
    const std::string changed = Change(PROFILE, 0, {"", "Shoulder R"}, &swapped);
    Check(Same(changed, Replace(PROFILE,
                                "Buttons/A = `Button A` | `XInput2/0/Virtual core pointer:S`",
                                "Buttons/A = `Shoulder R` | `XInput2/0/Virtual core pointer:S`")),
          "A on the right shoulder, S kept");
    Check(!swapped, "no other button had the right shoulder");
  }

  // A's key: the gamepad's input stays.
  Check(Same(Change(PROFILE, 0, {KEYBOARD, "J"}),
             Replace(PROFILE, "Buttons/A = `Button A` | `XInput2/0/Virtual core pointer:S`",
                     "Buttons/A = `Button A` | `XInput2/0/Virtual core pointer:J`")),
        "A on J, the gamepad's A kept");

  // B's input given to A: B gets A's old one.
  {
    std::optional<std::size_t> swapped;
    std::string expected =
        Replace(PROFILE, "Buttons/A = `Button A` | `XInput2/0/Virtual core pointer:S`",
                "Buttons/A = `Button B` | `XInput2/0/Virtual core pointer:S`");
    expected = Replace(expected, "Buttons/B = `Button B` | `XInput2/0/Virtual core pointer:D`",
                       "Buttons/B = `Button A` | `XInput2/0/Virtual core pointer:D`");
    Check(Same(Change(PROFILE, 0, {"", "Button B"}, &swapped), expected), "A and B swapped");
    Check(swapped == 1, "swapped with B");
  }
  // The same with keys: Start's Return to A, S to Start.
  {
    std::optional<std::size_t> swapped;
    std::string expected =
        Replace(PROFILE, "Buttons/A = `Button A` | `XInput2/0/Virtual core pointer:S`",
                "Buttons/A = `Button A` | `XInput2/0/Virtual core pointer:Return`");
    expected = Replace(expected, "Buttons/Start = Start | `XInput2/0/Virtual core pointer:Return`",
                       "Buttons/Start = `Start` | `XInput2/0/Virtual core pointer:S`");
    Check(Same(Change(PROFILE, 0, {KEYBOARD, "Return"}, &swapped), expected),
          "A and Start swap their keys");
    Check(swapped == 3, "swapped with Start");
  }

  // L and L-Analog change together.
  {
    std::string expected = Replace(
        PROFILE, "Triggers/L = `Shoulder L` | `XInput2/0/Virtual core pointer:Shift_L`",
        "Triggers/L = `Trigger L` | `XInput2/0/Virtual core pointer:Shift_L`");
    expected = Replace(
        expected, "Triggers/L-Analog = `Shoulder L` | `XInput2/0/Virtual core pointer:Shift_L`",
        "Triggers/L-Analog = `Trigger L` | `XInput2/0/Virtual core pointer:Shift_L`");
    Check(Same(Change(PROFILE, 4, {"", "Trigger L"}), expected), "L and L-Analog");
  }

  // The same input again changes nothing but the quoting.
  Check(Same(Change(PROFILE, 1, {"", "Button B"}), PROFILE), "B on B: as it was");

  // A line the section doesn't have is added at its end; the next section
  // is left alone.
  {
    const std::string profile = Replace(
        PROFILE, "Buttons/X = `Button X` | `XInput2/0/Virtual core pointer:A`\n", "");
    const std::string expected =
        Replace(profile, "Rumble/Motor = `Motor L` | `Motor R`\n",
                "Rumble/Motor = `Motor L` | `Motor R`\nButtons/X = `Button Y`\n");
    Check(Same(Change(profile, 2, {"", "Button Y"}), expected), "X added");
  }

  // Edited by hand: replaced whole.
  {
    const std::string profile =
        Replace(PROFILE, "Buttons/B = `Button B` | `XInput2/0/Virtual core pointer:D`",
                "Buttons/B = `Button B` & `Button X`");
    Check(Same(Change(profile, 1, {"", "Button Y"}),
               Replace(profile, "Buttons/B = `Button B` & `Button X`",
                       "Buttons/B = `Button Y`")),
          "a binding edited by hand");
  }

  // A button with no input of the kind gets one; a swap from it leaves the
  // other button without.
  {
    const std::string profile = Replace(
        PROFILE, "Buttons/X = `Button X` | `XInput2/0/Virtual core pointer:A`",
        "Buttons/X = `XInput2/0/Virtual core pointer:A`");
    std::string expected = Replace(profile, "Buttons/X = `XInput2/0/Virtual core pointer:A`",
                                   "Buttons/X = `XInput2/0/Virtual core pointer:A` | `Button A`");
    expected = Replace(expected, "Buttons/A = `Button A` | `XInput2/0/Virtual core pointer:S`",
                       "Buttons/A = `XInput2/0/Virtual core pointer:S`");
    Check(Same(Change(profile, 2, {"", "Button A"}), expected), "X takes A's, A keeps its key");
  }

  // Windows' line ends stay.
  {
    std::string profile;
    for (const char c : PROFILE)
    {
      if (c == '\n')
        profile += '\r';
      profile += c;
    }
    std::string expected = Replace(
        profile, "Buttons/A = `Button A` | `XInput2/0/Virtual core pointer:S`\r\n",
        "Buttons/A = `Button Y` | `XInput2/0/Virtual core pointer:S`\r\n");
    Check(Same(Change(profile, 0, {"", "Button Y"}), expected), "\\r\\n kept");
  }

  // No section, no change.
  Check(!ChangeButton("[GCPad2]\nButtons/A = `Button A`\n", "[GCPad1]", BUTTONS, 0,
                      {"", "Button B"}),
        "without the section");

  if (failures == 0)
    std::printf("launcher controls: all good\n");
  return failures == 0 ? 0 : 1;
}
