#ifndef SUEVE_PROPERTY_CASE_HPP
#define SUEVE_PROPERTY_CASE_HPP

#include <cstdint>
#include <string>
#include <vector>

#include "property/sueve_property_choices.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_property_property.hpp"

namespace sueve::detail {

enum class CaseStatus : std::uint8_t { PASSED, FAILED, DISCARDED, SKIPPED };

struct CaseResult {
  CaseStatus status = CaseStatus::PASSED;
  std::vector<Failure> failures;
  std::vector<std::string> argument_texts;
  Choices choices;
};

// Runs one case in trials of the active test case: it generates the arguments,
// prints them and calls the body. The result has all that a test case would
// report.
//
// A fatal failure, a skip or a discard in a generator stops the case, and its
// arguments are not printed. Of the failures of the generators, the result
// keeps the first one and the first fatal one. The first one tells how many
// others there are. A failure of the printer is not a failure of the case.
//
// SKIPPED also skips the test case. A FAILED case can do so too, so do not run
// another case when is_skipped() is true.
CaseResult run_property_case(const PropertyFunction& function,
                             ChoiceStream& choices);

}  // namespace sueve::detail

#endif  // SUEVE_PROPERTY_CASE_HPP
