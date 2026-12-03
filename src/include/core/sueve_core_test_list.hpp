#ifndef SUEVE_CORE_TEST_LIST_HPP
#define SUEVE_CORE_TEST_LIST_HPP

#include <span>

#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

// `tests` are all test cases. The filter on a line of the machine form selects
// the test case of that line among them.
void write_test_list(std::span<const TestCase* const> listed,
                     std::span<const TestCase> tests, ListFormat format,
                     OutputSink& output);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_TEST_LIST_HPP
