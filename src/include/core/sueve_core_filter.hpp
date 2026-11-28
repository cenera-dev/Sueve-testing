#ifndef SUEVE_CORE_FILTER_HPP
#define SUEVE_CORE_FILTER_HPP

#include <string>
#include <string_view>

namespace sueve::detail {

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
