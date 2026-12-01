#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <ostream>
#include <source_location>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "property/sueve_property_case.hpp"
#include "property/sueve_property_choices.hpp"
#include "property/test_property_case_run.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_property_generate.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::Source;
using sueve::detail::CaseStatus;
using sueve::detail::Choices;
using sueve::detail::discard_trial;
using sueve_test::CaseRun;
using sueve_test::Lines;
using sueve_test::messages_of;
using sueve_test::run_case;

constexpr const char* PASSED_EVENT = "test_end A.1 PASSED";
constexpr const char* SKIPPED_EVENT = "test_end A.1 SKIPPED";

void fail(const char* text) {
  sueve::report_failure(std::source_location{}, false, text);
}

void fail_fatally(const char* text) {
  sueve::report_failure(std::source_location{}, true, text);
}

void skip() { sueve::report_skip(std::source_location{}, "reason"); }

int body_calls = 0;

void count_call(bool /*value*/) { ++body_calls; }

TEST(PropertyCaseTest, ACaseThatReportsNothingPasses) {
  body_calls = 0;
  const CaseRun run = run_case(count_call, {1});
  EXPECT_EQ(run.result.status, CaseStatus::PASSED);
  EXPECT_EQ(messages_of(run.result.failures), Lines{});
  EXPECT_EQ(run.result.argument_texts, Lines{"true"});
  EXPECT_EQ(body_calls, 1);
  EXPECT_EQ(run.events, Lines{PASSED_EVENT});
}

TEST(PropertyCaseTest, TheResultHasTheChoices) {
  const CaseRun run = run_case(+[](bool, bool, bool) {}, {1, 5});
  EXPECT_EQ(run.result.choices, (Choices{1, 1, 0}));
  EXPECT_EQ(run.result.argument_texts, (Lines{"true", "true", "false"}));
}

TEST(PropertyCaseTest, TheFailuresOfTheBodyGoToTheResultWithoutEvents) {
  const CaseRun run = run_case(+[](bool) {
    fail("first");
    fail_fatally("second");
    fail("third");
  });
  EXPECT_EQ(run.result.status, CaseStatus::FAILED);
  EXPECT_EQ(messages_of(run.result.failures),
            (Lines{"nonfatal first", "fatal second", "nonfatal third"}));
  EXPECT_EQ(run.events, Lines{PASSED_EVENT});
}

template <int Number>
struct Numbered {
  int number = 0;
};

int generated_count = 0;

template <int Number>
Numbered<Number> generate(std::type_identity<Numbered<Number>> /*type*/,
                          Source& /*source*/) {
  return {.number = ++generated_count};
}

template <int Number>
void print_to(const Numbered<Number>& value, std::ostream& os) {
  os << value.number;
}

TEST(PropertyCaseTest, TheArgumentsAreGeneratedFromLeftToRight) {
  generated_count = 0;
  const CaseRun run = run_case(+[](Numbered<3>, const Numbered<1>&, Numbered<2>,
                                   const Numbered<1>&, Numbered<0>) {});
  EXPECT_EQ(run.result.argument_texts, (Lines{"1", "2", "3", "4", "5"}));
}

using Many = std::array<std::vector<bool>, 400>;

std::size_t size_of_many = 0;
std::size_t size_of_last = 0;

// Each array has at most 12'800 elements, and a case 10'000.
TEST(PropertyCaseTest, TheArgumentsShareTheElementsOfTheCase) {
  size_of_last = 1;
  run_case(
      +[](const Many& many, const std::vector<bool>& last) {
        for (const std::vector<bool>& values : many) {
          size_of_many += values.size();
        }
        size_of_last = last.size();
      },
      Choices(40'000, 1));
  EXPECT_EQ(std::exchange(size_of_many, 0U), 10'000U);
  EXPECT_EQ(size_of_last, 0U);
}

std::vector<std::size_t> sizes;

TEST(PropertyCaseTest, EachCaseHasItsOwnElements) {
  sizes.clear();
  for (int count = 0; count < 2; ++count) {
    run_case(
        +[](const Many& many) { sizes.push_back(many.front().size()); },
        Choices(40'000, 1));
  }
  EXPECT_EQ(sizes, std::vector<std::size_t>(2, 32));
}

struct Shared {
  std::shared_ptr<int> number;
};

Shared generate(std::type_identity<Shared> /*type*/, Source& /*source*/) {
  return {.number = std::make_shared<int>(7)};
}

void print_to(const Shared& shared, std::ostream& os) { os << *shared.number; }

TEST(PropertyCaseTest, TheTextsAreThoseOfTheGeneratedValues) {
  const CaseRun run =
      run_case(+[](int number, Shared value, const Shared& reference) {
        number = 8;
        *value.number = number;
        value.number.reset();
        *reference.number = number;
        fail("text");
      });
  EXPECT_EQ(run.result.argument_texts, (Lines{"0", "7", "7"}));
}

struct WithoutPrinter {
  std::uint8_t byte = 0;
};

WithoutPrinter generate(std::type_identity<WithoutPrinter> /*type*/,
                        Source& source) {
  return {.byte = source.integer<std::uint8_t>(0, 255)};
}

TEST(PropertyCaseTest, ATypeWithoutAPrinterPrintsItsBytes) {
  const CaseRun run = run_case(+[](WithoutPrinter) {}, {171});
  ASSERT_EQ(run.result.argument_texts.size(), 1U);
  EXPECT_NE(run.result.argument_texts[0].find("AB"), std::string::npos)
      << run.result.argument_texts[0];
}

struct MoveOnly {
  std::unique_ptr<int> number;
};

MoveOnly generate(std::type_identity<MoveOnly> /*type*/, Source& source) {
  return {.number = std::make_unique<int>(source.integer(0, 9))};
}

class Pinned {
 public:
  explicit Pinned(int number) : _number(number) {}
  Pinned(const Pinned&) = delete;
  Pinned& operator=(const Pinned&) = delete;

  int number() const { return _number; }

 private:
  int _number;
};

Pinned generate(std::type_identity<Pinned> /*type*/, Source& source) {
  return Pinned(source.integer(0, 9));
}

std::vector<int> seen;

TEST(PropertyCaseTest, TheBodyGetsTheGeneratedValues) {
  seen.clear();
  run_case(
      +[](MoveOnly value, const MoveOnly& reference, const Pinned& pinned,
          int number) {
        seen = {*value.number, *reference.number, pinned.number(), number};
      },
      {1, 2, 3});
  EXPECT_EQ(seen, (std::vector{1, 2, 3, 0}));
}

struct CountsCopies {
  CountsCopies() = default;
  CountsCopies(const CountsCopies& other) : copies(other.copies + 1) {}
  CountsCopies(CountsCopies&& other) noexcept : copies(other.copies) {}
  CountsCopies& operator=(const CountsCopies&) = delete;
  CountsCopies& operator=(CountsCopies&&) = delete;
  ~CountsCopies() = default;

  int copies = 0;
};

CountsCopies generate(std::type_identity<CountsCopies> /*type*/,
                      Source& /*source*/) {
  return {};
}

TEST(PropertyCaseTest, TheBodyGetsNoCopies) {
  seen.clear();
  run_case(+[](CountsCopies value, const CountsCopies& reference) {
    const CountsCopies moved = std::move(value);
    seen = {moved.copies, reference.copies};
  });
  EXPECT_EQ(seen, (std::vector{0, 0}));
}

using Step = void (*)();

Step generator_step = nullptr;

// Fails, skips or discards in its generator, as often as its test needs it.
struct Wrong {};

Wrong generate(std::type_identity<Wrong> /*type*/, Source& /*source*/) {
  generator_step();
  return {};
}

void count_wrong(Wrong /*value*/) { ++body_calls; }

CaseRun run_wrong(Step step) {
  body_calls = 0;
  generator_step = step;
  return run_case(count_wrong);
}

TEST(PropertyCaseTest, AFatalFailureOfAGeneratorStopsTheCase) {
  const CaseRun run = run_wrong([] { fail_fatally("wrong"); });
  EXPECT_EQ(run.result.status, CaseStatus::FAILED);
  EXPECT_EQ(messages_of(run.result.failures), Lines{"fatal wrong"});
  EXPECT_EQ(body_calls, 0);
}

TEST(PropertyCaseTest, TheArgumentsOfAStoppedGeneratorAreNotPrinted) {
  const CaseRun failed = run_wrong([] { fail_fatally("wrong"); });
  const CaseRun discarded = run_wrong([] { discard_trial(); });
  const CaseRun skipped = run_wrong(skip);
  const CaseRun nonfatal = run_wrong([] { fail("wrong"); });
  EXPECT_EQ(failed.result.argument_texts, Lines{});
  EXPECT_EQ(discarded.result.argument_texts, Lines{});
  EXPECT_EQ(skipped.result.argument_texts, Lines{});
  EXPECT_EQ(nonfatal.result.argument_texts.size(), 1U);
}

TEST(PropertyCaseTest, AnotherFailureOfAGeneratorDoesNotStopTheCase) {
  generator_step = [] { fail("wrong"); };
  const CaseRun run = run_case(+[](Wrong) { fail("body"); });
  EXPECT_EQ(run.result.status, CaseStatus::FAILED);
  EXPECT_EQ(messages_of(run.result.failures),
            (Lines{"nonfatal wrong", "nonfatal body"}));
}

TEST(PropertyCaseTest, TheGeneratorsKeepTheFirstFailureAndTheFirstFatalOne) {
  const CaseRun two = run_wrong([] {
    fail("first");
    fail("second");
  });
  const CaseRun many = run_wrong([] {
    for (int count = 0; count < 5000; ++count) {
      fail("wrong");
    }
    fail_fatally("fatal");
    fail_fatally("last");
  });
  const CaseRun fatal_first = run_wrong([] {
    fail_fatally("first");
    fail_fatally("second");
  });
  EXPECT_EQ(messages_of(two.result.failures),
            Lines{"nonfatal first\nThe generators reported 1 more failure."});
  EXPECT_EQ(
      messages_of(many.result.failures),
      (Lines{"nonfatal wrong\nThe generators reported 5000 more failures.",
             "fatal fatal"}));
  EXPECT_EQ(messages_of(fatal_first.result.failures),
            Lines{"fatal first\nThe generators reported 1 more failure."});
  EXPECT_EQ(body_calls, 0);
}

TEST(PropertyCaseTest, AGeneratorCanSkip) {
  const CaseRun run = run_wrong(skip);
  EXPECT_EQ(run.result.status, CaseStatus::SKIPPED);
  EXPECT_EQ(body_calls, 0);
  EXPECT_EQ(run.events, Lines{SKIPPED_EVENT});
}

TEST(PropertyCaseTest, AGeneratorCanDiscard) {
  const CaseRun run = run_wrong([] { discard_trial(); });
  EXPECT_EQ(run.result.status, CaseStatus::DISCARDED);
  EXPECT_EQ(body_calls, 0);
  EXPECT_EQ(run.events, Lines{PASSED_EVENT});
}

TEST(PropertyCaseTest, AFailureOfAGeneratorWinsOverALaterStop) {
  generator_step = [] { fail("wrong"); };
  const CaseRun skipped = run_case(+[](Wrong) { skip(); });
  const CaseRun discarded = run_case(+[](Wrong) { discard_trial(); });
  EXPECT_EQ(skipped.result.status, CaseStatus::FAILED);
  EXPECT_EQ(discarded.result.status, CaseStatus::FAILED);
}

TEST(PropertyCaseTest, ADiscardInTheBodyDiscardsTheCase) {
  const CaseRun run = run_case(+[](bool) {
    discard_trial();
    fail("after");
  });
  EXPECT_EQ(run.result.status, CaseStatus::DISCARDED);
  EXPECT_EQ(messages_of(run.result.failures), Lines{});
}

TEST(PropertyCaseTest, ASkipInTheBodySkipsTheTestCase) {
  const CaseRun run = run_case(+[](bool) {
    skip();
    fail("after");
  });
  EXPECT_EQ(run.result.status, CaseStatus::SKIPPED);
  EXPECT_EQ(messages_of(run.result.failures), Lines{});
  EXPECT_EQ(run.events, Lines{SKIPPED_EVENT});
}

TEST(PropertyCaseTest, AFailureFromBeforeADiscardOrASkipWins) {
  const CaseRun discarded = run_case(+[](bool) {
    fail("before");
    discard_trial();
  });
  const CaseRun skipped = run_case(+[](bool) {
    fail("before");
    skip();
  });
  EXPECT_EQ(discarded.result.status, CaseStatus::FAILED);
  EXPECT_EQ(messages_of(discarded.result.failures), Lines{"nonfatal before"});
  EXPECT_EQ(skipped.result.status, CaseStatus::FAILED);
  EXPECT_EQ(messages_of(skipped.result.failures), Lines{"nonfatal before"});
}

bool has_fatal = true;

void view_fatal_failures() { has_fatal = sueve::has_fatal_failure(); }

struct WrongPrinter {};

WrongPrinter generate(std::type_identity<WrongPrinter> /*type*/,
                      Source& /*source*/) {
  return {};
}

void print_to(const WrongPrinter& /*value*/, std::ostream& os) {
  os << "text";
  fail_fatally("printer");
}

TEST(PropertyCaseTest, AFailureOfThePrinterIsNotAFailureOfTheCase) {
  has_fatal = true;
  const CaseRun passed = run_case(+[](WrongPrinter) { view_fatal_failures(); });
  const CaseRun failed = run_case(+[](WrongPrinter) { fail("body"); });
  EXPECT_EQ(passed.result.status, CaseStatus::PASSED);
  EXPECT_FALSE(has_fatal);
  EXPECT_EQ(passed.events, Lines{PASSED_EVENT});
  EXPECT_EQ(passed.result.argument_texts, Lines{"(not printed)"});
  EXPECT_EQ(messages_of(failed.result.failures), Lines{"nonfatal body"});
}

TEST(PropertyCaseTest, AFailureOfOnePrinterKeepsTheOtherTexts) {
  const CaseRun run = run_case(+[](bool, WrongPrinter, bool) {});
  EXPECT_EQ(run.result.argument_texts,
            (Lines{"false", "(not printed)", "false"}));
}

TEST(PropertyCaseTest, AFailureAfterADiscardOrASkipIsNotInTheResult) {
  const CaseRun discarded = run_case(+[](bool) {
    fail("before");
    discard_trial();
    fail("after");
  });
  const CaseRun skipped = run_case(+[](bool) {
    fail("before");
    skip();
    fail("after");
  });
  EXPECT_EQ(messages_of(discarded.result.failures), Lines{"nonfatal before"});
  EXPECT_EQ(messages_of(skipped.result.failures), Lines{"nonfatal before"});
}

TEST(PropertyCaseTest, ASkipAfterADiscardDoesNotSkipTheTestCase) {
  const CaseRun run = run_case(+[](bool) {
    discard_trial();
    skip();
  });
  EXPECT_EQ(run.result.status, CaseStatus::DISCARDED);
  EXPECT_EQ(run.events, Lines{PASSED_EVENT});
}

TEST(PropertyCaseTest, AFailureThenADiscardThenASkipIsAFailedCase) {
  const CaseRun run = run_case(+[](bool) {
    fail("before");
    discard_trial();
    skip();
  });
  EXPECT_EQ(run.result.status, CaseStatus::FAILED);
  EXPECT_EQ(messages_of(run.result.failures), Lines{"nonfatal before"});
  EXPECT_EQ(run.events, Lines{PASSED_EVENT});
}

TEST(PropertyCaseTest, ASkipInAGeneratorAfterADiscardDoesNothing) {
  const CaseRun run = run_wrong([] {
    discard_trial();
    skip();
  });
  EXPECT_EQ(run.result.status, CaseStatus::DISCARDED);
  EXPECT_EQ(body_calls, 0);
  EXPECT_EQ(run.events, Lines{PASSED_EVENT});
}

Step printer_step = nullptr;

struct ActsInPrinter {};

ActsInPrinter generate(std::type_identity<ActsInPrinter> /*type*/,
                       Source& /*source*/) {
  return {};
}

void print_to(const ActsInPrinter& /*value*/, std::ostream& os) {
  printer_step();
  os << "text";
}

void expect_passes_with_printer(Step step) {
  body_calls = 0;
  printer_step = step;
  const CaseRun run = run_case(+[](ActsInPrinter) { ++body_calls; });
  EXPECT_EQ(run.result.status, CaseStatus::PASSED);
  EXPECT_EQ(run.result.argument_texts, Lines{"text"});
  EXPECT_EQ(body_calls, 1);
  EXPECT_EQ(run.events, Lines{PASSED_EVENT});
}

TEST(PropertyCaseTest, ADiscardInThePrinterDoesNotDiscardTheCase) {
  expect_passes_with_printer([] { discard_trial(); });
}

Lines nested_events;

TEST(PropertyCaseTest, ANestedRunInThePrinterHasItsOwnResult) {
  expect_passes_with_printer([] {
    nested_events = sueve_test::TestedRun::events_of([] {
      fail("nested");
      skip();
    });
  });
  EXPECT_EQ(nested_events, (Lines{"failure nested", "test_end A.1 FAILED"}));
}

TEST(PropertyCaseTest, ASkipOfANestedRunInThePrinterSkipsTheNestedTest) {
  expect_passes_with_printer(
      [] { nested_events = sueve_test::TestedRun::events_of(skip); });
  EXPECT_EQ(nested_events, Lines{SKIPPED_EVENT});
}

TEST(PropertyCaseTest, ASkipInThePrinterDoesNotSkipTheTestCase) {
  expect_passes_with_printer(skip);
}

TEST(PropertyCaseTest, TheBodySeesItsFatalFailures) {
  has_fatal = false;
  run_case(+[](bool) {
    fail_fatally("body");
    view_fatal_failures();
  });
  EXPECT_TRUE(has_fatal);
}

struct FailingDeleter {
  void operator()(const int* /*number*/) const { fail("destructor"); }
};

struct FailsInDestructor {
  std::unique_ptr<const int, FailingDeleter> number;
};

FailsInDestructor generate(std::type_identity<FailsInDestructor> /*type*/,
                           Source& /*source*/) {
  static constexpr int number = 1;
  return {.number = decltype(FailsInDestructor::number)(&number)};
}

TEST(PropertyCaseTest, AFailureInADestructorIsAFailureOfTheCase) {
  const CaseRun run = run_case(+[](const FailsInDestructor&) {});
  EXPECT_EQ(run.result.status, CaseStatus::FAILED);
  EXPECT_EQ(messages_of(run.result.failures), Lines{"nonfatal destructor"});
  EXPECT_EQ(run.events, Lines{PASSED_EVENT});
}

TEST(PropertyCaseTest, AFailureInADestructorAfterAStopDoesNotCount) {
  generator_step = [] { discard_trial(); };
  const CaseRun in_generator =
      run_case(+[](const FailsInDestructor&, Wrong) {});
  const CaseRun in_body =
      run_case(+[](const FailsInDestructor&) { discard_trial(); });
  EXPECT_EQ(in_generator.result.status, CaseStatus::DISCARDED);
  EXPECT_EQ(in_body.result.status, CaseStatus::DISCARDED);
}

TEST(PropertyCaseTest, AFailureInADestructorAfterAStopIsNotInTheResult) {
  generator_step = [] {
    fail("before");
    discard_trial();
  };
  const CaseRun run = run_case(+[](const FailsInDestructor&, Wrong) {});
  EXPECT_EQ(run.result.status, CaseStatus::FAILED);
  EXPECT_EQ(messages_of(run.result.failures), Lines{"nonfatal before"});
}

}  // namespace
