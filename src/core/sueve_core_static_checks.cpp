#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_matcher.hpp"
#include "sueve/sueve_core_printer.hpp"
#include "sueve/sueve_core_run_config.hpp"

namespace sueve {

static_assert(std::is_same_v<std::underlying_type_t<ColorMode>, std::uint8_t>);
static_assert(
    std::is_same_v<std::underlying_type_t<LocationStyle>, std::uint8_t>);
static_assert(
    std::is_same_v<std::underlying_type_t<ReporterKind>, std::uint8_t>);
static_assert(std::is_same_v<std::underlying_type_t<ListFormat>, std::uint8_t>);
static_assert(std::is_same_v<std::underlying_type_t<TestStatus>, std::uint8_t>);

static_assert(static_cast<int>(TestStatus::PASSED) == 0);
static_assert(static_cast<int>(TestStatus::FAILED) == 1);
static_assert(static_cast<int>(TestStatus::SKIPPED) == 2);

static_assert(
    std::is_same_v<std::underlying_type_t<BenchVerdict>, std::uint8_t>);

static_assert(static_cast<int>(BenchVerdict::NONE) == 0);
static_assert(static_cast<int>(BenchVerdict::NEW) == 1);
static_assert(static_cast<int>(BenchVerdict::SAME) == 2);
static_assert(static_cast<int>(BenchVerdict::FASTER) == 3);
static_assert(static_cast<int>(BenchVerdict::REGRESSION) == 4);

static_assert(BenchResult{}.iterations == 0);
static_assert(BenchResult{}.samples_ns.empty());
static_assert(BenchResult{}.median_ns == 0);
static_assert(BenchResult{}.low_ns == 0);
static_assert(BenchResult{}.high_ns == 0);
static_assert(BenchResult{}.min_ns == 0);
static_assert(BenchResult{}.max_ns == 0);
static_assert(BenchResult{}.baseline_median_ns == 0);
static_assert(BenchResult{}.change == 0);
static_assert(BenchResult{}.verdict == BenchVerdict::NONE);

static_assert(PropertyResult{}.cases == 0);
static_assert(PropertyResult{}.discarded == 0);
static_assert(PropertyResult{}.shrinks == 0);
static_assert(PropertyResult{}.seed == 0);
static_assert(PropertyResult{}.counterexample.empty());

static_assert(Artifact{.path = "p", .label = "l"}.label == "l");
static_assert(PropertyArgument{.name = "n", .text = "t"}.text == "t");

static_assert(RunConfig{}.filter == "*");
static_assert(RunConfig{}.repeat == 1);
static_assert(!RunConfig{}.shuffle);
static_assert(RunConfig{}.seed == 0);
static_assert(RunConfig{}.color == ColorMode::AUTO);
static_assert(RunConfig{}.location_style == LocationStyle::AUTO);
static_assert(!RunConfig{}.fail_fast);
static_assert(!RunConfig{}.list_tests);
static_assert(!RunConfig{}.bench);
static_assert(RunConfig{}.bench_samples == 30);
static_assert(RunConfig{}.bench_time_ms == 10);
static_assert(RunConfig{}.bench_threshold == 10.0);
static_assert(!RunConfig{}.fail_on_regression);
static_assert(RunConfig{}.property_cases == 100);
static_assert(!RunConfig{}.results_path.has_value());
static_assert(!RunConfig{}.baseline_path.has_value());
static_assert(!RunConfig{}.strict);
static_assert(!RunConfig{}.allowed_skips_path.has_value());
static_assert(RunConfig{}.reporter == ReporterKind::CONSOLE);
static_assert(RunConfig{}.skip_exit_code == 0);
static_assert(RunConfig{}.list_format == ListFormat::TEXT);
static_assert(!RunConfig{}.break_on_failure);

// Outside the unnamed namespace: these functions exist only for overload
// resolution and have no definition. With internal linkage, Clang reports them
// as not needed and GCC as never defined.
namespace static_check_probe {

struct TextWithOperator : std::atomic<const char*> {
  friend std::ostream& operator<<(std::ostream& os,
                                  const TextWithOperator& text);
};

struct CustomOnly {};
void print_to(const CustomOnly& value, std::ostream& os);

struct CustomAndStream {};
void print_to(const CustomAndStream& value, std::ostream& os);
std::ostream& operator<<(std::ostream& os, const CustomAndStream& value);

enum class CustomEnum : std::uint8_t { VALUE };
void print_to(CustomEnum value, std::ostream& os);

struct StreamOnly {};
std::ostream& operator<<(std::ostream& os, const StreamOnly& value);

enum class StreamEnum : std::uint8_t { VALUE };
std::ostream& operator<<(std::ostream& os, StreamEnum value);

}  // namespace static_check_probe

namespace {

using detail::PRINT_RULE;
using detail::PrintRule;
using detail::prints_standard_text;
using static_check_probe::CustomAndStream;
using static_check_probe::CustomEnum;
using static_check_probe::CustomOnly;
using static_check_probe::StreamEnum;
using static_check_probe::StreamOnly;
using static_check_probe::TextWithOperator;

enum class ScopedEnum : std::uint8_t { VALUE };
enum UnscopedEnum : std::uint8_t { UNSCOPED_VALUE };

struct TriviallyCopyable {
  int a;
  float b;
};

struct NotTriviallyCopyable {
  std::string text;
};

static_assert(PRINT_RULE<CustomOnly> == PrintRule::CUSTOM);
static_assert(PRINT_RULE<CustomAndStream> == PrintRule::CUSTOM);
static_assert(PRINT_RULE<CustomEnum> == PrintRule::CUSTOM);

static_assert(PRINT_RULE<bool> == PrintRule::BOOL);
static_assert(PRINT_RULE<const bool> == PrintRule::BOOL);

static_assert(PRINT_RULE<char> == PrintRule::CHARACTER);
static_assert(PRINT_RULE<char8_t> == PrintRule::CHARACTER);
static_assert(PRINT_RULE<char16_t> == PrintRule::CHARACTER);
static_assert(PRINT_RULE<char32_t> == PrintRule::CHARACTER);
static_assert(PRINT_RULE<wchar_t> == PrintRule::CHARACTER);

static_assert(PRINT_RULE<signed char> == PrintRule::BYTE);
static_assert(PRINT_RULE<unsigned char> == PrintRule::BYTE);
static_assert(PRINT_RULE<std::uint8_t> == PrintRule::BYTE);
static_assert(PRINT_RULE<std::byte> == PrintRule::BYTE);

static_assert(PRINT_RULE<const char*> == PrintRule::STRING);
static_assert(PRINT_RULE<char*> == PrintRule::STRING);
static_assert(PRINT_RULE<std::remove_cvref_t<decltype("line\n")>> ==
              PrintRule::STRING);
static_assert(PRINT_RULE<std::string> == PrintRule::STRING);
static_assert(PRINT_RULE<std::string_view> == PrintRule::STRING);

static_assert(PRINT_RULE<int*> == PrintRule::POINTER);
static_assert(PRINT_RULE<volatile char*> == PrintRule::POINTER);
static_assert(PRINT_RULE<const void*> == PrintRule::POINTER);
static_assert(PRINT_RULE<const unsigned char*> == PrintRule::POINTER);
static_assert(PRINT_RULE<const wchar_t*> == PrintRule::POINTER);
static_assert(PRINT_RULE<void (*)()> == PrintRule::POINTER);
static_assert(PRINT_RULE<void()> == PrintRule::POINTER);
static_assert(PRINT_RULE<int(int) noexcept> == PrintRule::POINTER);
static_assert(PRINT_RULE<std::nullptr_t> == PrintRule::POINTER);

static_assert(PRINT_RULE<float> == PrintRule::FLOATING);
static_assert(PRINT_RULE<double> == PrintRule::FLOATING);

static_assert(PRINT_RULE<ScopedEnum> == PrintRule::ENUMERATION);
static_assert(PRINT_RULE<UnscopedEnum> == PrintRule::ENUMERATION);
static_assert(PRINT_RULE<StreamEnum> == PrintRule::ENUMERATION);

static_assert(PRINT_RULE<int> == PrintRule::STREAM);
static_assert(PRINT_RULE<std::int64_t> == PrintRule::STREAM);
static_assert(PRINT_RULE<StreamOnly> == PrintRule::STREAM);

static_assert(PRINT_RULE<std::atomic<const char*>> == PrintRule::STREAM);
static_assert(PRINT_RULE<TextWithOperator> == PrintRule::STREAM);

static_assert(prints_standard_text<std::atomic<char*>>);
static_assert(prints_standard_text<std::atomic<const char*>>);
static_assert(prints_standard_text<std::atomic<const signed char*>>);
static_assert(prints_standard_text<std::atomic<unsigned char*>>);
static_assert(!prints_standard_text<TextWithOperator>);
static_assert(!prints_standard_text<std::atomic<volatile char*>>);
static_assert(!prints_standard_text<std::atomic<int>>);

static_assert(PRINT_RULE<std::nullopt_t> == PrintRule::OPTIONAL_VALUE);
static_assert(PRINT_RULE<std::optional<int>> == PrintRule::OPTIONAL_VALUE);
static_assert(PRINT_RULE<std::optional<std::string>> ==
              PrintRule::OPTIONAL_VALUE);

static_assert(PRINT_RULE<std::pair<int, char>> == PrintRule::TUPLE);
static_assert(PRINT_RULE<std::tuple<>> == PrintRule::TUPLE);
static_assert(PRINT_RULE<std::tuple<int, std::string>> == PrintRule::TUPLE);

static_assert(PRINT_RULE<std::vector<int>> == PrintRule::RANGE);
static_assert(PRINT_RULE<std::vector<bool>> == PrintRule::RANGE);
static_assert(PRINT_RULE<std::array<int, 3>> == PrintRule::RANGE);
static_assert(PRINT_RULE<std::map<int, int>> == PrintRule::RANGE);

static_assert(PRINT_RULE<volatile TriviallyCopyable> == PrintRule::FALLBACK);
static_assert(PRINT_RULE<int TriviallyCopyable::* volatile> ==
              PrintRule::FALLBACK);
static_assert(PRINT_RULE<volatile std::string> == PrintRule::FALLBACK);
static_assert(PRINT_RULE<volatile std::nullopt_t> == PrintRule::FALLBACK);
static_assert(PRINT_RULE<volatile std::atomic<int>> == PrintRule::STREAM);
static_assert(PRINT_RULE<volatile int> == PrintRule::STREAM);
static_assert(PRINT_RULE<TriviallyCopyable> == PrintRule::FALLBACK);
static_assert(PRINT_RULE<int TriviallyCopyable::*> == PrintRule::FALLBACK);
static_assert(PRINT_RULE<NotTriviallyCopyable> == PrintRule::FALLBACK);

struct IntMatcher {
  bool matches(int value) const;
  void describe(std::ostream& os) const;
};

struct MatcherWithoutDescribe {
  bool matches(int value) const;
};

struct MatcherWithoutMatches {
  void describe(std::ostream& os) const;
};

struct MatcherWithVoidMatches {
  void matches(int value) const;
  void describe(std::ostream& os) const;
};

struct MatcherWithMutableMatches {
  bool matches(int value);
  void describe(std::ostream& os) const;
};

static_assert(matcher<IntMatcher, int>);
static_assert(matcher<IntMatcher, std::int16_t>);
static_assert(!matcher<IntMatcher, std::string>);
static_assert(!matcher<MatcherWithoutDescribe, int>);
static_assert(!matcher<MatcherWithoutMatches, int>);
static_assert(!matcher<MatcherWithVoidMatches, int>);
static_assert(!matcher<MatcherWithMutableMatches, int>);

}  // namespace

}  // namespace sueve
