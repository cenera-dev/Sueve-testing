#include "report/sueve_report_json_value.hpp"

#include <cstddef>
#include <optional>
#include <string_view>

namespace sueve::detail {

JsonValue JsonDocument::root() const& { return {*this, 0}; }

std::optional<bool> JsonValue::boolean() const {
  if (kind() != JsonKind::BOOLEAN) {
    return std::nullopt;
  }
  return text() == "true";
}

std::optional<std::string_view> JsonValue::string() const {
  if (kind() != JsonKind::STRING) {
    return std::nullopt;
  }
  return text();
}

std::optional<JsonValue> JsonValue::member(std::string_view key) const {
  if (kind() != JsonKind::OBJECT) {
    return std::nullopt;
  }
  std::size_t index = _index + 1;
  while (index < node().end) {
    const JsonNode& key_node = _document->node(index);
    if (_document->text_of(key_node) == key) {
      return JsonValue{*_document, key_node.end};
    }
    index = _document->node(key_node.end).end;
  }
  return std::nullopt;
}

}  // namespace sueve::detail
