#include <cstddef>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>

#include "host/sueve_host_environment.hpp"

namespace sueve::detail {

namespace {

struct FreeDeleter {
  void operator()(char* buffer) const { std::free(buffer); }
};

}  // namespace

std::optional<std::string> environment_value(const char* name) {
  char* buffer = nullptr;
  std::size_t size = 0;
  const errno_t error = _dupenv_s(&buffer, &size, name);
  const std::unique_ptr<char, FreeDeleter> owner(buffer);
  if (error != 0 || owner == nullptr) {
    return std::nullopt;
  }
  return std::string(owner.get());
}

}  // namespace sueve::detail
