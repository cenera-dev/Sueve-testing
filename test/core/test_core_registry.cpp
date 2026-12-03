#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_registry_impl.hpp"
#include "core/test_core_empty_registry.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::TestCase;
using sueve_test::EmptyRegistry;

constexpr std::size_t CASE_COUNT = 300;
constexpr std::string_view NUMBERED_SUITE = "Numbered";

void do_nothing() {}

int set_up_count = 0;

// A different body: the linker can fold identical functions.
void count_set_up() { ++set_up_count; }

void fail() { ADD_FAILURE() << "planted"; }

constexpr std::array<char, CASE_COUNT> NAME_STORAGE = [] {
  std::array<char, CASE_COUNT> text{};
  text.fill('n');
  return text;
}();

std::string_view numbered_name(std::size_t number) {
  const std::size_t length = number + 1;
  return {NAME_STORAGE.data(), length};
}

TestCase test_case_named(std::string_view name, sueve::RunFn run) {
  return {.suite = NUMBERED_SUITE,
          .name = name,
          .location = {},
          .run = run,
          .suite_hooks = {}};
}

void register_numbered_tests(std::size_t first, std::size_t last) {
  for (std::size_t number = first; number < last; ++number) {
    sueve::register_test(test_case_named(numbered_name(number), do_nothing));
  }
}

bool is_numbered_in_order(std::span<const TestCase> test_cases) {
  for (std::size_t number = 0; number < test_cases.size(); ++number) {
    const TestCase& test_case = test_cases[number];
    if (test_case.suite != NUMBERED_SUITE || test_case.run != do_nothing ||
        test_case.name != numbered_name(number)) {
      return false;
    }
  }
  return true;
}

// Reads no test case, so it is also safe for a span that is not valid.
bool registry_holds(std::span<const TestCase> test_cases) {
  return std::ranges::any_of(sueve::detail::test_registry(),
                             [&](const std::vector<TestCase>& block) {
                               return block.data() == test_cases.data() &&
                                      block.size() >= test_cases.size();
                             });
}

class FailedTests final : public sueve::Reporter {
 public:
  void on_run_end(const sueve::RunSummary& summary) override {
    _test_cases = summary.failed;
  }
  const std::vector<const TestCase*>& test_cases() const { return _test_cases; }

 private:
  std::vector<const TestCase*> _test_cases;
};

class SeedOfRun final : public sueve::Reporter {
 public:
  void on_run_start(const sueve::RunInfo& info) override { _value = info.seed; }
  std::uint64_t value() const { return _value; }

 private:
  std::uint64_t _value = 0;
};

int run_registry(sueve::Reporter& reporter, int repeat = 1) {
  sueve_test::FakeHost host;
  const std::array<sueve::Reporter*, 1> reporters{&reporter};
  return sueve::run_all(sueve::RunConfig{.repeat = repeat}, host, reporters);
}

const TestCase* failed_test_of_a_run() {
  FailedTests failed;
  run_registry(failed);
  return failed.test_cases().size() == 1 ? failed.test_cases().front()
                                         : nullptr;
}

TEST(RegistryTest, RegisterTestReturnsTrueAndStoresEachMember) {
  const EmptyRegistry registry;
  const int fixture = 0;
  const std::source_location location = std::source_location::current();
  ASSERT_TRUE(sueve::register_test(
      {.kind = sueve::Kind::BENCH,
       .suite = "Suite",
       .name = "Name",
       .location = location,
       .run = do_nothing,
       .suite_hooks = {.set_up = count_set_up, .tear_down = fail},
       .fixture_id = &fixture}));
  ASSERT_EQ(sueve::registered_tests().size(), 1U);
  const TestCase& stored = sueve::registered_tests().front();
  EXPECT_EQ(stored.kind, sueve::Kind::BENCH);
  EXPECT_EQ(stored.suite, "Suite");
  EXPECT_EQ(stored.name, "Name");
  EXPECT_EQ(stored.location.line(), location.line());
  EXPECT_EQ(stored.location.column(), location.column());
  EXPECT_STREQ(stored.location.file_name(), location.file_name());
  EXPECT_TRUE(stored.run == do_nothing);
  EXPECT_TRUE(stored.suite_hooks.set_up == count_set_up);
  EXPECT_TRUE(stored.suite_hooks.tear_down == fail);
  EXPECT_EQ(stored.fixture_id, &fixture);
}

TEST(RegistryTest, RegisterTestStoresTheInstance) {
  const EmptyRegistry registry;
  const int instance = 0;
  ASSERT_TRUE(sueve::register_test({.suite = "Suite",
                                    .name = "Name",
                                    .location = {},
                                    .suite_hooks = {},
                                    .instance = &instance}));
  ASSERT_EQ(sueve::registered_tests().size(), 1U);
  EXPECT_EQ(sueve::registered_tests().front().instance, &instance);
}

TEST(RegistryTest, GivesOneSpanInRegistrationOrder) {
  const EmptyRegistry registry;
  register_numbered_tests(0, CASE_COUNT);
  ASSERT_EQ(sueve::registered_tests().size(), CASE_COUNT);
  EXPECT_TRUE(is_numbered_in_order(sueve::registered_tests()));
}

TEST(RegistryTest, RegistrationsDoNotMoveOrChangeEarlierSpans) {
  const EmptyRegistry registry;
  std::vector<std::span<const TestCase>> spans;
  for (std::size_t number = 0; number < CASE_COUNT; ++number) {
    register_numbered_tests(number, number + 1);
    spans.push_back(sueve::registered_tests());
    ASSERT_EQ(spans.back().size(), spans.size());
  }
  ASSERT_TRUE(std::ranges::all_of(spans, registry_holds));
  EXPECT_TRUE(std::ranges::all_of(spans, is_numbered_in_order));
  EXPECT_GT(sueve::detail::test_registry().size(), 2U);
}

TEST(RegistryTest, TestCasePointersOfARunStayValidAfterRegistrations) {
  const EmptyRegistry registry;
  sueve::register_test(test_case_named("Fails", fail));
  const TestCase* const failed = failed_test_of_a_run();
  ASSERT_EQ(failed, sueve::registered_tests().data());
  register_numbered_tests(0, CASE_COUNT);
  EXPECT_GT(sueve::detail::test_registry().size(), 2U);
  ASSERT_TRUE(registry_holds({failed, 1}));
  EXPECT_EQ(failed->name, "Fails");
  EXPECT_TRUE(failed->run == fail);
}

TEST(RegistryTest, EachRunUsesTheCurrentAddresses) {
  const EmptyRegistry registry;
  sueve::register_test(test_case_named("Fails", fail));
  const TestCase* const before = failed_test_of_a_run();
  EXPECT_EQ(before, sueve::registered_tests().data());
  register_numbered_tests(0, CASE_COUNT);
  EXPECT_GT(sueve::detail::test_registry().size(), 2U);
  const TestCase* const after = failed_test_of_a_run();
  EXPECT_EQ(after, sueve::registered_tests().data());
  EXPECT_NE(after, before);
}

void register_more_tests() {
  if (sueve::registered_tests().size() == 1) {
    register_numbered_tests(0, CASE_COUNT);
  }
}

TEST(RegistryRunTest, RegistrationDuringARunHasNoEffectOnThatRun) {
  const EmptyRegistry registry;
  sueve::register_test(test_case_named("Registers", register_more_tests));
  sueve_test::EventRecorder recorder;
  EXPECT_EQ(run_registry(recorder, 2), 0);
  EXPECT_EQ(
      recorder.events(),
      (std::vector<std::string>{
          "run_start 1", "iteration_start 1", "suite_start Numbered",
          "test_start Numbered.Registers", "test_end Numbered.Registers PASSED",
          "suite_end Numbered", "iteration_end 1", "iteration_start 2",
          "suite_start Numbered", "test_start Numbered.Registers",
          "test_end Numbered.Registers PASSED", "suite_end Numbered",
          "iteration_end 2", "run_end 0"}));
  EXPECT_EQ(sueve::registered_tests().size(), CASE_COUNT + 1);
}

TEST(RegistryRunTest, TheNextRunHasTheRegistrationsOfTheLastRun) {
  const EmptyRegistry registry;
  sueve::register_test(test_case_named("Registers", register_more_tests));
  sueve_test::EventRecorder first;
  run_registry(first);
  sueve_test::EventRecorder second;
  EXPECT_EQ(run_registry(second), 0);
  ASSERT_FALSE(second.events().empty());
  EXPECT_EQ(second.events().front(),
            "run_start " + std::to_string(CASE_COUNT + 1));
}

std::string console_text(const sueve::RunConfig& config) {
  sueve_test::FakeHost host;
  sueve::run_all(config, host);
  return host.text();
}

void register_property_and_unit_test() {
  TestCase property = test_case_named("Property", do_nothing);
  property.kind = sueve::Kind::PROPERTY;
  sueve::register_test(property);
  sueve::register_test(test_case_named("Unit", do_nothing));
}

TEST(RegistryRunTest, RunAllPrintsTheSeedOfASelectedProperty) {
  const EmptyRegistry registry;
  register_property_and_unit_test();
  EXPECT_TRUE(console_text({.seed = 7}).starts_with("Note: seed = 7\n["));
  EXPECT_TRUE(console_text({.shuffle = true, .seed = 7})
                  .starts_with("Note: shuffle seed = 7\n["));
}

TEST(RegistryRunTest, RunAllPrintsTheSeedThatItChose) {
  const EmptyRegistry registry;
  register_property_and_unit_test();
  SeedOfRun seed;
  sueve_test::FakeHost host;
  const std::array<sueve::Reporter*, 1> reporters{&seed};
  sueve::run_all({}, host, reporters);
  EXPECT_NE(seed.value(), 0U);
  EXPECT_TRUE(host.text().starts_with(
      "Note: seed = " + std::to_string(seed.value()) + "\n["));
}

TEST(RegistryRunTest, RunAllPrintsNoSeedWithoutASelectedProperty) {
  const EmptyRegistry registry;
  register_property_and_unit_test();
  EXPECT_TRUE(console_text({.filter = "*.Unit", .seed = 7})
                  .starts_with("Note: filter = *.Unit\n["));
}

enum class HostCall : std::uint8_t { OUTPUT, SUPPORTS_COLOR, LOCATION_STYLE };

void register_in_call(HostCall call, HostCall registering_call) {
  if (call == registering_call && sueve::registered_tests().empty()) {
    register_property_and_unit_test();
  }
}

class RegisteringSink final : public sueve::OutputSink {
 public:
  explicit RegisteringSink(HostCall registering_call)
      : _registering_call(registering_call) {}
  void write(std::string_view text) override { _text += text; }
  bool supports_color() const override {
    register_in_call(HostCall::SUPPORTS_COLOR, _registering_call);
    return false;
  }
  const std::string& text() const { return _text; }

 private:
  HostCall _registering_call;
  std::string _text;
};

class RegisteringHost final : public sueve::Host {
 public:
  explicit RegisteringHost(HostCall registering_call)
      : _registering_call(registering_call), _sink(registering_call) {}
  sueve::OutputSink& output() override {
    register_in_call(HostCall::OUTPUT, _registering_call);
    return _sink;
  }
  sueve_test::FakeTimer& timer() override { return _timer; }
  sueve::LocationStyle default_location_style() const override {
    register_in_call(HostCall::LOCATION_STYLE, _registering_call);
    return sueve::LocationStyle::GCC;
  }
  const std::string& text() const { return _sink.text(); }

 private:
  HostCall _registering_call;
  RegisteringSink _sink;
  sueve_test::FakeTimer _timer;
};

void expect_run_sees_the_property_of(HostCall registering_call) {
  const EmptyRegistry registry;
  RegisteringHost host(registering_call);
  EXPECT_EQ(sueve::run_all({.seed = 7}, host), 0);
  EXPECT_TRUE(host.text().starts_with("Note: seed = 7\n[")) << host.text();
}

TEST(RegistryRunTest, RunAllSeesTheTestsThatOutputRegisters) {
  expect_run_sees_the_property_of(HostCall::OUTPUT);
}

TEST(RegistryRunTest, RunAllSeesTheTestsThatSupportsColorRegisters) {
  expect_run_sees_the_property_of(HostCall::SUPPORTS_COLOR);
}

TEST(RegistryRunTest, RunAllSeesTheTestsThatTheLocationStyleRegisters) {
  expect_run_sees_the_property_of(HostCall::LOCATION_STYLE);
}

TEST(RegistryRunTest, AListWithAPropertyPrintsNoSeed) {
  const EmptyRegistry registry;
  register_property_and_unit_test();
  EXPECT_EQ(console_text({.list_tests = true}),
            "Numbered.Property\nNumbered.Unit\n");
}

TEST(RegistryRunTest, RunAllReturnsTheExitCodeForNoTests) {
  const EmptyRegistry registry;
  sueve_test::EventRecorder recorder;
  EXPECT_EQ(run_registry(recorder), 3);
}

TEST(RegistryRunTest, RunAllReturnsTheExitCodeForARegistrationError) {
  const EmptyRegistry registry;
  sueve::register_test(test_case_named("Twice", do_nothing));
  sueve::register_test(test_case_named("Twice", do_nothing));
  sueve_test::EventRecorder recorder;
  EXPECT_EQ(run_registry(recorder), 2);
  ASSERT_EQ(recorder.events().size(), 1U);
  EXPECT_TRUE(recorder.events().front().starts_with("error "));
  EXPECT_NE(recorder.events().front().find("'Numbered.Twice'"),
            std::string::npos);
}

}  // namespace
