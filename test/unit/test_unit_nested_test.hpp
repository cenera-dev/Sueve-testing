#ifndef TEST_UNIT_NESTED_TEST_HPP
#define TEST_UNIT_NESTED_TEST_HPP

#include <array>
#include <cstddef>
#include <string_view>

#include "core/sueve_core_runner.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit_test.hpp"
#include "unit/test_unit_result_recorder.hpp"

namespace sueve_test {

using Action = void (*)();

inline void do_nothing() {}

struct Actions {
  Action constructor = &do_nothing;
  Action set_up = &do_nothing;
  Action body = &do_nothing;
  Action tear_down = &do_nothing;
};

// The destructor of the nested test adds a step too, so add() cannot throw.
class StepLog {
 public:
  void add(char step) noexcept {
    if (_count < _steps.size()) {
      _steps.at(_count) = step;
      ++_count;
    }
  }
  std::string_view text() const { return {_steps.data(), _count}; }

 private:
  std::array<char, 32> _steps{};
  std::size_t _count = 0;
};

struct NestedRun {
  sueve::TestResult result;
  StepLog steps;
};

inline constexpr std::string_view ALL_STEPS = "CSBTD";
inline constexpr std::string_view STEPS_WITHOUT_BODY = "CSTD";
inline constexpr std::string_view STEPS_WITHOUT_SET_UP = "CTD";

// Adds one letter for each step that runs: Construct, Set up, Body, Tear down,
// Destroy.
class NestedTest final : public sueve::Test {
 public:
  NestedTest() {
    _log.add('C');
    _actions.constructor();
  }
  ~NestedTest() override { _log.add('D'); }
  NestedTest(const NestedTest&) = delete;
  NestedTest& operator=(const NestedTest&) = delete;

  static NestedRun run(const Actions& actions, int repeat = 1);

 protected:
  void set_up() override {
    _log.add('S');
    _actions.set_up();
  }
  void tear_down() override {
    _log.add('T');
    _actions.tear_down();
  }

 private:
  void sueve_detail_body() override {
    _log.add('B');
    _actions.body();
  }

  static inline Actions _actions;
  static inline StepLog _log;
};

inline NestedRun NestedTest::run(const Actions& actions, int repeat) {
  static sueve::TestCase test_case;
  test_case.suite = "NestedTest";
  test_case.name = "Steps";
  test_case.run = &sueve::detail::run_test_object<NestedTest>;
  FakeHost host;
  ResultRecorder recorder;
  const std::array<sueve::Reporter*, 1> reporters{&recorder};
  _actions = actions;
  _log = {};
  sueve::detail::run_tests({&test_case, 1}, sueve::RunConfig{.repeat = repeat},
                           host, reporters);
  return {.result = recorder.last_result(), .steps = _log};
}

}  // namespace sueve_test

#endif  // TEST_UNIT_NESTED_TEST_HPP
