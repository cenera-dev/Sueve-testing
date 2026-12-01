#include "property/sueve_property_case.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <memory>
#include <source_location>
#include <string>
#include <utility>
#include <vector>

#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_exceptions.hpp"
#include "property/sueve_property_choices.hpp"
#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_property_generate.hpp"
#include "sueve/sueve_property_property.hpp"

namespace sueve::detail {

namespace {

std::string more_failures_text(std::size_t count) {
  return count == 1 ? "\nThe generators reported 1 more failure."
                    : "\nThe generators reported " + std::to_string(count) +
                          " more failures.";
}

// One wrong generator can fail for each element of a container. The first fatal
// failure is the reason that the body is not called.
std::vector<Failure> first_failures(std::vector<Failure> failures) {
  std::vector<Failure> kept;
  for (Failure& failure : failures) {
    const bool has_fatal = std::ranges::any_of(kept, &Failure::fatal);
    if (kept.empty() || (failure.fatal && !has_fatal)) {
      kept.push_back(std::move(failure));
    }
  }
  if (failures.size() > kept.size()) {
    kept.front().message += more_failures_text(failures.size() - kept.size());
  }
  return kept;
}

class CaseRun {
 public:
  CaseRun(const PropertyFunction& function, ChoiceStream& choices)
      : _function(function), _choices(choices) {}

  CaseResult run() {
    generate_arguments();
    print_arguments();
    call_body();
    _result.status = status();
    if (_result.status != CaseStatus::FAILED) {
      _result.failures.clear();
    }
    _result.choices = _choices.recorded();
    return std::move(_result);
  }

 private:
  // A failure after a skip or a discard does not count, so the next step of a
  // stopped case is discarded from its start.
  template <typename Step>
  std::vector<Failure> failures_of(Step step) {
    TrialScope trial;
    if (is_stopped()) {
      discard_trial();
    }
    step();
    _failed = _failed || trial.has_failed();
    _discarded = _discarded || trial.is_discarded();
    return trial.end();
  }

  bool is_stopped() const { return _discarded || is_skipped(); }

  void generate_arguments() {
    _result.failures = first_failures(failures_of([this] {
      run_guarded(
          [this] {
            Source source(_choices);
            _arguments = _function.generate(source);
          },
          "generate()");
    }));
    _generated = !std::ranges::any_of(_result.failures, &Failure::fatal);
  }

  bool may_use_arguments() const { return _generated && !is_stopped(); }

  // The value of a generator that stopped the case can be incomplete.
  void print_arguments() {
    if (!may_use_arguments()) {
      return;
    }
    for (std::size_t index = 0; index < _arguments->argument_count(); ++index) {
      _result.argument_texts.push_back(argument_text(index));
    }
  }

  // The discard keeps a skip or a failure of the printer away from the case.
  std::string argument_text(std::size_t index) const {
    const TrialScope dropped;
    discard_trial();
    std::string text;
    run_guarded([&] { text = _arguments->printed_argument(index); },
                "print_to()");
    return has_failure() ? "(not printed)" : text;
  }

  // The arguments end in the trial, because a destructor can fail too.
  void call_body() {
    std::vector<Failure> failures = failures_of([this] {
      if (may_use_arguments()) {
        run_guarded([this] { _arguments->call_body(); }, "body()");
      }
      _arguments.reset();
    });
    std::ranges::move(failures, std::back_inserter(_result.failures));
  }

  CaseStatus status() const {
    if (_failed) {
      return CaseStatus::FAILED;
    }
    if (is_skipped()) {
      return CaseStatus::SKIPPED;
    }
    return _discarded ? CaseStatus::DISCARDED : CaseStatus::PASSED;
  }

  const PropertyFunction& _function;
  ChoiceStream& _choices;
  std::unique_ptr<PropertyCase> _arguments;
  CaseResult _result;
  bool _generated = false;
  bool _failed = false;
  bool _discarded = false;
};

}  // namespace

CaseResult run_property_case(const PropertyFunction& function,
                             ChoiceStream& choices) {
  return CaseRun(function, choices).run();
}

void discard_case(const std::source_location& location) {
  if (!discard_trial()) {
    report_failure(location, true, "ASSUME() was called outside a property.");
  }
}

}  // namespace sueve::detail
