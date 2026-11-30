#ifndef TEST_CORE_EMPTY_REGISTRY_HPP
#define TEST_CORE_EMPTY_REGISTRY_HPP

#include <list>
#include <vector>

#include "core/sueve_core_registry_impl.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve_test {

// A swap keeps the addresses of the test cases that the outer run uses.
class EmptyRegistry {
 public:
  EmptyRegistry() { sueve::detail::test_registry().swap(_outer_blocks); }
  ~EmptyRegistry() { sueve::detail::test_registry().swap(_outer_blocks); }
  EmptyRegistry(const EmptyRegistry&) = delete;
  EmptyRegistry& operator=(const EmptyRegistry&) = delete;

 private:
  std::list<std::vector<sueve::TestCase>> _outer_blocks =
      std::list<std::vector<sueve::TestCase>>(1);
};

}  // namespace sueve_test

#endif  // TEST_CORE_EMPTY_REGISTRY_HPP
