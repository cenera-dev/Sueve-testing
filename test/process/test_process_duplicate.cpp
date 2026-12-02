#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace {

bool register_duplicates() noexcept {
  const sueve::TestCase duplicate{.suite = "ProcessTest",
                                  .name = "Duplicate",
                                  .location = {},
                                  .run = [] {},
                                  .suite_hooks = {}};
  return sueve::register_test(duplicate) && sueve::register_test(duplicate);
}

[[maybe_unused]] const bool REGISTERED_DUPLICATES = register_duplicates();

}  // namespace
