#ifndef SUEVE_HOST_ENVIRONMENT_HPP
#define SUEVE_HOST_ENVIRONMENT_HPP

#include <optional>
#include <string>

namespace sueve::detail {

std::optional<std::string> environment_value(const char* name);

}  // namespace sueve::detail

#endif  // SUEVE_HOST_ENVIRONMENT_HPP
