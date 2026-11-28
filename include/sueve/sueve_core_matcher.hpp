#ifndef SUEVE_CORE_MATCHER_HPP
#define SUEVE_CORE_MATCHER_HPP

#include <concepts>
#include <ostream>

namespace sueve {

template <typename M, typename T>
concept matcher = requires(const M& m, const T& value, std::ostream& os) {
  { m.matches(value) } -> std::convertible_to<bool>;
  m.describe(os);
};

}  // namespace sueve

#endif  // SUEVE_CORE_MATCHER_HPP
