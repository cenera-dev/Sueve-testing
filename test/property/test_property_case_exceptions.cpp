#include <ostream>
#include <stdexcept>
#include <tuple>
#include <type_traits>
#include <utility>

#include "property/sueve_property_case.hpp"
#include "property/test_property_case_run.hpp"
#include "sueve/sueve_property_generate.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::Source;
using sueve::detail::CaseStatus;
using sueve_test::CaseRun;
using sueve_test::Lines;
using sueve_test::messages_of;
using sueve_test::run_case;

TEST(PropertyCaseExceptionsTest, AnExceptionInTheBodyIsAFailureOfTheCase) {
  const CaseRun run = run_case(+[](bool) { throw std::runtime_error("text"); });
  EXPECT_EQ(run.result.status, CaseStatus::FAILED);
  EXPECT_EQ(messages_of(run.result.failures),
            Lines{"fatal C++ exception with description \"text\" thrown in "
                  "body()."});
  EXPECT_EQ(run.result.argument_texts, Lines{"false"});
}

int destroyed = 0;

class CountsDestructors {
 public:
  CountsDestructors() = default;
  ~CountsDestructors() { ++destroyed; }
  CountsDestructors(const CountsDestructors&) = delete;
  CountsDestructors& operator=(const CountsDestructors&) = delete;
};

CountsDestructors generate(std::type_identity<CountsDestructors> /*type*/,
                           Source& /*source*/) {
  return {};
}

struct Throws {};

Throws generate(std::type_identity<Throws> /*type*/, Source& /*source*/) {
  throw std::runtime_error("text");
}

TEST(PropertyCaseExceptionsTest, AnExceptionInAGeneratorIsAFailureOfTheCase) {
  destroyed = 0;
  const CaseRun run =
      run_case(+[](const CountsDestructors&, Throws) { throw 1; });
  EXPECT_EQ(run.result.status, CaseStatus::FAILED);
  EXPECT_EQ(messages_of(run.result.failures),
            Lines{"fatal C++ exception with description \"text\" thrown in "
                  "generate()."});
  EXPECT_EQ(run.result.argument_texts, Lines{});
  EXPECT_EQ(destroyed, 1);
}

struct CannotPrint {};

CannotPrint generate(std::type_identity<CannotPrint> /*type*/,
                     Source& /*source*/) {
  return {};
}

void print_to(const CannotPrint& /*value*/, std::ostream& /*os*/) {
  throw std::runtime_error("text");
}

TEST(PropertyCaseExceptionsTest, AnExceptionInThePrinterIsNoFailure) {
  const CaseRun run = run_case(+[](bool, CannotPrint, bool) {});
  EXPECT_EQ(run.result.status, CaseStatus::PASSED);
  EXPECT_EQ(messages_of(run.result.failures), Lines{});
  EXPECT_EQ(run.events, Lines{"test_end A.1 PASSED"});
  EXPECT_EQ(run.result.argument_texts,
            (Lines{"false", "(not printed)", "false"}));
}

struct CannotStream {};

CannotStream generate(std::type_identity<CannotStream> /*type*/,
                      Source& /*source*/) {
  return {};
}

std::ostream& operator<<(std::ostream& /*os*/, const CannotStream& /*value*/) {
  throw std::runtime_error("text");
}

TEST(PropertyCaseExceptionsTest, AnExceptionInThePrinterOfAPartIsNoFailure) {
  const CaseRun run = run_case(+[](const std::pair<CannotPrint, bool>&,
                                   const std::tuple<bool, CannotStream>&) {});
  EXPECT_EQ(run.result.status, CaseStatus::PASSED);
  EXPECT_EQ(messages_of(run.result.failures), Lines{});
  EXPECT_EQ(run.events, Lines{"test_end A.1 PASSED"});
  EXPECT_EQ(run.result.argument_texts,
            (Lines{"(not printed)", "(not printed)"}));
}

}  // namespace
