#include <cstdlib>
#include <optional>
#include <string>

#include "host/sueve_host_environment.hpp"

namespace sueve::detail {

std::optional<std::string> environment_value(const char* name) {
  const char* value = std::getenv(name);
  if (value == nullptr) {
    return std::nullopt;
  }
  return std::string(value);
}

}  // namespace sueve::detail
