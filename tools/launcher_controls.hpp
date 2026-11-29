#pragma once

// The Controls page's button changes (moderngekko_launcher.cpp): a profile
// line's binding split into its inputs, and the profile rewritten so that one
// button of the emulated controller answers to another input of the gamepad
// or of the keyboard. Plain text in and out, so that
// tests/launcher_controls_test.cpp can check it.
//
// A binding as the launcher writes it is a list of inputs joined by "|":
//   Buttons/A = `Button A` | `XInput2/0/Virtual core pointer:S`
// Inputs without a device belong to the profile's Device (the gamepad); the
// keyboard's carry the keyboard's device. A change of the gamepad's input
// keeps the keys, and the other way round.

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

namespace moderngekko::frontend::controls
{
// One input of a binding: `Button A`, or `<device>:<name>`.
struct BindingTerm
{
  std::string device;  // empty: the profile's Device
  std::string name;

  bool operator==(const BindingTerm&) const = default;
};

namespace detail
{
inline std::string_view Trim(std::string_view text)
{
  const std::size_t first = text.find_first_not_of(" \t\r");
  if (first == std::string_view::npos)
    return {};
  const std::size_t last = text.find_last_not_of(" \t\r");
  return text.substr(first, last - first + 1);
}
}  // namespace detail

// The inputs of a binding, in order. Names may be quoted with backticks
// (`Button A`, `Device:Key`) or bare (Start). Anything the launcher doesn't
// write itself ("&", "!", functions, numbers...) gives nullopt: a binding
// edited by hand, which a change replaces whole.
inline std::optional<std::vector<BindingTerm>> SplitBinding(std::string_view expression)
{
  std::vector<BindingTerm> terms;
  if (detail::Trim(expression).empty())
    return terms;  // no input at all
  // The pieces between the "|" that aren't inside backticks.
  std::vector<std::string_view> pieces;
  bool quoted = false;
  std::size_t start = 0;
  for (std::size_t i = 0; i < expression.size(); ++i)
  {
    if (expression[i] == '`')
      quoted = !quoted;
    else if (expression[i] == '|' && !quoted)
    {
      pieces.push_back(expression.substr(start, i - start));
      start = i + 1;
    }
  }
  if (quoted)
    return std::nullopt;
  pieces.push_back(expression.substr(start));
  for (const std::string_view piece : pieces)
  {
    std::string_view text = detail::Trim(piece);
    if (text.empty())
      return std::nullopt;
    if (text.front() == '`')
    {
      if (text.size() < 3 || text.back() != '`')
        return std::nullopt;
      text = text.substr(1, text.size() - 2);
      if (text.find('`') != std::string_view::npos)
        return std::nullopt;
    }
    else
    {
      for (const char c : text)
      {
        if (!std::isalnum(static_cast<unsigned char>(c)) && c != ' ' && c != '_')
          return std::nullopt;
      }
    }
    BindingTerm term;
    if (const std::size_t colon = text.rfind(':'); colon != std::string_view::npos)
    {
      term.device = std::string(detail::Trim(text.substr(0, colon)));
      term.name = std::string(detail::Trim(text.substr(colon + 1)));
    }
    else
    {
      term.name = std::string(detail::Trim(text));
    }
    if (term.name.empty())
      return std::nullopt;
    terms.push_back(std::move(term));
  }
  return terms;
}

inline std::string JoinBinding(const std::vector<BindingTerm>& terms)
{
  std::string text;
  for (const BindingTerm& term : terms)
  {
    if (!text.empty())
      text += " | ";
    text += '`';
    if (!term.device.empty())
      text += term.device + ':';
    text += term.name + '`';
  }
  return text;
}

// A gamepad input (no device) or a key of keyboard_device: the two kinds a
// change can be about. Inputs of any other device are left alone.
inline bool SameKind(const BindingTerm& term, const BindingTerm& other)
{
  return term.device == other.device;
}

// The emulated controller's buttons as the page lists them: each one the
// profile keys that change together (L and L-Analog, the three shake axes).
using ButtonKeys = std::vector<std::string_view>;

struct ChangeResult
{
  std::string profile;            // the whole new text
  std::optional<std::size_t> swapped;  // the button that had the input, and now has the old one
};

// The profile text with button `button` of `buttons` answering to `input`
// instead of its inputs of the same kind (the gamepad's, or one keyboard's),
// in section `section` ("[GCPad1]"). The button that had `input` before gets
// the inputs `button` had, so no two buttons share one. Lines other than the
// changed ones are kept as they are; a key missing from the section is added
// at its end. nullopt without the section.
inline std::optional<ChangeResult> ChangeButton(std::string_view profile,
                                                std::string_view section,
                                                std::span<const ButtonKeys> buttons,
                                                std::size_t button, const BindingTerm& input)
{
  if (button >= buttons.size() || input.name.empty())
    return std::nullopt;
  // The lines, without their ends ("\n", or "\r\n" kept as it was).
  struct Line
  {
    std::string text;
    bool carriage_return = false;
  };
  std::vector<Line> lines;
  {
    std::size_t start = 0;
    while (start < profile.size())
    {
      std::size_t end = profile.find('\n', start);
      const bool last = end == std::string_view::npos;
      if (last)
        end = profile.size();
      std::string_view text = profile.substr(start, end - start);
      Line line;
      if (text.ends_with('\r'))
      {
        line.carriage_return = true;
        text.remove_suffix(1);
      }
      line.text = std::string(text);
      lines.push_back(std::move(line));
      start = end + 1;
    }
  }
  const bool ends_with_newline = profile.ends_with('\n');
  // The section's first and last line (exclusive end).
  std::size_t first = lines.size();
  std::size_t end = lines.size();
  for (std::size_t i = 0; i < lines.size(); ++i)
  {
    const std::string_view text = detail::Trim(lines[i].text);
    if (first == lines.size())
    {
      if (text == section)
        first = i + 1;
      continue;
    }
    if (text.starts_with('['))
    {
      end = i;
      break;
    }
  }
  if (first == lines.size() && (lines.empty() || detail::Trim(lines.back().text) != section))
    return std::nullopt;
  // Where each key's line is in the section.
  const auto find_line = [&](std::string_view key) -> std::optional<std::size_t> {
    for (std::size_t i = first; i < end; ++i)
    {
      const std::string_view text = lines[i].text;
      const std::size_t equals = text.find('=');
      if (equals != std::string_view::npos && detail::Trim(text.substr(0, equals)) == key)
        return i;
    }
    return std::nullopt;
  };
  const auto value_of = [&](std::size_t line) {
    const std::string_view text = lines[line].text;
    return detail::Trim(text.substr(text.find('=') + 1));
  };
  const auto set_value = [&](std::size_t line, const std::string& value) {
    const std::string_view text = lines[line].text;
    const std::string key(detail::Trim(text.substr(0, text.find('='))));
    lines[line].text = key + " = " + value;
  };
  // The inputs of the kind that `button` has now (from its first key that
  // has a line), to give to the button that had `input`.
  std::vector<BindingTerm> old_inputs;
  for (const std::string_view key : buttons[button])
  {
    const std::optional<std::size_t> line = find_line(key);
    if (!line)
      continue;
    if (const auto terms = SplitBinding(value_of(*line)))
    {
      for (const BindingTerm& term : *terms)
      {
        if (SameKind(term, input) && term != input)
          old_inputs.push_back(term);
      }
    }
    break;
  }
  ChangeResult result;
  // The other buttons: the one with `input` gets the old inputs instead.
  for (std::size_t other = 0; other < buttons.size(); ++other)
  {
    if (other == button)
      continue;
    bool had = false;
    for (const std::string_view key : buttons[other])
    {
      const std::optional<std::size_t> line = find_line(key);
      if (!line)
        continue;
      std::optional<std::vector<BindingTerm>> terms = SplitBinding(value_of(*line));
      if (!terms || std::ranges::find(*terms, input) == terms->end())
        continue;
      had = true;
      std::vector<BindingTerm> changed;
      for (const BindingTerm& term : *terms)
      {
        if (term != input)
        {
          changed.push_back(term);
          continue;
        }
        for (const BindingTerm& old_input : old_inputs)
        {
          if (std::ranges::find(changed, old_input) == changed.end())
            changed.push_back(old_input);
        }
      }
      set_value(*line, JoinBinding(changed));
    }
    if (had && !result.swapped)
      result.swapped = other;
  }
  // The button itself: `input` in place of its inputs of the kind, where
  // the first of them was; the others stay.
  for (const std::string_view key : buttons[button])
  {
    const std::optional<std::size_t> line = find_line(key);
    if (!line)
    {
      lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(end),
                   Line{std::string(key) + " = " + JoinBinding({input}),
                        end > 0 && lines[end - 1].carriage_return});
      ++end;
      continue;
    }
    std::vector<BindingTerm> changed;
    if (const auto terms = SplitBinding(value_of(*line)))
    {
      bool placed = false;
      for (const BindingTerm& term : *terms)
      {
        if (!SameKind(term, input))
        {
          changed.push_back(term);
          continue;
        }
        if (!placed)
        {
          changed.push_back(input);
          placed = true;
        }
      }
      if (!placed)
        changed.push_back(input);
    }
    else
    {
      changed.push_back(input);  // edited by hand: replaced whole
    }
    set_value(*line, JoinBinding(changed));
  }
  for (std::size_t i = 0; i < lines.size(); ++i)
  {
    result.profile += lines[i].text;
    if (lines[i].carriage_return)
      result.profile += '\r';
    if (i + 1 < lines.size() || ends_with_newline)
      result.profile += '\n';
  }
  return result;
}

// ChangeButton on the profile file, which is replaced only when the new text
// is written whole.
inline std::optional<ChangeResult> ChangeButtonInFile(const std::filesystem::path& profile,
                                                      std::string_view section,
                                                      std::span<const ButtonKeys> buttons,
                                                      std::size_t button,
                                                      const BindingTerm& input, std::string* error)
{
  std::string text;
  {
    std::ifstream file(profile, std::ios::binary);
    if (!file)
    {
      if (error)
        *error = "can't read the controller profile";
      return std::nullopt;
    }
    text.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
  }
  std::optional<ChangeResult> result = ChangeButton(text, section, buttons, button, input);
  if (!result)
  {
    if (error)
      *error = "the controller profile has no " + std::string(section);
    return std::nullopt;
  }
  std::filesystem::path temporary = profile;
  temporary += ".tmp";
  {
    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
    file << result->profile;
    if (!file)
    {
      if (error)
        *error = "can't write the controller profile";
      return std::nullopt;
    }
  }
  std::error_code ec;
  std::filesystem::rename(temporary, profile, ec);
  if (ec)
  {
    std::filesystem::remove(temporary, ec);
    if (error)
      *error = "can't replace the controller profile";
    return std::nullopt;
  }
  return result;
}
}  // namespace moderngekko::frontend::controls
