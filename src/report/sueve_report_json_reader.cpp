#include "report/sueve_report_json_reader.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "report/sueve_report_json_value.hpp"
#include "report/sueve_report_utf8.hpp"

namespace sueve::detail {

namespace {

// Each node and each byte of a stored text comes from a byte of the input.
static_assert(MAX_JSON_SIZE <= std::numeric_limits<std::uint32_t>::max());

constexpr std::string_view SPACES = " \t\n\r";
constexpr unsigned char FIRST_PRINTABLE = 0x20;
constexpr int HEX_BASE = 16;
constexpr std::size_t ESCAPE_DIGITS = 4;

struct Escape {
  char name = 0;
  char value = 0;
};

constexpr std::array<Escape, 8> ESCAPES = {{
    {.name = '"', .value = '"'},
    {.name = '\\', .value = '\\'},
    {.name = '/', .value = '/'},
    {.name = 'b', .value = '\b'},
    {.name = 'f', .value = '\f'},
    {.name = 'n', .value = '\n'},
    {.name = 'r', .value = '\r'},
    {.name = 't', .value = '\t'},
}};

constexpr char32_t FIRST_HIGH_SURROGATE = 0xD800;
constexpr char32_t FIRST_LOW_SURROGATE = 0xDC00;
constexpr char32_t LAST_LOW_SURROGATE = 0xDFFF;
constexpr char32_t FIRST_SUPPLEMENTARY = 0x10000;
constexpr unsigned SURROGATE_BITS = 10;

constexpr char32_t MAX_ONE_BYTE = 0x7F;
constexpr char32_t MAX_TWO_BYTES = 0x7FF;
constexpr char32_t MAX_THREE_BYTES = 0xFFFF;
constexpr char32_t TWO_BYTES_MARK = 0xC0;
constexpr char32_t THREE_BYTES_MARK = 0xE0;
constexpr char32_t FOUR_BYTES_MARK = 0xF0;
constexpr char32_t CONTINUATION_MARK = 0x80;
constexpr char32_t CONTINUATION_MASK = 0x3F;
constexpr unsigned CONTINUATION_BITS = 6;

bool is_digit(char character) { return '0' <= character && character <= '9'; }

bool is_control(char character) {
  return static_cast<unsigned char>(character) < FIRST_PRINTABLE;
}

bool is_high_surrogate(char32_t unit) {
  return FIRST_HIGH_SURROGATE <= unit && unit < FIRST_LOW_SURROGATE;
}

bool is_low_surrogate(char32_t unit) {
  return FIRST_LOW_SURROGATE <= unit && unit <= LAST_LOW_SURROGATE;
}

char32_t joined_surrogates(char32_t high, char32_t low) {
  return FIRST_SUPPLEMENTARY +
         ((high - FIRST_HIGH_SURROGATE) << SURROGATE_BITS) +
         (low - FIRST_LOW_SURROGATE);
}

void append_form(std::string& text, char32_t mark, char32_t code,
                 unsigned continuations) {
  text +=
      static_cast<char>(mark | (code >> (continuations * CONTINUATION_BITS)));
  for (unsigned left = continuations; left > 0; --left) {
    const char32_t bits = code >> ((left - 1) * CONTINUATION_BITS);
    text += static_cast<char>(CONTINUATION_MARK | (bits & CONTINUATION_MASK));
  }
}

void append_utf8(std::string& text, char32_t code) {
  if (code <= MAX_ONE_BYTE) {
    append_form(text, 0, code, 0);
  } else if (code <= MAX_TWO_BYTES) {
    append_form(text, TWO_BYTES_MARK, code, 1);
  } else if (code <= MAX_THREE_BYTES) {
    append_form(text, THREE_BYTES_MARK, code, 2);
  } else {
    append_form(text, FOUR_BYTES_MARK, code, 3);
  }
}

}  // namespace

class JsonReader {
 public:
  JsonReader(std::string_view text, std::size_t max_values)
      : _text(text), _max_nodes(max_values) {
    _texts.reserve(text.size());
  }

  JsonResult read() &&;

 private:
  bool read_document();
  bool read_value();
  bool read_container(JsonKind kind, char close);
  bool read_items(JsonKind kind);
  bool read_member();
  bool read_string();
  bool read_character();
  bool read_plain_character();
  bool read_escape();
  bool read_unicode_escape();
  bool read_low_surrogate(char32_t high);
  bool read_number();
  bool read_literal(std::string_view word, JsonKind kind);

  [[nodiscard]] bool keys_differ(std::size_t object) const;
  std::optional<char32_t> take_code_unit();

  [[nodiscard]] std::string_view rest() const {
    return _text.substr(_position);
  }
  [[nodiscard]] bool at_end() const { return _position == _text.size(); }
  [[nodiscard]] bool next_is(char character) const {
    return !at_end() && _text[_position] == character;
  }

  bool take(char character);
  bool take_digits();
  bool take_fraction();
  bool take_exponent();
  void skip_spaces();

  [[nodiscard]] bool add_text(JsonKind kind, std::string_view text);
  [[nodiscard]] bool add_node(JsonKind kind, std::size_t text_begin);
  bool fail(JsonErrorKind kind);
  bool fail_unexpected();

  std::string_view _text;
  std::size_t _max_nodes;
  std::size_t _position = 0;
  std::size_t _depth = 0;
  std::string _texts;
  std::vector<JsonNode> _nodes;
  JsonErrorKind _error = JsonErrorKind::UNEXPECTED_END;
};

JsonResult JsonReader::read() && {
  if (!read_document()) {
    return JsonError{.kind = _error, .offset = _position};
  }
  return JsonDocument{std::move(_texts), std::move(_nodes)};
}

bool JsonReader::read_document() {
  skip_spaces();
  if (!read_value()) {
    return false;
  }
  skip_spaces();
  return at_end() || fail_unexpected();
}

bool JsonReader::read_value() {
  if (at_end()) {
    return fail_unexpected();
  }
  switch (_text[_position]) {
    case '{':
      return read_container(JsonKind::OBJECT, '}');
    case '[':
      return read_container(JsonKind::ARRAY, ']');
    case '"':
      return read_string();
    case 't':
      return read_literal("true", JsonKind::BOOLEAN);
    case 'f':
      return read_literal("false", JsonKind::BOOLEAN);
    case 'n':
      return read_literal("null", JsonKind::NULL_VALUE);
    default:
      return read_number();
  }
}

bool JsonReader::read_container(JsonKind kind, char close) {
  if (_depth == MAX_JSON_DEPTH) {
    return fail(JsonErrorKind::TOO_DEEP);
  }
  ++_depth;
  ++_position;
  const std::size_t container = _nodes.size();
  if (!add_node(kind, _texts.size())) {
    return false;
  }
  skip_spaces();
  if (!next_is(close) && !read_items(kind)) {
    return false;
  }
  if (!take(close)) {
    return fail_unexpected();
  }
  --_depth;
  _nodes[container].end = static_cast<std::uint32_t>(_nodes.size());
  return kind != JsonKind::OBJECT || keys_differ(container) ||
         fail(JsonErrorKind::DUPLICATE_KEY);
}

bool JsonReader::read_items(JsonKind kind) {
  do {
    skip_spaces();
    if (!(kind == JsonKind::OBJECT ? read_member() : read_value())) {
      return false;
    }
    skip_spaces();
  } while (take(','));
  return true;
}

bool JsonReader::read_member() {
  if (!next_is('"')) {
    return fail_unexpected();
  }
  if (!read_string()) {
    return false;
  }
  skip_spaces();
  if (!take(':')) {
    return fail_unexpected();
  }
  skip_spaces();
  return read_value();
}

bool JsonReader::read_string() {
  ++_position;
  const std::size_t text_begin = _texts.size();
  while (!take('"')) {
    if (!read_character()) {
      return false;
    }
  }
  return add_node(JsonKind::STRING, text_begin);
}

bool JsonReader::read_character() {
  if (take('\\')) {
    return read_escape();
  }
  if (at_end() || is_control(_text[_position])) {
    return fail_unexpected();
  }
  return read_plain_character();
}

bool JsonReader::read_plain_character() {
  const Utf8Sequence sequence = first_utf8_sequence(rest());
  if (!sequence.valid) {
    return fail(JsonErrorKind::INVALID_UTF8);
  }
  _texts += rest().substr(0, sequence.size);
  _position += sequence.size;
  return true;
}

bool JsonReader::read_escape() {
  if (at_end()) {
    return fail_unexpected();
  }
  if (take('u')) {
    return read_unicode_escape();
  }
  for (const Escape& escape : ESCAPES) {
    if (take(escape.name)) {
      _texts += escape.value;
      return true;
    }
  }
  return fail(JsonErrorKind::INVALID_ESCAPE);
}

bool JsonReader::read_unicode_escape() {
  const std::optional<char32_t> unit = take_code_unit();
  if (!unit.has_value() || is_low_surrogate(*unit)) {
    return fail(JsonErrorKind::INVALID_ESCAPE);
  }
  if (is_high_surrogate(*unit)) {
    return read_low_surrogate(*unit);
  }
  append_utf8(_texts, *unit);
  return true;
}

bool JsonReader::read_low_surrogate(char32_t high) {
  const bool is_escape = take('\\') && take('u');
  const std::optional<char32_t> low =
      is_escape ? take_code_unit() : std::nullopt;
  if (!low.has_value() || !is_low_surrogate(*low)) {
    return fail(JsonErrorKind::INVALID_ESCAPE);
  }
  append_utf8(_texts, joined_surrogates(high, *low));
  return true;
}

bool JsonReader::read_number() {
  const std::size_t begin = _position;
  take('-');
  if (!take('0') && !take_digits()) {
    return fail_unexpected();
  }
  if (!take_fraction() || !take_exponent()) {
    return fail_unexpected();
  }
  return add_text(JsonKind::NUMBER, _text.substr(begin, _position - begin));
}

bool JsonReader::read_literal(std::string_view word, JsonKind kind) {
  for (const char character : word) {
    if (!take(character)) {
      return fail_unexpected();
    }
  }
  return add_text(kind, word);
}

bool JsonReader::keys_differ(std::size_t object) const {
  const auto text_of = [this](std::uint32_t key) {
    const JsonNode& node = _nodes[key];
    return std::string_view{_texts}.substr(node.text_begin, node.text_size);
  };
  // An index needs a quarter of the memory of a text view.
  std::vector<std::uint32_t> keys;
  auto key = static_cast<std::uint32_t>(object + 1);
  while (key < _nodes[object].end) {
    keys.push_back(key);
    key = _nodes[_nodes[key].end].end;
  }
  std::ranges::sort(keys, {}, text_of);
  return std::ranges::adjacent_find(keys, {}, text_of) == keys.end();
}

std::optional<char32_t> JsonReader::take_code_unit() {
  const std::string_view digits = rest().substr(0, ESCAPE_DIGITS);
  const char* const first = digits.data();
  const char* const last = first + digits.size();
  std::uint32_t unit = 0;
  const auto [end, error] = std::from_chars(first, last, unit, HEX_BASE);
  if (digits.size() != ESCAPE_DIGITS || error != std::errc{} || end != last) {
    return std::nullopt;
  }
  _position += ESCAPE_DIGITS;
  return unit;
}

bool JsonReader::take(char character) {
  const bool taken = next_is(character);
  if (taken) {
    ++_position;
  }
  return taken;
}

bool JsonReader::take_digits() {
  const std::size_t begin = _position;
  while (!at_end() && is_digit(_text[_position])) {
    ++_position;
  }
  return _position != begin;
}

bool JsonReader::take_fraction() { return !take('.') || take_digits(); }

bool JsonReader::take_exponent() {
  if (!take('e') && !take('E')) {
    return true;
  }
  if (!take('+')) {
    take('-');
  }
  return take_digits();
}

void JsonReader::skip_spaces() {
  _position =
      std::min(_text.find_first_not_of(SPACES, _position), _text.size());
}

bool JsonReader::add_text(JsonKind kind, std::string_view text) {
  const std::size_t text_begin = _texts.size();
  _texts += text;
  return add_node(kind, text_begin);
}

bool JsonReader::add_node(JsonKind kind, std::size_t text_begin) {
  if (_nodes.size() >= _max_nodes) {
    return fail(JsonErrorKind::TOO_LARGE);
  }
  _nodes.push_back(
      {.kind = kind,
       .text_begin = static_cast<std::uint32_t>(text_begin),
       .text_size = static_cast<std::uint32_t>(_texts.size() - text_begin),
       .end = static_cast<std::uint32_t>(_nodes.size() + 1)});
  return true;
}

bool JsonReader::fail(JsonErrorKind kind) {
  _error = kind;
  return false;
}

bool JsonReader::fail_unexpected() {
  return fail(at_end() ? JsonErrorKind::UNEXPECTED_END
                       : JsonErrorKind::UNEXPECTED_CHARACTER);
}

JsonResult read_json(std::string_view text, std::size_t max_values) {
  if (text.size() > MAX_JSON_SIZE) {
    return JsonError{.kind = JsonErrorKind::TOO_LARGE};
  }
  return JsonReader{text, max_values}.read();
}

}  // namespace sueve::detail
