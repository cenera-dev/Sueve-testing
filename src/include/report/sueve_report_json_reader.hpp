#ifndef SUEVE_REPORT_JSON_READER_HPP
#define SUEVE_REPORT_JSON_READER_HPP

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <variant>

#include "report/sueve_report_json_value.hpp"

namespace sueve::detail {

inline constexpr std::size_t MAX_JSON_DEPTH = 64;
inline constexpr std::size_t MAX_JSON_SIZE = std::size_t{256} * 1024 * 1024;
inline constexpr std::size_t MAX_JSON_VALUES = std::size_t{32} * 1024 * 1024;

enum class JsonErrorKind : std::uint8_t {
  TOO_LARGE,
  TOO_DEEP,
  UNEXPECTED_END,
  UNEXPECTED_CHARACTER,
  INVALID_UTF8,
  INVALID_ESCAPE,
  DUPLICATE_KEY
};

struct JsonError {
  JsonErrorKind kind = JsonErrorKind::UNEXPECTED_CHARACTER;
  std::size_t offset = 0;
};

using JsonResult = std::variant<JsonDocument, JsonError>;

// A surrogate without its pair is an invalid escape. An object with two equal
// keys and a byte order mark are errors. A text that ends after \u or in a
// character has an invalid escape or invalid UTF-8. The limit counts each value
// and each key, also a container and what is in it. The offset of the first one
// above the limit is after its text, and for a container after its bracket.
[[nodiscard]] JsonResult read_json(std::string_view text,
                                   std::size_t max_values = MAX_JSON_VALUES);

}  // namespace sueve::detail

#endif  // SUEVE_REPORT_JSON_READER_HPP
