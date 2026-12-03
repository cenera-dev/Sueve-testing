#include <cstddef>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "report/sueve_report_inventory.hpp"
#include "report/sueve_report_results.hpp"
#include "report/sueve_report_results_reader.hpp"
#include "report/sueve_report_results_text.hpp"
#include "report/test_report_json_fixed_text.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::Kind;
using sueve::TestStatus;
using sueve::detail::compare_inventories;
using sueve::detail::diff_inventories;
using sueve::detail::incomplete_results_text;
using sueve::detail::InventoryChange;
using sueve::detail::InventoryChangeKind;
using sueve::detail::InventoryDiff;
using sueve::detail::InventoryDiffError;
using sueve::detail::InventoryDiffErrorKind;
using sueve::detail::InventoryReading;
using sueve::detail::read_inventory;
using sueve::detail::RecordedInventory;
using sueve::detail::RecordedTest;
using sueve::detail::results_text;
using sueve::detail::ResultsError;
using sueve::detail::ResultsErrorKind;
using sueve::detail::RunResults;
using sueve::detail::StoredResult;
using sueve::detail::StoredSkip;
using sueve_test::ExactText;
using sueve_test::with_double_quotes;

StoredResult stored(std::string name, TestStatus status, std::size_t checks,
                    std::size_t succeeds = 0) {
  StoredResult result;
  result.suite = "Suite";
  result.name = std::move(name);
  result.status = status;
  result.checks = checks;
  result.succeeds = succeeds;
  return result;
}

std::string file_of(std::vector<std::vector<StoredResult>> iterations,
                    std::string filter = "") {
  RunResults written;
  written.run.filter = std::move(filter);
  int number = 1;
  for (std::vector<StoredResult>& results : iterations) {
    written.iterations.push_back(
        {.number = number++, .results = std::move(results)});
  }
  return results_text(written);
}

RecordedInventory read_back(std::string_view text) {
  const InventoryReading reading = read_inventory(text);
  const auto* const inventory = std::get_if<RecordedInventory>(&reading);
  if (inventory == nullptr) {
    ADD_FAILURE() << "not read: " << text;
    return {};
  }
  return *inventory;
}

void expect_error(std::string_view text, ResultsErrorKind expected) {
  const ExactText exact{text};
  const InventoryReading reading = read_inventory(exact.view());
  const auto* const error = std::get_if<ResultsError>(&reading);
  ASSERT_NE(error, nullptr) << text;
  EXPECT_EQ(error->kind, expected) << text;
}

std::string replaced(std::string text, std::string_view old_part,
                     std::string_view new_part) {
  const std::size_t position =
      text.find(with_double_quotes(std::string{old_part}));
  if (position == std::string::npos) {
    ADD_FAILURE() << "not in the text: " << old_part;
    return text;
  }
  return text.replace(position, old_part.size(),
                      with_double_quotes(std::string{new_part}));
}

std::string one_test_file() {
  return file_of({{stored("A", TestStatus::PASSED, 3, 1)}});
}

void expect_damaged(std::string_view old_part, std::string_view new_part) {
  expect_error(replaced(one_test_file(), old_part, new_part),
               ResultsErrorKind::DAMAGED);
}

RecordedTest test(std::string name, TestStatus status, std::size_t checks,
                  std::size_t succeeds = 0) {
  return {.suite = "Suite",
          .name = std::move(name),
          .status = status,
          .checks = checks,
          .succeeds = succeeds};
}

RecordedInventory inventory(std::vector<RecordedTest> tests) {
  return {.filter = "", .tests = std::move(tests)};
}

std::vector<std::string> texts_of(const std::vector<InventoryChange>& changes) {
  std::vector<std::string> texts;
  texts.reserve(changes.size());
  for (const InventoryChange& change : changes) {
    texts.push_back(sueve::detail::inventory_change_text(change));
  }
  return texts;
}

std::vector<std::string> change_texts(std::vector<RecordedTest> base,
                                      std::vector<RecordedTest> change) {
  return texts_of(compare_inventories(inventory(std::move(base)),
                                      inventory(std::move(change))));
}

void expect_test(const RecordedTest& actual, const RecordedTest& expected) {
  EXPECT_EQ(actual.suite, expected.suite);
  EXPECT_EQ(actual.name, expected.name);
  EXPECT_EQ(actual.status, expected.status);
  EXPECT_EQ(actual.checks, expected.checks);
  EXPECT_EQ(actual.succeeds, expected.succeeds);
}

// The text of the error, after "unusable base: " or "bad change: ".
std::string diff_error(std::string_view base, std::string_view change) {
  const InventoryDiff diff = diff_inventories(base, change);
  const auto* const error = std::get_if<InventoryDiffError>(&diff);
  if (error == nullptr) {
    ADD_FAILURE() << "no error";
    return {};
  }
  const bool unusable_base =
      error->kind == InventoryDiffErrorKind::UNUSABLE_BASE;
  return (unusable_base ? "unusable base: " : "bad change: ") + error->text;
}

TEST(InventoryReaderTest, EachTestCaseOfTheWriterIsReadAgain) {
  StoredResult skipped = stored("Skipped", TestStatus::SKIPPED, 1);
  skipped.skip = StoredSkip{.reason = "why", .file = "f", .line = 2};
  StoredResult property = stored("Property", TestStatus::FAILED, 100);
  property.kind = Kind::PROPERTY;
  const RecordedInventory read = read_back(file_of(
      {{stored("A", TestStatus::PASSED, 5, 2), skipped, property}}, "Suite.*"));
  EXPECT_EQ(read.filter, "Suite.*");
  ASSERT_EQ(read.tests.size(), 3U);
  expect_test(read.tests[0], test("A", TestStatus::PASSED, 5, 2));
  expect_test(read.tests[1], test("Skipped", TestStatus::SKIPPED, 1));
  expect_test(read.tests[2], test("Property", TestStatus::FAILED, 100));
}

TEST(InventoryReaderTest, OnlyTheLastIterationIsRead) {
  const RecordedInventory read =
      read_back(file_of({{stored("First", TestStatus::PASSED, 1)},
                         {stored("Last", TestStatus::PASSED, 2)}}));
  ASSERT_EQ(read.tests.size(), 1U);
  EXPECT_EQ(read.tests[0].name, "Last");
}

TEST(InventoryReaderTest, AFileWithoutIterationsHasNoTestCases) {
  EXPECT_TRUE(read_back(file_of({})).tests.empty());
}

TEST(InventoryReaderTest, AnIncompleteFileIsAnError) {
  expect_error(incomplete_results_text(), ResultsErrorKind::INCOMPLETE);
}

TEST(InventoryReaderTest, AnotherSchemaIsAnError) {
  expect_error(replaced(one_test_file(), "sueve-results/1", "sueve-results/2"),
               ResultsErrorKind::OTHER_SCHEMA);
}

TEST(InventoryReaderTest, TextThatIsNotJsonIsAnError) {
  expect_error(one_test_file().substr(1), ResultsErrorKind::INVALID_JSON);
}

TEST(InventoryReaderTest, EachFieldOfATestCaseIsNeeded) {
  expect_damaged("'checks':3", "'x_checks':3");
  expect_damaged("'succeeds':1", "'x_succeeds':1");
  expect_damaged("'suite':'Suite'", "'x_suite':'Suite'");
  expect_damaged("'name':'A'", "'x_name':'A'");
  expect_damaged("'status':'passed'", "'x_status':'passed'");
  expect_damaged("'filter':''", "'x_filter':''");
}

TEST(InventoryReaderTest, AWrongValueIsDamaged) {
  expect_damaged("'checks':3", "'checks':-3");
  expect_damaged("'checks':3", "'checks':'3'");
  expect_damaged("'status':'passed'", "'status':'crashed'");
  expect_damaged("'succeeds':1", "'succeeds':4");
  expect_damaged("'filter':''", "'filter':null");
}

TEST(InventoryReaderTest, AsManySucceedsAsChecksIsRead) {
  const RecordedInventory read =
      read_back(file_of({{stored("A", TestStatus::PASSED, 2, 2)}}));
  ASSERT_EQ(read.tests.size(), 1U);
  EXPECT_EQ(read.tests[0].succeeds, 2U);
}

TEST(InventoryCompareTest, EqualRunsHaveNoChange) {
  const std::vector<RecordedTest> tests{test("A", TestStatus::PASSED, 2),
                                        test("B", TestStatus::SKIPPED, 0),
                                        test("C", TestStatus::FAILED, 1)};
  EXPECT_TRUE(change_texts(tests, tests).empty());
}

TEST(InventoryCompareTest, ARemovedTestCaseIsAChange) {
  EXPECT_EQ(change_texts({test("A", TestStatus::PASSED, 1),
                          test("B", TestStatus::PASSED, 1),
                          test("C", TestStatus::SKIPPED, 0)},
                         {test("B", TestStatus::PASSED, 1)}),
            (std::vector<std::string>{"removed: Suite.A", "removed: Suite.C"}));
}

TEST(InventoryCompareTest, ARenamedTestCaseIsRemoved) {
  EXPECT_EQ(change_texts({test("Old", TestStatus::PASSED, 1)},
                         {test("New", TestStatus::PASSED, 1)}),
            std::vector<std::string>{"removed: Suite.Old"});
}

TEST(InventoryCompareTest, TheSuiteIsPartOfTheName) {
  RecordedTest other_suite = test("A", TestStatus::PASSED, 1);
  other_suite.suite = "Other";
  EXPECT_EQ(change_texts({test("A", TestStatus::PASSED, 1)}, {other_suite}),
            std::vector<std::string>{"removed: Suite.A"});
}

TEST(InventoryCompareTest, NewAndMovedTestCasesAreNoChange) {
  EXPECT_TRUE(
      change_texts(
          {test("A", TestStatus::PASSED, 1), test("B", TestStatus::PASSED, 1)},
          {test("New", TestStatus::SKIPPED, 0),
           test("B", TestStatus::PASSED, 1), test("A", TestStatus::PASSED, 1)})
          .empty());
}

TEST(InventoryCompareTest, EachTestCaseWithOneNameNeedsItsOwnMatch) {
  EXPECT_EQ(change_texts({test("A", TestStatus::PASSED, 1),
                          test("A", TestStatus::PASSED, 1)},
                         {test("A", TestStatus::PASSED, 1)}),
            std::vector<std::string>{"removed: Suite.A"});
  EXPECT_EQ(
      change_texts(
          {test("A", TestStatus::PASSED, 2), test("A", TestStatus::PASSED, 1)},
          {test("A", TestStatus::PASSED, 1), test("A", TestStatus::PASSED, 2)}),
      std::vector<std::string>{"fewer checks: Suite.A: 2 before, 1 now"});
}

TEST(InventoryCompareTest, ASkipOfATestCaseThatRanIsAChange) {
  EXPECT_EQ(change_texts({test("Passed", TestStatus::PASSED, 1),
                          test("Failed", TestStatus::FAILED, 1),
                          test("Skipped", TestStatus::SKIPPED, 0)},
                         {test("Passed", TestStatus::SKIPPED, 1),
                          test("Failed", TestStatus::SKIPPED, 0),
                          test("Skipped", TestStatus::SKIPPED, 0)}),
            (std::vector<std::string>{"new skip: Suite.Passed",
                                      "new skip: Suite.Failed"}));
}

TEST(InventoryCompareTest, FewerChecksOfATestCaseThatPassedIsAChange) {
  EXPECT_EQ(change_texts({test("A", TestStatus::PASSED, 3)},
                         {test("A", TestStatus::PASSED, 2)}),
            std::vector<std::string>{"fewer checks: Suite.A: 3 before, 2 now"});
}

TEST(InventoryCompareTest, ASucceedIsNotACheck) {
  EXPECT_EQ(change_texts({test("A", TestStatus::PASSED, 3)},
                         {test("A", TestStatus::PASSED, 3, 1)}),
            std::vector<std::string>{"fewer checks: Suite.A: 3 before, 2 now"});
  EXPECT_TRUE(change_texts({test("A", TestStatus::PASSED, 3, 1)},
                           {test("A", TestStatus::PASSED, 2)})
                  .empty());
}

TEST(InventoryCompareTest, MoreOrEqualChecksAreNoChange) {
  EXPECT_TRUE(
      change_texts(
          {test("A", TestStatus::PASSED, 2), test("B", TestStatus::PASSED, 2)},
          {test("A", TestStatus::PASSED, 2), test("B", TestStatus::PASSED, 5)})
          .empty());
}

TEST(InventoryCompareTest, ChecksOfAFailedTestCaseAreNotCompared) {
  EXPECT_TRUE(change_texts({test("Failed", TestStatus::FAILED, 3),
                            test("Fails", TestStatus::PASSED, 3)},
                           {test("Failed", TestStatus::PASSED, 1),
                            test("Fails", TestStatus::FAILED, 1)})
                  .empty());
}

TEST(InventoryCompareTest, AChangeKeepsItsKindAndNumbers) {
  const std::vector<InventoryChange> changes =
      compare_inventories(inventory({test("Removed", TestStatus::PASSED, 4, 1),
                                     test("Fewer", TestStatus::PASSED, 4)}),
                          inventory({test("Fewer", TestStatus::PASSED, 2)}));
  ASSERT_EQ(changes.size(), 2U);
  EXPECT_EQ(changes[0].kind, InventoryChangeKind::REMOVED);
  EXPECT_EQ(changes[0].base_checks, 3U);
  EXPECT_EQ(changes[0].checks, 0U);
  EXPECT_EQ(changes[1].kind, InventoryChangeKind::FEWER_CHECKS);
  EXPECT_EQ(changes[1].suite, "Suite");
  EXPECT_EQ(changes[1].name, "Fewer");
  EXPECT_EQ(changes[1].base_checks, 4U);
  EXPECT_EQ(changes[1].checks, 2U);
}

TEST(InventoryDiffTest, TwoFilesGiveTheChanges) {
  const InventoryDiff diff =
      diff_inventories(file_of({{stored("A", TestStatus::PASSED, 2),
                                 stored("B", TestStatus::PASSED, 1)}}),
                       file_of({{stored("A", TestStatus::PASSED, 1)}}));
  const auto* const changes = std::get_if<std::vector<InventoryChange>>(&diff);
  ASSERT_NE(changes, nullptr);
  EXPECT_EQ(texts_of(*changes),
            (std::vector<std::string>{"fewer checks: Suite.A: 2 before, 1 now",
                                      "removed: Suite.B"}));
}

TEST(InventoryDiffTest, RunsWithDifferentFiltersHaveAnUnusableBase) {
  EXPECT_EQ(diff_error(file_of({}, "A.*"), file_of({}, "B.*")),
            "unusable base: the runs have different filters: 'A.*' and 'B.*'");
}

TEST(InventoryDiffTest, TheErrorNamesTheFile) {
  const std::string file = one_test_file();
  EXPECT_EQ(diff_error(file, incomplete_results_text()),
            "bad change: the changed results file is incomplete: its run did "
            "not end");
  EXPECT_EQ(diff_error(replaced(file, "'checks':3", "'checks':-3"), file),
            "unusable base: the base results file is damaged");
  EXPECT_EQ(diff_error(file, replaced(file, "sueve-results/1", "x")),
            "bad change: the changed results file does not have the schema "
            "sueve-results/1");
  EXPECT_EQ(diff_error("{]", file),
            "unusable base: the base results file is not valid JSON at byte 1");
}

TEST(InventoryDiffTest, ABadChangeComesBeforeAnUnusableBase) {
  EXPECT_EQ(diff_error("{]", "{]"),
            "bad change: the changed results file is not valid JSON at byte 1");
}

TEST(InventoryCompareTest, MoreSucceedsThanChecksCountAsNoCheck) {
  EXPECT_EQ(change_texts({test("A", TestStatus::PASSED, 2)},
                         {test("A", TestStatus::PASSED, 1, 3)}),
            std::vector<std::string>{"fewer checks: Suite.A: 2 before, 0 now"});
}

}  // namespace
