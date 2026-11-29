#include "sueve/sueve_unit_test.hpp"

#include <source_location>
#include <string>
#include <string_view>
#include <utility>

#include "core/sueve_core_config.hpp"
#include "core/sueve_core_context_impl.hpp"
#include "sueve/sueve_core_context.hpp"

#ifdef SUEVE_HAS_EXCEPTIONS
#include <exception>
#endif

namespace sueve {

namespace {

using Step = void (Test::*)();

#ifdef SUEVE_HAS_EXCEPTIONS

void report_exception(std::string message) {
  report_failure(std::source_location{}, true, std::move(message));
}

std::string described_exception_message(const char* description,
                                        std::string_view step_name) {
  std::string message = "C++ exception with description \"";
  if (description != nullptr) {
    message += description;
  }
  message += "\" thrown in ";
  message += step_name;
  message += '.';
  return message;
}

std::string unknown_exception_message(std::string_view step_name) {
  std::string message = "Unknown C++ exception thrown in ";
  message += step_name;
  message += '.';
  return message;
}

void run_step(Test& test, Step step, std::string_view step_name) {
  try {
    (test.*step)();
  } catch (const std::exception& error) {
    report_exception(described_exception_message(error.what(), step_name));
  } catch (...) {
    report_exception(unknown_exception_message(step_name));
  }
}

#else

void run_step(Test& test, Step step,
              [[maybe_unused]] std::string_view step_name) {
  (test.*step)();
}

#endif

bool next_step_may_run() {
  return !has_fatal_failure() && !detail::is_skipped();
}

}  // namespace

namespace detail {

void run_test(Test& test) {
  if (next_step_may_run()) {
    run_step(test, &Test::set_up, "set_up()");
  }
  if (next_step_may_run()) {
    run_step(test, &Test::sueve_detail_body, "body()");
  }
  run_step(test, &Test::tear_down, "tear_down()");
}

}  // namespace detail

}  // namespace sueve
