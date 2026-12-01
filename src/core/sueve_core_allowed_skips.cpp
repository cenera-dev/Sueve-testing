#include "core/sueve_core_allowed_skips.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "sueve/sueve_host.hpp"

namespace sueve::detail {

namespace {

constexpr char LINE_END = '\n';
constexpr char COMMENT_START = '#';
constexpr std::string_view BLANK_CHARACTERS = " \t\r";

constexpr const char* NO_FILE_SYSTEM_ERROR =
    "The host has no file system for the file of allowed skips.";

// Empty for a line without a name.
std::string_view name_in(std::string_view line) {
  line = line.substr(0, line.find(COMMENT_START));
  const std::size_t first = line.find_first_not_of(BLANK_CHARACTERS);
  if (first == std::string_view::npos) {
    return {};
  }
  const std::size_t last = line.find_last_not_of(BLANK_CHARACTERS);
  return line.substr(first, last - first + 1);
}

}  // namespace

AllowedSkips parse_allowed_skips(std::string_view text) {
  AllowedSkips names;
  while (!text.empty()) {
    const std::size_t end = std::min(text.find(LINE_END), text.size());
    const std::string_view name = name_in(text.substr(0, end));
    if (!name.empty()) {
      names.emplace_back(name);
    }
    text.remove_prefix(std::min(end + 1, text.size()));
  }
  return names;
}

AllowedSkipsReading read_allowed_skips(const std::string& path, Host& host) {
  FileSystem* const file_system = host.file_system();
  if (file_system == nullptr) {
    return NO_FILE_SYSTEM_ERROR;
  }
  const std::optional<std::string> text = file_system->read(path);
  if (!text.has_value()) {
    return "Cannot read the file of allowed skips '" + path +
           "'. No test cases ran.";
  }
  return parse_allowed_skips(*text);
}

}  // namespace sueve::detail
