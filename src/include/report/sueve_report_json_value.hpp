#ifndef SUEVE_REPORT_JSON_VALUE_HPP
#define SUEVE_REPORT_JSON_VALUE_HPP

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/sueve_core_number.hpp"
#include "report/sueve_report_json_text.hpp"

namespace sueve::detail {

enum class JsonKind : std::uint8_t {
  NULL_VALUE,
  BOOLEAN,
  NUMBER,
  STRING,
  ARRAY,
  OBJECT
};

// The nodes of a container follow its node, and `end` is the index after them.
// Each member of an object has two nodes: its key and its value.
struct JsonNode {
  JsonKind kind = JsonKind::NULL_VALUE;
  std::uint32_t text_begin = 0;
  std::uint32_t text_size = 0;
  std::uint32_t end = 0;
};

class JsonReader;
class JsonValue;

class JsonDocument {
 public:
  // A value and its texts must not outlive the document, also not a move of it.
  [[nodiscard]] JsonValue root() const&;
  JsonValue root() const&& = delete;

  [[nodiscard]] const JsonNode& node(std::size_t index) const {
    return _nodes[index];
  }

  [[nodiscard]] std::string_view text_of(const JsonNode& node) const {
    return std::string_view{_texts}.substr(node.text_begin, node.text_size);
  }

 private:
  friend class JsonReader;

  JsonDocument(std::string texts, std::vector<JsonNode> nodes)
      : _texts(std::move(texts)), _nodes(std::move(nodes)) {}

  std::string _texts;
  std::vector<JsonNode> _nodes;
};

class JsonValue {
 public:
  [[nodiscard]] JsonKind kind() const { return node().kind; }

  // Each function gives nullopt when the value has another kind.
  [[nodiscard]] std::optional<bool> boolean() const;
  [[nodiscard]] std::optional<std::string_view> string() const;
  [[nodiscard]] std::optional<JsonValue> member(std::string_view key) const;

  // A number keeps its text, so an integer is exact. A number that T cannot
  // hold gives nullopt, and 1.0 and 1e0 are not integers.
  template <json_number T>
  [[nodiscard]] std::optional<T> number() const {
    if (kind() != JsonKind::NUMBER) {
      return std::nullopt;
    }
    T value{};
    return parse_number(text(), value) ? std::optional{value} : std::nullopt;
  }

  // Stops at the first element that is not accepted. False for a value that is
  // not an array.
  template <std::predicate<const JsonValue&> Accepts>
  [[nodiscard]] bool all_elements(Accepts accepts) const {
    if (kind() != JsonKind::ARRAY) {
      return false;
    }
    for (std::size_t index = _index + 1; index < node().end;
         index = _document->node(index).end) {
      if (!accepts(JsonValue{*_document, index})) {
        return false;
      }
    }
    return true;
  }

 private:
  friend class JsonDocument;

  JsonValue(const JsonDocument& document, std::size_t index)
      : _document(&document), _index(index) {}

  [[nodiscard]] const JsonNode& node() const { return _document->node(_index); }
  [[nodiscard]] std::string_view text() const {
    return _document->text_of(node());
  }

  const JsonDocument* _document;
  std::size_t _index;
};

}  // namespace sueve::detail

#endif  // SUEVE_REPORT_JSON_VALUE_HPP
