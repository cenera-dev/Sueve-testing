#include <array>
#include <source_location>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_test_list.hpp"
#include "core/test_core_empty_registry.hpp"
#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::ListFormat;
using sueve::TestCase;

void do_nothing() {}

TestCase test_case(std::string_view suite, std::string_view name) {
  return {.suite = suite,
          .name = name,
          .location = {},
          .run = do_nothing,
          .suite_hooks = {}};
}

std::string list_text(std::span<const TestCase> tests, ListFormat format) {
  std::vector<const TestCase*> listed;
  for (const TestCase& test : tests) {
    listed.push_back(&test);
  }
  sueve_test::FakeSink sink;
  sueve::detail::write_test_list(listed, tests, format, sink);
  EXPECT_EQ(sink.flushed_text(), sink.text());
  return sink.text();
}

std::string machine_line(std::string_view suite, std::string_view name) {
  const std::array tests{test_case(suite, name)};
  const std::string text = list_text(tests, ListFormat::MACHINE);
  constexpr std::string_view header = "sueve-list 1\n";
  EXPECT_TRUE(text.starts_with(header)) << text;
  return text.substr(header.size());
}

TEST(TestListTest, TheTextFormHasOneFullNameOnEachLine) {
  const std::array tests{test_case("Door", "Opens"),
                         test_case("Window", "With space")};
  EXPECT_EQ(list_text(tests, ListFormat::TEXT),
            "Door.Opens\nWindow.With space\n");
}

TEST(TestListTest, TheMachineFormHasAHeaderAndFiveFieldsOnEachLine) {
  const std::array tests{test_case("Door", "Opens"),
                         test_case("Window", "Closes")};
  EXPECT_EQ(list_text(tests, ListFormat::MACHINE),
            "sueve-list 1\n"
            "Door Opens Door.Opens  0\n"
            "Window Closes Window.Closes  0\n");
}

TEST(TestListTest, TheMachineFormEscapesEachByteOutsideTheKeptSet) {
  EXPECT_EQ(machine_line("S", "a b;c[d]e\\f\"g#h$i%j\nk\tl"),
            "S a%20b%3Bc%5Bd%5De%5Cf%22g%23h%24i%25j%0Ak%09l "
            "S.a?b?c?d?e?f?g?h?i?j?k?l  0\n");
  EXPECT_EQ(machine_line("S", "\xC3\xA9"), "S %C3%A9 S.??  0\n");
  EXPECT_EQ(machine_line("S", "+=,@~"), "S %2B%3D%2C%40%7E S.?????  0\n");
}

TEST(TestListTest, TheMachineFormKeepsLettersDigitsAndSomePunctuation) {
  EXPECT_EQ(machine_line("Az09", "x_.-/:?*"),
            "Az09 x_.-/:?* Az09.x_??????  0\n");
}

TEST(TestListTest, TheMachineFilterRemovesOtherSelectedTestCases) {
  const std::array tests{test_case("S", "Star*"), test_case("S", "StarX")};
  EXPECT_EQ(list_text(tests, ListFormat::MACHINE),
            "sueve-list 1\n"
            "S Star* S.Star?-S.StarX  0\n"
            "S StarX S.StarX  0\n");
}

TEST(TestListTest, TheMachineFormHasTheFileAndTheLine) {
  const std::source_location location = std::source_location::current();
  const std::array tests{TestCase{.suite = "S",
                                  .name = "N",
                                  .location = location,
                                  .run = do_nothing,
                                  .suite_hooks = {}}};
  const std::string text = list_text(tests, ListFormat::MACHINE);
  const std::string end = " " + std::to_string(location.line()) + "\n";
  EXPECT_TRUE(text.ends_with(end)) << text;
  const std::string_view file = std::string_view(text).substr(
      text.find("S.N ") + 4, text.size() - text.find("S.N ") - 4 - end.size());
  EXPECT_FALSE(file.empty()) << text;
  EXPECT_EQ(file.find_first_of(" \\;[]"), std::string_view::npos) << file;
  EXPECT_NE(file.find("test_core_test_list.cpp"), std::string_view::npos)
      << file;
}

TEST(TestListTest, ARunWithTheMachineFormListsTheSelectedTestCases) {
  const sueve_test::EmptyRegistry registry;
  sueve::register_test(test_case("Door", "Opens"));
  sueve::register_test(test_case("Door", "Closes"));
  sueve::register_test(test_case("Window", "Opens"));
  sueve_test::FakeHost host;
  const sueve::RunConfig config{.filter = "Door.*",
                                .list_tests = true,
                                .list_format = ListFormat::MACHINE};
  EXPECT_EQ(sueve::run_all(config, host), 0);
  EXPECT_EQ(host.text(),
            "sueve-list 1\n"
            "Door Opens Door.Opens  0\n"
            "Door Closes Door.Closes  0\n");
}

}  // namespace
