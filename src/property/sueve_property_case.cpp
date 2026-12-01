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

// One wrong generator can fail for each element of a container.
void keep_first_failure(std::vector<Failure>& failures) {
  if (failures.size() < 2) {
    return;
  }
  const std::size_t others = failures.size() - 1;
  failures.resize(1);
  failures.front().message +=
      others == 1 ? "\nThe generators reported 1 more failure."
                  : "\nThe generators reported " + std::to_string(others) +
                        " more failures.";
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
    _result.failures = failures_of([this] {
      run_guarded(
          [this] {
            Source source(_choices);
            _arguments = _function.generate(source);
          },
          "generate()");
    });
    _generated = !std::ranges::any_of(_result.failures, &Failure::fatal);
    keep_first_failure(_result.failures);
  }

  void print_arguments() {
    if (_arguments == nullptr) {
      return;
    }
    const TrialScope dropped;
    discard_trial();
    run_guarded([this] { _arguments->print_arguments(_result.argument_texts); },
                "print_to()");
  }

  // The arguments end in the trial, because a destructor can fail too.
  void call_body() {
    std::vector<Failure> failures = failures_of([this] {
      if (_generated && !is_stopped()) {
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
