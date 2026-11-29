#ifndef SUEVE_CORE_EXCEPTIONS_HPP
#define SUEVE_CORE_EXCEPTIONS_HPP

#include <string_view>

#include "core/sueve_core_config.hpp"

#ifdef SUEVE_HAS_EXCEPTIONS
#include <exception>
#endif

namespace sueve::detail {

#ifdef SUEVE_HAS_EXCEPTIONS

void report_described_exception(const char* description,
                                std::string_view step_name);
void report_unknown_exception(std::string_view step_name);

template <typename Step>
void run_guarded(Step step, std::string_view step_name) {
  try {
    step();
  } catch (const std::exception& error) {
    report_described_exception(error.what(), step_name);
  } catch (...) {
    report_unknown_exception(step_name);
  }
}

#else

template <typename Step>
void run_guarded(Step step, [[maybe_unused]] std::string_view step_name) {
  step();
}

#endif

}  // namespace sueve::detail

#endif  // SUEVE_CORE_EXCEPTIONS_HPP
