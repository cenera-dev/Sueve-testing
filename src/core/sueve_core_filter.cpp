#include "core/sueve_core_filter.hpp"

#include <algorithm>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

namespace {

class FullName {
 public:
  constexpr FullName(std::string_view suite, std::string_view name)
      : _suite(suite), _name(name) {}

  constexpr std::size_t size() const {
    return _suite.size() + 1 + _name.size();
  }

  constexpr char at(std::size_t index) const {
    if (index < _suite.size()) {
      return _suite[index];
    }
    if (index == _suite.size()) {
      return '.';
    }
    return _name[index - _suite.size() - 1];
  }

 private:
  std::string_view _suite;
  std::string_view _name;
};

constexpr char PATTERN_SEPARATOR = ':';
constexpr char NEGATIVE_SEPARATOR = '-';
constexpr std::string_view MATCH_ALL = "*";

constexpr bool matches_character(char pattern_char, char text_char) {
  return pattern_char == '?' || pattern_char == text_char;
}

constexpr bool only_stars_from(std::string_view pattern, std::size_t position) {
  return pattern.find_first_not_of('*', position) == std::string_view::npos;
}

// Iterative: on a mismatch, only the most recent '*' takes one more character.
// The cost stays at O(pattern * text), with no exponential backtracking.
constexpr bool matches(std::string_view pattern, const FullName& text) {
  std::size_t pattern_pos = 0;
  std::size_t text_pos = 0;
  std::size_t star_pos = std::string_view::npos;
  std::size_t star_text_pos = 0;
  while (text_pos < text.size()) {
    const bool has_pattern = pattern_pos < pattern.size();
    if (has_pattern && pattern[pattern_pos] == '*') {
      star_pos = pattern_pos++;
      star_text_pos = text_pos;
    } else if (has_pattern &&
               matches_character(pattern[pattern_pos], text.at(text_pos))) {
      ++pattern_pos;
      ++text_pos;
    } else if (star_pos != std::string_view::npos) {
      pattern_pos = star_pos + 1;
      text_pos = ++star_text_pos;
    } else {
      return false;
    }
  }
  return only_stars_from(pattern, pattern_pos);
}

constexpr bool matches_any(std::string_view patterns, const FullName& text) {
  while (!patterns.empty()) {
    const std::size_t end =
        std::min(patterns.find(PATTERN_SEPARATOR), patterns.size());
    const std::string_view pattern = patterns.substr(0, end);
    if (!pattern.empty() && matches(pattern, text)) {
      return true;
    }
    patterns.remove_prefix(std::min(end + 1, patterns.size()));
  }
  return false;
}

constexpr bool has_pattern(std::string_view patterns) {
  return patterns.find_first_not_of(PATTERN_SEPARATOR) !=
         std::string_view::npos;
}

struct FilterParts {
  std::string_view positive;
  std::string_view negative;
};

constexpr FilterParts split_filter(std::string_view text) {
  const std::size_t dash = std::min(text.find(NEGATIVE_SEPARATOR), text.size());
  const std::string_view positive = text.substr(0, dash);
  const std::string_view negative =
      text.substr(std::min(dash + 1, text.size()));
  return {.positive = has_pattern(positive) ? positive : MATCH_ALL,
          .negative = negative};
}

constexpr bool is_selected(const FilterParts& parts, const FullName& text) {
  return matches_any(parts.positive, text) &&
         !matches_any(parts.negative, text);
}

constexpr bool is_selected(std::string_view filter, std::string_view suite,
                           std::string_view name) {
  return is_selected(split_filter(filter), FullName(suite, name));
}

static_assert(is_selected("*", "MathSuite", "Vec3Add"));
static_assert(is_selected("*", "RenderSuite", "SlowPbr"));

static_assert(is_selected("MathSuite.*", "MathSuite", "Normalize"));
static_assert(!is_selected("MathSuite.*", "EcsSuite", "AddEntity"));
static_assert(!is_selected("MathSuite.*", "MathSuiteX", "Vec3Add"));

static_assert(is_selected("MathSuite.*:EcsSuite.Add*", "MathSuite", "Vec3Add"));
static_assert(is_selected("MathSuite.*:EcsSuite.Add*", "EcsSuite",
                          "AddEntity"));
static_assert(!is_selected("MathSuite.*:EcsSuite.Add*", "EcsSuite", "Remove"));

static_assert(!is_selected("-*Slow*", "RenderSuite", "SlowPbr"));
static_assert(is_selected("-*Slow*", "RenderSuite", "Clear"));

static_assert(is_selected("MathSuite.*-MathSuite.Normalize", "MathSuite",
                          "Vec3Add"));
static_assert(!is_selected("MathSuite.*-MathSuite.Normalize", "MathSuite",
                           "Normalize"));

static_assert(is_selected("Math?uite.Vec3Add", "MathSuite", "Vec3Add"));
static_assert(!is_selected("MathSuite.Vec3Ad?", "MathSuite", "Vec3Ad"));
static_assert(is_selected("*Suite*.*e*", "EcsSuite", "Remove"));
static_assert(!is_selected("*Suite*.*z*", "EcsSuite", "Remove"));

static_assert(is_selected("", "EcsSuite", "Remove"));
static_assert(is_selected("-", "EcsSuite", "Remove"));
static_assert(is_selected(":", "EcsSuite", "Remove"));
static_assert(is_selected("EcsSuite.*:", "EcsSuite", "Remove"));
static_assert(!is_selected("EcsSuite.*:", "MathSuite", "Vec3Add"));
static_assert(is_selected("-EcsSuite.*:", "MathSuite", "Vec3Add"));
static_assert(!is_selected("-EcsSuite.*:", "EcsSuite", "Remove"));

bool is_plain(char character) {
  return ('a' <= character && character <= 'z') ||
         ('A' <= character && character <= 'Z') ||
         ('0' <= character && character <= '9') || character == '_';
}

// A '-', '*' or ':' has a meaning in a filter, a '$' in a shell, and the
// command line can have another encoding than the name. A '?' selects each.
std::string filter_part(std::string_view name) {
  std::string part;
  for (const char character : name) {
    part += is_plain(character) ? character : '?';
  }
  return part;
}

std::string pattern_of(const TestCase& test) {
  return filter_part(test.suite) + '.' + filter_part(test.name);
}

bool is_same(const TestCase& first, const TestCase& second) {
  return first.suite == second.suite && first.name == second.name;
}

}  // namespace

bool is_valid_filter(std::string_view text) {
  return std::ranges::count(text, NEGATIVE_SEPARATOR) <= 1;
}

Filter::Filter(std::string_view text) {
  const FilterParts parts = split_filter(text);
  _positive = parts.positive;
  _negative = parts.negative;
}

bool Filter::selects(std::string_view suite, std::string_view name) const {
  return is_selected(FilterParts{.positive = _positive, .negative = _negative},
                     FullName(suite, name));
}

// A '?' can also select other test cases. The negative part removes each of
// them whose pattern does not also select the test case, once.
std::string exact_filter(const TestCase& test,
                         std::span<const TestCase> tests) {
  std::string positive = pattern_of(test);
  if (positive.find('?') == std::string::npos) {
    return positive;
  }
  const Filter selection(positive);
  std::vector<std::string> excluded;
  for (const TestCase& other : tests) {
    if (is_same(other, test) || !selection.selects(other.suite, other.name)) {
      continue;
    }
    std::string pattern = pattern_of(other);
    if (!Filter(pattern).selects(test.suite, test.name) &&
        std::ranges::find(excluded, pattern) == excluded.end()) {
      excluded.push_back(std::move(pattern));
    }
  }
  std::string filter = positive;
  for (const std::string& pattern : excluded) {
    filter.append(filter == positive ? "-" : ":").append(pattern);
  }
  return filter;
}

}  // namespace sueve::detail
