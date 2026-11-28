#ifndef SUEVE_CORE_RUN_CONFIG_HPP
#define SUEVE_CORE_RUN_CONFIG_HPP

#include <cstdint>
#include <string>

namespace sueve {

enum class ColorMode : std::uint8_t { AUTO, ALWAYS, NEVER };
enum class LocationStyle : std::uint8_t { AUTO, MSVC, GCC };

struct RunConfig {
  std::string filter = "*";
  int repeat = 1;
  bool shuffle = false;
  std::uint64_t seed = 0;
  ColorMode color = ColorMode::AUTO;
  LocationStyle location_style = LocationStyle::AUTO;
  bool fail_fast = false;
  bool list_tests = false;
};

}  // namespace sueve

#endif  // SUEVE_CORE_RUN_CONFIG_HPP
