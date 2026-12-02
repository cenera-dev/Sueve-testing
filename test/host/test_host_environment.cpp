#include <crtdbg.h>
#include <malloc.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>

#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_entry_impl.hpp"
#include "core/test_core_fake_host.hpp"
#include "host/sueve_host_environment.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::environment_value;
using sueve::detail::stored_run_config;

constexpr const char* VARIABLE = "SUEVE_TEST_HOST_ENVIRONMENT";
constexpr const char* UNSET = "";

class ScopedVariable {
 public:
  ScopedVariable(const char* name, const char* value)
      : _name(name), _previous(environment_value(name).value_or(UNSET)) {
    _putenv_s(name, value);
  }
  ~ScopedVariable() { _putenv_s(_name, _previous.c_str()); }
  ScopedVariable(const ScopedVariable&) = delete;
  ScopedVariable& operator=(const ScopedVariable&) = delete;

 private:
  const char* _name;
  std::string _previous;
};

int invalid_parameter_count = 0;

void count_invalid_parameter(const wchar_t* /*expression*/,
                             const wchar_t* /*function*/,
                             const wchar_t* /*file*/, unsigned int /*line*/,
                             std::uintptr_t /*reserved*/) {
  ++invalid_parameter_count;
}

// The default handler ends the process, and the debug library asks the user.
class ScopedInvalidParameterHandler {
 public:
  ScopedInvalidParameterHandler() = default;
  ~ScopedInvalidParameterHandler() {
    _CrtSetReportMode(_CRT_ASSERT, _previous_mode);
    _set_invalid_parameter_handler(_previous_handler);
  }
  ScopedInvalidParameterHandler(const ScopedInvalidParameterHandler&) = delete;
  ScopedInvalidParameterHandler& operator=(
      const ScopedInvalidParameterHandler&) = delete;

 private:
  _invalid_parameter_handler _previous_handler =
      _set_invalid_parameter_handler(count_invalid_parameter);
  [[maybe_unused]] int _previous_mode = _CrtSetReportMode(_CRT_ASSERT, 0);
};

// The user can set this flag. It keeps a released block in the heap.
class ScopedImmediateRelease {
 public:
  ScopedImmediateRelease() {
    _CrtSetDbgFlag(_previous_flags & ~_CRTDBG_DELAY_FREE_MEM_DF);
  }
  ~ScopedImmediateRelease() { _CrtSetDbgFlag(_previous_flags); }
  ScopedImmediateRelease(const ScopedImmediateRelease&) = delete;
  ScopedImmediateRelease& operator=(const ScopedImmediateRelease&) = delete;

 private:
  [[maybe_unused]] int _previous_flags = _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG);
};

// The low-fragmentation heap serves repeated blocks of up to 16 KiB. The debug
// heap and std::string add bytes to a block.
constexpr std::size_t LARGE_SIZE = 20011;
constexpr std::size_t MAX_EXTRA_SIZE = 128;

bool is_large_block(const _HEAPINFO& entry) {
  return entry._useflag == _USEDENTRY && entry._size >= LARGE_SIZE &&
         entry._size <= LARGE_SIZE + MAX_EXTRA_SIZE;
}

constexpr int MAX_HEAP_ENTRIES = 1'000'000;

// The limit stops a walk of a damaged heap that has no end.
std::optional<int> walk_large_blocks(int max_entries) {
  int count = 0;
  _HEAPINFO entry{};
  int status = _heapwalk(&entry);
  for (int i = 0; i < max_entries && status == _HEAPOK; ++i) {
    count += is_large_block(entry) ? 1 : 0;
    status = _heapwalk(&entry);
  }
  return status == _HEAPEND ? std::optional<int>(count) : std::nullopt;
}

// A thread of the system that frees a block can disturb a walk.
std::optional<int> large_block_count() {
  constexpr int attempts = 10;
  for (int i = 0; i < attempts; ++i) {
    const std::optional<int> count = walk_large_blocks(MAX_HEAP_ENTRIES);
    if (count.has_value() && count == walk_large_blocks(MAX_HEAP_ENTRIES)) {
      return count;
    }
  }
  return std::nullopt;
}

std::optional<std::string> value_of_a_null_name() {
  const ScopedInvalidParameterHandler handler;
  return environment_value(nullptr);
}

sueve::InitStatus init_without_arguments() {
  int argc = 0;
  return sueve::init(argc, nullptr);
}

TEST(EnvironmentTest, GivesTheValueOfTheVariable) {
  const ScopedVariable variable(VARIABLE, "a value = 1");
  EXPECT_EQ(environment_value(VARIABLE), "a value = 1");
}

TEST(EnvironmentTest, GivesNoValueWhenTheVariableIsNotSet) {
  const ScopedVariable variable(VARIABLE, UNSET);
  EXPECT_FALSE(environment_value(VARIABLE).has_value());
}

TEST(EnvironmentTest, GivesNoValueWhenTheReadFails) {
  invalid_parameter_count = 0;
  const std::optional<std::string> value = value_of_a_null_name();
  ASSERT_EQ(invalid_parameter_count, 1);
  EXPECT_FALSE(value.has_value());
}

TEST(EnvironmentTest, HeapWalkStopsAtItsLimit) {
  EXPECT_FALSE(walk_large_blocks(1).has_value());
}

// The count with the value proves that the walk finds a block of this size. It
// fails when a tool replaces the heap, for example AddressSanitizer.
TEST(EnvironmentTest, ReleasesTheBuffer) {
  const ScopedImmediateRelease immediate_release;
  const std::string text(LARGE_SIZE, 'x');
  const ScopedVariable variable(VARIABLE, text.c_str());
  const std::optional<int> count_before = large_block_count();
  ASSERT_TRUE(count_before.has_value());
  std::optional<std::string> value = environment_value(VARIABLE);
  ASSERT_TRUE(value == text);
  EXPECT_EQ(large_block_count(), *count_before + 1);
  value.reset();
  EXPECT_EQ(large_block_count(), *count_before);
}

class InitEnvironmentTest : public sueve::Test {
 private:
  ScopedVariable _filter{"SUEVE_FILTER", UNSET};
  ScopedVariable _seed{"SUEVE_SEED", UNSET};
  ScopedVariable _color{"SUEVE_COLOR", UNSET};
  ScopedVariable _no_color{"NO_COLOR", UNSET};
};

TEST_F(InitEnvironmentTest, UsesTheDefaultsWithoutVariables) {
  EXPECT_EQ(init_without_arguments(), sueve::InitStatus::READY);
  EXPECT_EQ(stored_run_config().filter, "*");
  EXPECT_EQ(stored_run_config().seed, 0U);
  EXPECT_EQ(stored_run_config().color, sueve::ColorMode::AUTO);
}

TEST_F(InitEnvironmentTest, ReadsSueveFilter) {
  const ScopedVariable variable("SUEVE_FILTER", "A.*");
  EXPECT_EQ(init_without_arguments(), sueve::InitStatus::READY);
  EXPECT_EQ(stored_run_config().filter, "A.*");
}

TEST_F(InitEnvironmentTest, ReadsSueveSeed) {
  const ScopedVariable variable("SUEVE_SEED", "7");
  EXPECT_EQ(init_without_arguments(), sueve::InitStatus::READY);
  EXPECT_EQ(stored_run_config().seed, 7U);
}

TEST_F(InitEnvironmentTest, ReadsSueveColor) {
  const ScopedVariable variable("SUEVE_COLOR", "always");
  EXPECT_EQ(init_without_arguments(), sueve::InitStatus::READY);
  EXPECT_EQ(stored_run_config().color, sueve::ColorMode::ALWAYS);
}

TEST_F(InitEnvironmentTest, ReadsNoColor) {
  const ScopedVariable variable("NO_COLOR", "1");
  EXPECT_EQ(init_without_arguments(), sueve::InitStatus::READY);
  EXPECT_EQ(stored_run_config().color, sueve::ColorMode::NEVER);
}

bool in_nested_run = false;

TEST(EnvironmentTarget, Passes) {
  const sueve::detail::CurrentRun* const run = sueve::detail::current_run();
  ASSERT_NE(run, nullptr);
  if (in_nested_run) {
    EXPECT_EQ(run->config.filter, "EnvironmentTarget.*");
    EXPECT_EQ(run->config.color, sueve::ColorMode::AUTO);
  }
}

TEST_F(InitEnvironmentTest, RunAllWithAHostReadsNoVariable) {
  ASSERT_FALSE(in_nested_run);
  const ScopedVariable filter("SUEVE_FILTER", "None.*");
  const ScopedVariable no_color("NO_COLOR", "1");
  sueve_test::FakeHost host;
  host.output().set_supports_color(true);
  in_nested_run = true;
  const int exit_code = sueve::run_all({.filter = "EnvironmentTarget.*"}, host);
  in_nested_run = false;
  EXPECT_EQ(exit_code, 0);
  EXPECT_TRUE(host.text().ends_with("\x1b[32m[  PASSED  ]\x1b[0m 1 test.\n"))
      << host.text();
}

}  // namespace
