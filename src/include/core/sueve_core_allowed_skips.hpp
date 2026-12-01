#ifndef SUEVE_CORE_ALLOWED_SKIPS_HPP
#define SUEVE_CORE_ALLOWED_SKIPS_HPP

#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "sueve/sueve_host.hpp"

namespace sueve::detail {

// The full names of the test cases that a strict run can skip.
using AllowedSkips = std::vector<std::string>;

// One name in each line. A '#' starts a comment.
[[nodiscard]] AllowedSkips parse_allowed_skips(std::string_view text);

// The text is an error.
using AllowedSkipsReading = std::variant<AllowedSkips, std::string>;

[[nodiscard]] AllowedSkipsReading read_allowed_skips(const std::string& path,
                                                     Host& host);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_ALLOWED_SKIPS_HPP
