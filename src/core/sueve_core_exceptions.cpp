#include "core/sueve_core_exceptions.hpp"

#ifdef SUEVE_HAS_EXCEPTIONS

#include <source_location>
#include <string>
#include <string_view>
#include <utility>

#include "sueve/sueve_core_context.hpp"

namespace sueve::detail {

namespace {

void report_exception(std::string message, std::string_view step_name) {
  message += " thrown in ";
  message += step_name;
  message += '.';
  report_failure(std::source_location{}, true, std::move(message));
}

}  // namespace

void report_described_exception(const char* description,
                                std::string_view step_name) {
  std::string message = "C++ exception with description \"";
  if (description != nullptr) {
    message += description;
  }
  message += '"';
  report_exception(std::move(message), step_name);
}

void report_unknown_exception(std::string_view step_name) {
  report_exception("Unknown C++ exception", step_name);
}

}  // namespace sueve::detail

#endif
