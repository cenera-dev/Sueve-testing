#include <algorithm>
#include <optional>
#include <string>
#include <string_view>

#include "core/sueve_core_ndebug.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

sueve::TestCase case_of(std::string_view suite, std::string_view name) {
  return {.suite = suite, .name = name, .location = {}, .suite_hooks = {}};
}

std::optional<bool> recorded(std::string_view suite, std::string_view name) {
  return sueve::detail::recorded_ndebug(case_of(suite, name));
}

// Overwrites the text in place, as a module that takes the address of an
// unloaded one does.
void overwrite(std::string& text) { std::ranges::fill(text, '?'); }

TEST(CoreNdebugTest, ARecordKeepsItsOwnSuiteName) {
  std::string suite = "CoreNdebugTestOverwrittenSuite";
  sueve::detail::record_ndebug(case_of(suite, "Name"), false);
  overwrite(suite);
  EXPECT_EQ(recorded("CoreNdebugTestOverwrittenSuite", "Name"), false);
  EXPECT_EQ(recorded(suite, "Name"), std::nullopt);
}

TEST(CoreNdebugTest, ARecordKeepsItsOwnName) {
  std::string name = "CoreNdebugTestOverwrittenName";
  sueve::detail::record_ndebug(case_of("Suite", name), false);
  overwrite(name);
  EXPECT_EQ(recorded("Suite", "CoreNdebugTestOverwrittenName"), false);
  EXPECT_EQ(recorded("Suite", name), std::nullopt);
}

TEST(CoreNdebugTest, ALaterRecordOfEqualNamesReplacesTheEarlierOne) {
  const std::string_view suite = "CoreNdebugTestReplaced";
  sueve::detail::record_ndebug(case_of(suite, "Name"), false);
  sueve::detail::record_ndebug(case_of(suite, "Name"), true);
  EXPECT_EQ(recorded(suite, "Name"), true);
}

}  // namespace
