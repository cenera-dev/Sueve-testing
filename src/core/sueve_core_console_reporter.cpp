#include "core/sueve_core_console_reporter.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_gate.hpp"
#include "core/sueve_core_text.hpp"

namespace sueve::detail {

enum class ConsoleTag : std::uint8_t {
  RUN_BOUNDARY,
  SUITE_BOUNDARY,
  RUN,
  BENCH,
  REGRESSION,
  OK,
  PASSED,
  FAILED,
  SKIPPED
};

enum class ConsoleColor : std::uint8_t { NONE, GREEN, RED, YELLOW };

namespace {

using Tag = ConsoleTag;
using Color = ConsoleColor;

struct TagStyle {
  std::string_view text;
  Color color = Color::NONE;
};

constexpr std::array<TagStyle, 9> TAG_STYLES = {{
    {.text = "[==========]", .color = Color::GREEN},
    {.text = "[----------]", .color = Color::GREEN},
    {.text = "[ RUN      ]", .color = Color::GREEN},
    {.text = "[    BENCH ]", .color = Color::GREEN},
    {.text = "[    BENCH ]", .color = Color::YELLOW},
    {.text = "[       OK ]", .color = Color::GREEN},
    {.text = "[  PASSED  ]", .color = Color::GREEN},
    {.text = "[  FAILED  ]", .color = Color::RED},
    {.text = "[  SKIPPED ]", .color = Color::YELLOW},
}};
static_assert(TAG_STYLES.size() == static_cast<std::size_t>(Tag::SKIPPED) + 1);

constexpr std::array<std::string_view, 4> COLOR_CODES = {
    "", "\x1b[32m", "\x1b[31m", "\x1b[33m"};
static_assert(COLOR_CODES.size() ==
              static_cast<std::size_t>(Color::YELLOW) + 1);

constexpr std::string_view COLOR_RESET = "\x1b[0m";

constexpr std::array<Tag, 3> STATUS_TAGS = {Tag::OK, Tag::FAILED, Tag::SKIPPED};
static_assert(STATUS_TAGS.size() ==
              static_cast<std::size_t>(TestStatus::SKIPPED) + 1);

struct LineDelimiters {
  std::string_view open;
  std::string_view close;
};

constexpr LineDelimiters MSVC_LINE = {.open = "(", .close = ")"};
constexpr LineDelimiters GCC_LINE = {.open = ":", .close = ""};

struct Noun {
  std::string_view singular;
  std::string_view plural;
};

constexpr Noun TEST_NOUN = {.singular = "test", .plural = "tests"};
constexpr Noun SUITE_NOUN = {.singular = "test suite", .plural = "test suites"};
constexpr Noun FAILED_TEST_NOUN = {.singular = "FAILED TEST",
                                   .plural = "FAILED TESTS"};
constexpr Noun REGRESSION_NOUN = {.singular = "BENCHMARK REGRESSION",
                                  .plural = "BENCHMARK REGRESSIONS"};

constexpr std::string_view UNKNOWN_FILE = "unknown file";
constexpr std::string_view MATCH_ALL_FILTER = "*";

static_assert(use_color(ColorMode::ALWAYS, false));
static_assert(use_color(ColorMode::ALWAYS, true));
static_assert(!use_color(ColorMode::NEVER, false));
static_assert(!use_color(ColorMode::NEVER, true));
static_assert(use_color(ColorMode::AUTO, true));
static_assert(!use_color(ColorMode::AUTO, false));

static_assert(resolve_location_style(LocationStyle::AUTO,
                                     LocationStyle::MSVC) ==
              LocationStyle::MSVC);
static_assert(resolve_location_style(LocationStyle::AUTO, LocationStyle::GCC) ==
              LocationStyle::GCC);
static_assert(resolve_location_style(LocationStyle::GCC, LocationStyle::MSVC) ==
              LocationStyle::GCC);
static_assert(resolve_location_style(LocationStyle::MSVC, LocationStyle::GCC) ==
              LocationStyle::MSVC);

const TagStyle& style_of(Tag tag) {
  return TAG_STYLES[static_cast<std::size_t>(tag)];
}

Tag tag_of(TestStatus status) {
  return STATUS_TAGS[static_cast<std::size_t>(status)];
}

const LineDelimiters& line_delimiters(LocationStyle style) {
  return style == LocationStyle::MSVC ? MSVC_LINE : GCC_LINE;
}

std::string count_of(std::size_t count, Noun noun) {
  std::string text = std::to_string(count);
  text += ' ';
  text += count == 1 ? noun.singular : noun.plural;
  return text;
}

std::string full_name(const TestCase& test_case) {
  return detail::full_name(test_case.suite, test_case.name);
}

std::string in_parentheses(std::int64_t duration_ms, std::string_view suffix) {
  return " (" + std::to_string(duration_ms) + " ms" + std::string(suffix) + ")";
}

std::string tests_from(std::size_t test_count, std::string_view source) {
  return count_of(test_count, TEST_NOUN) + " from " + std::string(source);
}

std::string tests_from_suites(std::size_t test_count, std::size_t suite_count) {
  return tests_from(test_count, count_of(suite_count, SUITE_NOUN));
}

std::string end_count_of(std::size_t count, Noun noun) {
  constexpr std::size_t gtest_count_width = 2;
  std::string text = count_of(count, noun);
  const std::size_t digits = std::to_string(count).size();
  if (digits < gtest_count_width) {
    text.insert(0, gtest_count_width - digits, ' ');
  }
  return text;
}

constexpr int SIGNIFICANT_DIGITS = 3;
constexpr double UNIT_FACTOR = 1000.0;
// A larger value would round to 1000 of its unit.
constexpr double FIRST_VALUE_OF_NEXT_UNIT = 999.5;

constexpr std::array<std::string_view, 4> TIME_UNITS = {" ns", " us", " ms",
                                                        " s"};

std::string three_digits_of(double value) {
  std::array<char, 16> digits{};
  const std::to_chars_result end =
      std::to_chars(digits.data(), digits.data() + digits.size(), value,
                    std::chars_format::general, SIGNIFICANT_DIGITS);
  return {digits.data(), end.ptr};
}

std::string time_text(double value_ns) {
  double value = value_ns;
  std::size_t unit = 0;
  while (value >= FIRST_VALUE_OF_NEXT_UNIT && unit + 1 < TIME_UNITS.size()) {
    value /= UNIT_FACTOR;
    ++unit;
  }
  return three_digits_of(value) + std::string(TIME_UNITS[unit]);
}

std::string bench_text(const BenchResult& result) {
  return "median " + time_text(result.median_ns) + " [" +
         time_text(result.low_ns) + ", " + time_text(result.high_ns) + "], " +
         std::to_string(result.samples_ns.size()) + " x " +
         std::to_string(result.iterations);
}

std::string regression_text(const BenchResult& result) {
  constexpr double percent = 100.0;
  return "regression +" + three_digits_of(result.change * percent) +
         "% (baseline median " + time_text(result.baseline_median_ns) + ")";
}

constexpr std::size_t MAX_GATE_LINES = 10;
constexpr std::string_view GATE_FAILED = " GATE FAILED";

bool has_test_case(const GateReason& reason) {
  return !reason.suite.empty() || !reason.name.empty();
}

std::string reason_line(const GateReason& reason) {
  std::string line = "gate: ";
  line += gate_reason_name(reason.kind);
  if (has_test_case(reason)) {
    line += ": " + detail::full_name(reason.suite, reason.name);
  }
  return line;
}

}  // namespace

ConsoleReporter::ConsoleReporter(OutputSink& sink, bool color,
                                 LocationStyle style, SeedNote seed_note)
    : _sink(&sink), _color(color), _style(style), _seed_note(seed_note) {}

void ConsoleReporter::on_run_start(const RunInfo& info) {
  if (!info.filter.empty() && info.filter != MATCH_ALL_FILTER) {
    write("Note: filter = ");
    write_line(info.filter);
  }
  write_seed_note(info);
}

void ConsoleReporter::on_iteration_start(int iteration, const RunInfo& info) {
  _regression_count = 0;
  if (iteration > 1) {
    write("\nRepeating all tests (iteration ");
    write(std::to_string(iteration));
    write(") . . .\n\n");
  }
  write_tagged_line(
      Tag::RUN_BOUNDARY,
      "Running " + tests_from_suites(info.test_count, info.suite_count) + ".");
}

void ConsoleReporter::on_suite_start(const SuiteInfo& suite) {
  write_tagged_line(Tag::SUITE_BOUNDARY,
                    tests_from(suite.test_count, suite.name));
  _sink->flush();
}

void ConsoleReporter::on_test_start(const TestCase& test_case) {
  write_tagged_line(Tag::RUN, full_name(test_case));
  _sink->flush();
}

void ConsoleReporter::on_assertion_failed(
    [[maybe_unused]] const TestCase& test_case, const Failure& failure) {
  write_failure(failure);
}

void ConsoleReporter::on_run_level_failure(const Failure& failure) {
  write_failure(failure);
}

void ConsoleReporter::on_bench_result(const TestCase& test_case,
                                      const BenchResult& result) {
  write_tagged_line(Tag::BENCH,
                    full_name(test_case) + ": " + bench_text(result));
  if (result.verdict == BenchVerdict::REGRESSION) {
    ++_regression_count;
    write_tagged_line(Tag::REGRESSION,
                      full_name(test_case) + ": " + regression_text(result));
  }
  _sink->flush();
}

void ConsoleReporter::on_test_end(const TestResult& result) {
  if (result.status == TestStatus::SKIPPED) {
    write_skip(result);
  }
  write_tagged_line(
      tag_of(result.status),
      full_name(*result.test_case) + in_parentheses(result.duration_ms, ""));
  _sink->flush();
}

void ConsoleReporter::on_suite_end(const SuiteResult& suite) {
  write_tagged_line(Tag::SUITE_BOUNDARY,
                    tests_from(suite.test_count, suite.name) +
                        in_parentheses(suite.duration_ms, " total"));
  write("\n");
}

void ConsoleReporter::on_iteration_end([[maybe_unused]] int iteration,
                                       const RunSummary& summary) {
  write_tagged_line(Tag::RUN_BOUNDARY,
                    tests_from_suites(summary.test_count, summary.suite_count) +
                        " ran." +
                        in_parentheses(summary.duration_ms, " total"));
  write_tagged_line(Tag::PASSED, count_of(summary.passed, TEST_NOUN) + ".");
  write_test_list(Tag::SKIPPED, summary.skipped);
  write_test_list(Tag::FAILED, summary.failed);
  if (!summary.failed.empty()) {
    write_end_line(Color::RED,
                   end_count_of(summary.failed.size(), FAILED_TEST_NOUN));
  }
  if (_regression_count > 0) {
    write_end_line(Color::YELLOW,
                   end_count_of(_regression_count, REGRESSION_NOUN));
  }
  _sink->flush();
}

void ConsoleReporter::on_warning(std::string_view text) {
  write_colored_line(Color::YELLOW, text);
  _sink->flush();
}

void ConsoleReporter::on_error(std::string_view text) {
  write_colored_line(Color::RED, text);
  _sink->flush();
}

void ConsoleReporter::write_gate(const GateResult& gate) {
  if (gate.passed) {
    return;
  }
  write("\n");
  const std::size_t shown = std::min(gate.reasons.size(), MAX_GATE_LINES);
  for (const GateReason& reason : std::span(gate.reasons).first(shown)) {
    write_colored_line(Color::RED, reason_line(reason));
  }
  if (const std::size_t more = gate.reasons.size() - shown; more > 0) {
    write_colored_line(Color::RED,
                       "... and " + std::to_string(more) + " more.");
  }
  write_colored_line(Color::RED, GATE_FAILED);
  _sink->flush();
}

void ConsoleReporter::write(std::string_view text) { _sink->write(text); }

void ConsoleReporter::write_line(std::string_view text) {
  write(text);
  write("\n");
}

void ConsoleReporter::write_colored(Color color, std::string_view text) {
  if (!_color || color == Color::NONE) {
    write(text);
    return;
  }
  write(COLOR_CODES[static_cast<std::size_t>(color)]);
  write(text);
  write(COLOR_RESET);
}

void ConsoleReporter::write_colored_line(Color color, std::string_view text) {
  write_colored(color, text);
  write("\n");
}

void ConsoleReporter::write_tagged_line(Tag tag, std::string_view text) {
  const TagStyle& style = style_of(tag);
  write_colored(style.color, style.text);
  write(" ");
  write_line(text);
}

void ConsoleReporter::write_seed_note(const RunInfo& info) {
  if (!info.shuffle && _seed_note == SeedNote::ONLY_WITH_SHUFFLE) {
    return;
  }
  write(info.shuffle ? "Note: shuffle seed = " : "Note: seed = ");
  write_line(std::to_string(info.seed));
}

std::string location_text(std::string_view file, std::uint_least32_t line,
                          LocationStyle style) {
  if (file.empty()) {
    return std::string(UNKNOWN_FILE);
  }
  const LineDelimiters& delimiters = line_delimiters(style);
  std::string text(file);
  text += delimiters.open;
  text += std::to_string(line);
  text += delimiters.close;
  return text;
}

void ConsoleReporter::write_location(std::string_view file,
                                     std::uint_least32_t line) {
  write(location_text(file, line, _style));
}

void ConsoleReporter::write_failure(const Failure& failure) {
  write_location(failure.file, failure.line);
  write(": error: ");
  write_line(failure.message);
  _sink->flush();
}

void ConsoleReporter::write_skip(const TestResult& result) {
  write_location(result.skip_file, result.skip_line);
  write(": Skipped\n");
  write_line(result.skip_reason);
}

void ConsoleReporter::write_end_line(Color color, std::string_view text) {
  write("\n");
  write_colored_line(color, text);
}

void ConsoleReporter::write_test_list(
    Tag tag, const std::vector<const TestCase*>& test_cases) {
  if (test_cases.empty()) {
    return;
  }
  write_tagged_line(tag,
                    count_of(test_cases.size(), TEST_NOUN) + ", listed below:");
  for (const TestCase* test_case : test_cases) {
    write_tagged_line(tag, full_name(*test_case));
  }
}

}  // namespace sueve::detail
