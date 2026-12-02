#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <random>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_run_minimums.hpp"
#include "property/sueve_property_case.hpp"
#include "property/sueve_property_choices.hpp"
#include "property/sueve_property_message.hpp"
#include "property/sueve_property_parameters.hpp"
#include "property/sueve_property_seed.hpp"
#include "property/sueve_property_shrink.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_property_property.hpp"

namespace sueve::detail {

namespace {

constexpr std::uint64_t MAX_DISCARDS_PER_CASE = 10;
constexpr const char* GAVE_UP_MESSAGE =
    "The property gave up: too many discarded cases.";
constexpr const char* NO_TEST_CASE_MESSAGE =
    "A property can run only in a test case, and not in another property.";
constexpr const char* NOT_DETERMINISTIC_MESSAGE =
    "The property is not deterministic.";
// The last of these runs is the second run of the smallest case.
constexpr std::size_t MAX_SHRINK_RUNS = 1000;

class ReplayRunner final : public CaseRunner {
 public:
  explicit ReplayRunner(const PropertyFunction& function)
      : _function(function) {}

  CaseResult run(Choices choices) override {
    ChoiceStream stream(std::move(choices));
    return run_property_case(_function, stream);
  }

  bool can_run() const override { return !is_skipped(); }

 private:
  const PropertyFunction& _function;
};

struct CaseSettings {
  int property_cases = RunConfig{}.property_cases;
  std::uint64_t seed = repeat_seed(0, 0);
};

CaseSettings settings_of_current_run() {
  const CurrentRun* const run = current_run();
  if (run == nullptr) {
    return {};
  }
  return {.property_cases =
              std::max(run->config.property_cases, MIN_PROPERTY_CASES),
          .seed = repeat_seed(run->seed, run->repeat_index)};
}

class PropertyRun {
 public:
  PropertyRun(const PropertyFunction& function, const TestCase& property,
              const CaseSettings& settings)
      : _function(function), _property(property), _settings(settings) {
    _result.seed = settings.seed;
  }

  void run(std::string_view parameters) {
    CaseResult last = run_cases();
    if (last.status == CaseStatus::FAILED) {
      report_falsified(smallest_case(std::move(last)), parameters);
      return;
    }
    attach_property_result(_result);
    if (has_given_up()) {
      report_failure(_property.location, true, GAVE_UP_MESSAGE);
    }
  }

 private:
  // The last case that ran. Only the last one can fail or skip.
  CaseResult run_cases() {
    std::mt19937_64 engine(case_stream_seed(_property, _settings.seed));
    CaseResult last;
    while (!is_complete() && !has_given_up() && !stops(last.status)) {
      ChoiceStream choices(engine);
      last = run_property_case(_function, choices);
      count(last.status);
    }
    return last;
  }

  std::uint64_t necessary_cases() const {
    return static_cast<std::uint64_t>(_settings.property_cases);
  }

  bool is_complete() const { return _result.cases >= necessary_cases(); }

  bool has_given_up() const {
    return _result.discarded > MAX_DISCARDS_PER_CASE * necessary_cases();
  }

  static bool stops(CaseStatus status) {
    return status == CaseStatus::FAILED || status == CaseStatus::SKIPPED;
  }

  void count(CaseStatus status) {
    if (status == CaseStatus::DISCARDED) {
      ++_result.discarded;
    } else if (status != CaseStatus::SKIPPED) {
      ++_result.cases;
      record_check(CheckKind::TESTED);
    }
  }

  // The failures that are reported are those of the last failed run. When the
  // second run of the smallest case passes, they are those of its first run.
  // A skip ends the runs.
  CaseResult smallest_case(CaseResult failed) {
    ReplayRunner runner(_function);
    ShrinkResult shrunk =
        shrink_case(std::move(failed), MAX_SHRINK_RUNS - 1, runner);
    _result.shrinks = shrunk.shrinks;
    if (!runner.can_run()) {
      return std::move(shrunk.smallest);
    }
    CaseResult again = runner.run(shrunk.smallest.choices);
    if (again.status == CaseStatus::FAILED) {
      return again;
    }
    if (again.status != CaseStatus::SKIPPED) {
      shrunk.smallest.failures.front().message.append("\n").append(
          NOT_DETERMINISTIC_MESSAGE);
    }
    return std::move(shrunk.smallest);
  }

  void report_falsified(CaseResult failed, std::string_view parameters) {
    std::vector<std::string> names =
        parameter_names(parameters, failed.argument_texts.size());
    for (std::size_t index = 0; index < names.size(); ++index) {
      _result.counterexample.push_back(
          {.name = std::move(names[index]),
           .text = std::move(failed.argument_texts[index])});
    }
    failed.failures.front().message +=
        '\n' + falsified_message(_property, registered_tests(), _result,
                                 _settings.property_cases);
    attach_property_result(_result);
    record_failures(failed.failures);
  }

  const PropertyFunction& _function;
  const TestCase& _property;
  CaseSettings _settings;
  PropertyResult _result;
};

bool can_run_trials() {
  const TrialScope trial;
  return trial.is_active();
}

}  // namespace

void run_property_cases(const PropertyFunction& function,
                        const TestCase& property, std::string_view parameters) {
  if (!can_run_trials()) {
    report_failure(property.location, true, NO_TEST_CASE_MESSAGE);
    return;
  }
  PropertyRun(function, property, settings_of_current_run()).run(parameters);
}

}  // namespace sueve::detail
