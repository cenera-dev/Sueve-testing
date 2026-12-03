#ifndef TEST_CORE_EMPTY_REGISTRY_HPP
#define TEST_CORE_EMPTY_REGISTRY_HPP

#include <list>
#include <utility>
#include <vector>

#include "core/sueve_core_param_registry.hpp"
#include "core/sueve_core_registry_impl.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve_test {

// A swap keeps the addresses of the test cases that the outer run uses.
class EmptyRegistry {
 public:
  EmptyRegistry() { swap_with_outer(); }
  ~EmptyRegistry() { swap_with_outer(); }
  EmptyRegistry(const EmptyRegistry&) = delete;
  EmptyRegistry& operator=(const EmptyRegistry&) = delete;

 private:
  void swap_with_outer() {
    sueve::detail::test_registry().swap(_outer_blocks);
    std::swap(sueve::detail::param_registry(), _outer_params);
  }

  std::list<std::vector<sueve::TestCase>> _outer_blocks =
      std::list<std::vector<sueve::TestCase>>(1);
  sueve::detail::ParamRegistry _outer_params;
};

}  // namespace sueve_test

#endif  // TEST_CORE_EMPTY_REGISTRY_HPP
