#include "sueve/sueve_host_std.hpp"

#include <chrono>
#include <cstdint>
#include <iostream>
#include <string_view>

namespace sueve {

void StdOutputSink::write(std::string_view text) {
  std::cout.write(text.data(), static_cast<std::streamsize>(text.size()));
}

void StdOutputSink::flush() { std::cout.flush(); }

std::int64_t StdTimer::now_ns() const {
  const auto since_epoch = std::chrono::steady_clock::now().time_since_epoch();
  return std::chrono::duration_cast<std::chrono::nanoseconds>(since_epoch)
      .count();
}

}  // namespace sueve
