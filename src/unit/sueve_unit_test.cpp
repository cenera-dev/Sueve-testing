#include "sueve/sueve_unit_test.hpp"

#include <string_view>

#include "core/sueve_core_context_impl.hpp"
#include "core/sueve_core_exceptions.hpp"
#include "sueve/sueve_core_context.hpp"

namespace sueve {

namespace {

using Step = void (Test::*)();

void run_step(Test& test, Step step, std::string_view step_name) {
  detail::run_guarded([&] { (test.*step)(); }, step_name);
}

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
