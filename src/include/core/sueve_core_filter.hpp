#ifndef SUEVE_CORE_FILTER_HPP
#define SUEVE_CORE_FILTER_HPP

#include <span>
#include <string>
#include <string_view>

#include "sueve/sueve_core_test_case.hpp"

namespace sueve::detail {

bool is_valid_filter(std::string_view text);

// A filter that selects the test case and no other test case of `tests`,
// where that is possible. It has only letters, digits and "_.?:-".
std::string exact_filter(const TestCase& test, std::span<const TestCase> tests);

class Filter {
 public:
  explicit Filter(std::string_view text);

  bool selects(std::string_view suite, std::string_view name) const;

 private:
  std::string _positive;
  std::string _negative;
};

}  // namespace sueve::detail

#endif  // SUEVE_CORE_FILTER_HPP
