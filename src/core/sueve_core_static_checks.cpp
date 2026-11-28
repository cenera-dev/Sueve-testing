#include <cstdint>
#include <type_traits>

#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"

namespace sueve {

static_assert(std::is_same_v<std::underlying_type_t<ColorMode>, std::uint8_t>);
static_assert(
    std::is_same_v<std::underlying_type_t<LocationStyle>, std::uint8_t>);
static_assert(std::is_same_v<std::underlying_type_t<TestStatus>, std::uint8_t>);

static_assert(static_cast<int>(TestStatus::PASSED) == 0);
static_assert(static_cast<int>(TestStatus::FAILED) == 1);
static_assert(static_cast<int>(TestStatus::SKIPPED) == 2);

static_assert(RunConfig{}.filter == "*");
static_assert(RunConfig{}.repeat == 1);
static_assert(!RunConfig{}.shuffle);
static_assert(RunConfig{}.seed == 0);
static_assert(RunConfig{}.color == ColorMode::AUTO);
static_assert(RunConfig{}.location_style == LocationStyle::AUTO);
static_assert(!RunConfig{}.fail_fast);
static_assert(!RunConfig{}.list_tests);

}  // namespace sueve
