#ifndef SUEVE_PROPERTY_PARAMETERS_HPP
#define SUEVE_PROPERTY_PARAMETERS_HPP

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace sueve::detail {

// The names in the source text of a parameter list with `count` parameters. A
// parameter without a name that can be found is "argument 1", with its
// position. Each of them is when the text does not show `count` parameters, for
// example because it is a macro.
std::vector<std::string> parameter_names(std::string_view parameters,
                                         std::size_t count);

}  // namespace sueve::detail

#endif  // SUEVE_PROPERTY_PARAMETERS_HPP
