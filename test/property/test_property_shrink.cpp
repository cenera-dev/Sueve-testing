#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <utility>
#include <vector>

#include "property/sueve_property_case.hpp"
#include "property/sueve_property_choices.hpp"
#include "property/sueve_property_shrink.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::CaseResult;
using sueve::detail::CaseStatus;
using sueve::detail::Choices;
using sueve::detail::ShrinkResult;

using Status = std::function<CaseStatus(const Choices&)>;
using Record = std::function<Choices(const Choices&)>;

Choices same(const Choices& choices) { return choices; }

// Runs no property: the status and the recorded choices come from functions of
// the candidate.
class FakeRunner final : public sueve::detail::CaseRunner {
 public:
  FakeRunner(Status status, Record record)
      : _status(std::move(status)), _record(std::move(record)) {}

  CaseResult run(Choices choices) override {
    CaseResult result{.status = _status(choices),
                      .failures = {},
                      .argument_texts = {},
                      .choices = _record(choices)};
    _tried.push_back(std::move(choices));
    return result;
  }

  bool can_run() const override { return _tried.size() < _runs_before_skip; }

  void skip_after(std::size_t runs) { _runs_before_skip = runs; }
  const std::vector<Choices>& tried() const { return _tried; }

 private:
  Status _status;
  Record _record;
  std::vector<Choices> _tried;
  std::size_t _runs_before_skip = std::numeric_limits<std::size_t>::max();
};

constexpr std::size_t MAX_RUNS = 999;
constexpr std::uint64_t LARGEST = std::numeric_limits<std::uint64_t>::max();
constexpr std::uint64_t BIT_31 = std::uint64_t{1} << 31;
constexpr std::uint64_t BIT_63 = std::uint64_t{1} << 63;

CaseStatus failed_when(bool fails) {
  return fails ? CaseStatus::FAILED : CaseStatus::PASSED;
}

ShrinkResult shrunk(const Choices& failed, FakeRunner& runner,
                    std::size_t max_runs = MAX_RUNS) {
  return sueve::detail::shrink_case({.status = CaseStatus::FAILED,
                                     .failures = {},
                                     .argument_texts = {},
                                     .choices = failed},
                                    max_runs, runner);
}

Choices smallest(const Choices& failed, const Status& status) {
  FakeRunner runner(status, same);
  return shrunk(failed, runner).smallest.choices;
}

bool contains(const Choices& choices, std::uint64_t value) {
  return std::ranges::find(choices, value) != choices.end();
}

TEST(PropertyShrinkTest, DeletesChoices) {
  EXPECT_EQ(smallest({1, 2, 5, 3, 4, 6},
                     [](const Choices& choices) {
                       return failed_when(contains(choices, 5));
                     }),
            Choices{5});
}

TEST(PropertyShrinkTest, DeletesBlocksOfUpToFourChoices) {
  // Deleting fewer than four of a block makes a case that passes.
  const auto whole_blocks = [](const Choices& choices) {
    return failed_when(choices.size() % 4 == 0 && !choices.empty());
  };
  EXPECT_EQ(smallest({9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9, 9}, whole_blocks),
            (Choices{0, 0, 0, 0}));
}

TEST(PropertyShrinkTest, SetsEachChoiceToZeroAfterTheDeletions) {
  FakeRunner runner(
      [](const Choices& choices) { return failed_when(choices.size() == 3); },
      same);
  EXPECT_EQ(shrunk({7, 8, 9}, runner).smallest.choices, (Choices{0, 0, 0}));
  const std::ptrdiff_t deletions = 1 + 2 + 3;
  ASSERT_GE(std::ssize(runner.tried()), deletions + 3);
  EXPECT_EQ(std::vector(runner.tried().begin() + deletions,
                        runner.tried().begin() + deletions + 3),
            (std::vector<Choices>{{0, 8, 9}, {0, 0, 9}, {0, 0, 0}}));
}

TEST(PropertyShrinkTest, BisectsInUnitsOfTwoToKeepTheSign) {
  // Odd choices of a number around 0 are positive.
  FakeRunner runner(
      [](const Choices& choices) {
        return failed_when(choices.size() == 1 && choices[0] % 2 == 1 &&
                           choices[0] >= 2001);
      },
      same);
  EXPECT_EQ(shrunk({999'999}, runner).smallest.choices, Choices{2001});
  // The deletion and the zero come first. The bisection in units of 1 can try
  // an even choice.
  const std::vector<Choices>& tried = runner.tried();
  ASSERT_GT(tried.size(), 2U);
  EXPECT_EQ(tried[1], Choices{0});
  const auto first_even =
      std::find_if(tried.begin() + 2, tried.end(), [](const Choices& choices) {
        return choices.size() == 1 && choices[0] % 2 == 0;
      });
  EXPECT_NE(std::find(tried.begin() + 2, first_even, Choices{2001}),
            first_even);
}

TEST(PropertyShrinkTest, BisectsInUnitsOfOne) {
  EXPECT_EQ(
      smallest({999'999},
               [](const Choices& choices) {
                 return failed_when(choices.size() == 1 && choices[0] >= 2000);
               }),
      Choices{2000});
}

TEST(PropertyShrinkTest, BisectsTheLargestChoice) {
  EXPECT_EQ(smallest({LARGEST, LARGEST},
                     [](const Choices& choices) {
                       return failed_when(choices.size() == 2 &&
                                          choices[1] >= LARGEST - 1);
                     }),
            (Choices{0, LARGEST - 1}));
}

// The edge value of a built-in integer generator: choice 15, then the side.
// Choice 13 gives a number of the complete range, odd choices are positive.
CaseStatus fails_for_large_positive(const Choices& choices) {
  const bool is_edge = choices == Choices{15, 1};
  const bool is_large = choices.size() == 2 && choices[0] == 13 &&
                        choices[1] % 2 == 1 && choices[1] > 2000;
  return failed_when(is_edge || is_large);
}

TEST(PropertyShrinkTest, AtTheEndAPairOfChoicesLeavesAnEdgeValue) {
  EXPECT_EQ(smallest({15, 1}, fails_for_large_positive), (Choices{13, 2001}));
}

TEST(PropertyShrinkTest, ThePairStepCanMakeAChoiceSmallerByOne) {
  EXPECT_EQ(smallest({15, 1},
                     [](const Choices& choices) {
                       return failed_when(choices == Choices{15, 1} ||
                                          choices == Choices{14, BIT_63});
                     }),
            (Choices{14, BIT_63}));
}

TEST(PropertyShrinkTest, ThePairStepReachesTheTopOfA32BitRange) {
  const auto top = [](const Choices& choices) {
    const bool is_edge = choices == Choices{15, 1};
    const bool is_top = choices.size() == 2 && choices[0] == 13 &&
                        choices[1] % 2 == 1 && choices[1] >= BIT_31 &&
                        choices[1] < 2 * BIT_31;
    return failed_when(is_edge || is_top);
  };
  EXPECT_EQ(smallest({15, 1}, top), (Choices{13, BIT_31 + 1}));
}

TEST(PropertyShrinkTest, ThePairStepCanMakeAChoiceZero) {
  for (const std::uint64_t first : {1U, 2U}) {
    const Choices failed{first, 0};
    EXPECT_EQ(smallest(failed,
                       [&failed](const Choices& choices) {
                         return failed_when(choices == failed ||
                                            choices == Choices{0, BIT_63});
                       }),
              (Choices{0, BIT_63}))
        << first;
  }
}

TEST(PropertyShrinkTest, ThePairStepTriesTheLowestPowerOfTwo) {
  EXPECT_EQ(smallest({15, 1},
                     [](const Choices& choices) {
                       return failed_when(choices == Choices{15, 1} ||
                                          choices == Choices{13, 9});
                     }),
            (Choices{13, 9}));
}

TEST(PropertyShrinkTest, ACaseThatPassesOrDiscardsIsNotKept) {
  const auto status = [](const Choices& choices) {
    if (choices.size() != 1 || choices[0] < 100) {
      return CaseStatus::PASSED;
    }
    return choices[0] < 1000 ? CaseStatus::DISCARDED : CaseStatus::FAILED;
  };
  EXPECT_EQ(smallest({5000}, status), Choices{1000});
}

TEST(PropertyShrinkTest, KeepsTheRecordedChoices) {
  // The generator draws two choices, and only four choices fail.
  FakeRunner runner(
      [](const Choices& choices) { return failed_when(choices.size() == 4); },
      [](const Choices& choices) {
        return Choices(
            choices.begin(),
            choices.begin() + std::min<std::ptrdiff_t>(std::ssize(choices), 2));
      });
  EXPECT_EQ(shrunk({3, 4, 5, 6}, runner).smallest.choices, (Choices{0, 4}));
}

TEST(PropertyShrinkTest, RecordedChoicesThatAreNotSimplerAreNotKept) {
  FakeRunner runner(
      [](const Choices& /*choices*/) { return CaseStatus::FAILED; },
      [](const Choices& choices) {
        Choices longer = choices;
        longer.push_back(1);
        return longer;
      });
  const ShrinkResult result = shrunk({1, 1, 1}, runner);
  EXPECT_EQ(result.smallest.choices, Choices{1});
  EXPECT_EQ(result.shrinks, 1U);
}

TEST(PropertyShrinkTest, CountsTheKeptCases) {
  FakeRunner runner(
      [](const Choices& choices) { return failed_when(contains(choices, 5)); },
      same);
  const ShrinkResult result = shrunk({1, 5, 2}, runner);
  EXPECT_EQ(result.smallest.choices, Choices{5});
  EXPECT_EQ(result.shrinks, 2U);
  EXPECT_EQ(result.runs, runner.tried().size());
}

TEST(PropertyShrinkTest, KeepsTheResultOfTheSmallestCase) {
  FakeRunner runner(
      [](const Choices& choices) { return failed_when(!choices.empty()); },
      same);
  const ShrinkResult result = sueve::detail::shrink_case(
      {.status = CaseStatus::FAILED,
       .failures = {sueve::Failure{.file = {}, .message = "first"}},
       .argument_texts = {},
       .choices = {4, 4}},
      MAX_RUNS, runner);
  EXPECT_EQ(result.smallest.choices, Choices{0});
  EXPECT_TRUE(result.smallest.failures.empty());
}

TEST(PropertyShrinkTest, ACaseWithoutChoicesRunsNothing) {
  FakeRunner runner(
      [](const Choices& /*choices*/) { return CaseStatus::FAILED; }, same);
  const ShrinkResult result = shrunk({}, runner);
  EXPECT_EQ(result.runs, 0U);
  EXPECT_EQ(result.shrinks, 0U);
}

const Choices& long_case() {
  static const Choices LONG_CASE(300, LARGEST);
  return LONG_CASE;
}

// Each recorded case is the long case, so no case is simpler.
FakeRunner never_simpler() {
  return {[](const Choices& /*choices*/) { return CaseStatus::FAILED; },
          [](const Choices& /*choices*/) { return long_case(); }};
}

TEST(PropertyShrinkTest, RunsAtMostTheGivenNumberOfCases) {
  for (const std::size_t max_runs :
       {std::size_t{0}, std::size_t{1}, MAX_RUNS}) {
    FakeRunner runner = never_simpler();
    const ShrinkResult result = shrunk(long_case(), runner, max_runs);
    EXPECT_EQ(result.runs, max_runs);
    EXPECT_EQ(runner.tried().size(), max_runs);
    EXPECT_EQ(result.shrinks, 0U);
  }
}

TEST(PropertyShrinkTest, RunsNoCaseAfterASkip) {
  FakeRunner runner = never_simpler();
  runner.skip_after(4);
  EXPECT_EQ(shrunk(long_case(), runner).runs, 4U);
}

TEST(PropertyShrinkTest, ACaseThatFailsBeforeItsSkipIsKept) {
  FakeRunner runner(
      [](const Choices& /*choices*/) { return CaseStatus::FAILED; }, same);
  runner.skip_after(1);
  const ShrinkResult result = shrunk({9, 2}, runner);
  EXPECT_EQ(result.runs, 1U);
  EXPECT_EQ(result.smallest.choices, Choices{});
}

TEST(PropertyShrinkTest, TheSameChoicesGiveTheSameCandidates) {
  FakeRunner first(fails_for_large_positive, same);
  FakeRunner second(fails_for_large_positive, same);
  shrunk({15, 1}, first);
  shrunk({15, 1}, second);
  EXPECT_EQ(first.tried(), second.tried());
}

}  // namespace
