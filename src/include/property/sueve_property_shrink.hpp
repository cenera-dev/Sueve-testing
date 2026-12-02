#ifndef SUEVE_PROPERTY_SHRINK_HPP
#define SUEVE_PROPERTY_SHRINK_HPP

#include <cstddef>

#include "property/sueve_property_case.hpp"
#include "property/sueve_property_choices.hpp"

namespace sueve::detail {

// Runs the cases that the shrinker tries.
class CaseRunner {
 public:
  CaseRunner() = default;
  virtual ~CaseRunner() = default;
  CaseRunner(const CaseRunner&) = delete;
  CaseRunner& operator=(const CaseRunner&) = delete;

  virtual CaseResult run(Choices choices) = 0;
  // False after a skip: then no case may run.
  virtual bool can_run() const = 0;
};

struct ShrinkResult {
  CaseResult smallest;
  std::size_t shrinks = 0;
  std::size_t runs = 0;
};

// Runs cases with simpler choices than those of the failed case, and keeps
// each that fails with simpler recorded choices. Fewer choices are simpler, and
// of equal numbers the first smaller choice is. Each kept case is one shrink.
//
// The steps: delete choices, set a choice to 0, and bisect a choice, first in
// units of 2 and then of 1. When these keep no case, one choice gets 1 or 2
// smaller and the next one gets 2^k or 2^k + 1. This takes an edge value of a
// generator to another kind of value, which can shrink again.
ShrinkResult shrink_case(CaseResult failed, std::size_t max_runs,
                         CaseRunner& runner);

}  // namespace sueve::detail

#endif  // SUEVE_PROPERTY_SHRINK_HPP
