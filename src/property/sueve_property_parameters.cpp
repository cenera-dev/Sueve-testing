#include "property/sueve_property_parameters.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sueve::detail {

namespace {

enum class TokenKind : std::uint8_t { WORD, GROUP, SYMBOL };

// The text of a group has its brackets.
struct Token {
  TokenKind kind = TokenKind::SYMBOL;
  std::string_view text;
};

using Tokens = std::span<const Token>;

constexpr std::array<std::string_view, 25> KEYWORDS{
    "auto",     "bool",     "char",   "char16_t", "char32_t",
    "char8_t",  "class",    "const",  "decltype", "double",
    "enum",     "float",    "int",    "long",     "noexcept",
    "register", "short",    "signed", "struct",   "typename",
    "union",    "unsigned", "void",   "volatile", "wchar_t"};

// They can come before a type, and are no type.
constexpr std::array<std::string_view, 8> SPECIFIERS{
    "class",  "const",    "enum",  "register",
    "struct", "typename", "union", "volatile"};

bool is_digit(char character) { return '0' <= character && character <= '9'; }

// Also the bytes of other characters, and the '\' of a character name.
bool is_word_character(char character) {
  constexpr std::string_view others = " !\"#%&'()*+,-./:;<=>?@[]^`{|}~\t\n\r";
  return others.find(character) == std::string_view::npos;
}

bool is_space(char character) {
  return std::string_view(" \t\n\r").find(character) != std::string_view::npos;
}

char closing_bracket(char opening) {
  switch (opening) {
    case '(':
      return ')';
    case '[':
      return ']';
    case '{':
      return '}';
    case '<':
      return '>';
    default:
      return '\0';
  }
}

// In brackets that are not < and >, a < is an operator.
enum class Angles : std::uint8_t { BRACKETS, OPERATORS };

// The longest first, so that "<=>" is not "<=" and ">".
constexpr std::array<std::string_view, 6> LONG_SYMBOLS{
    "<=>", "<<=", "::", "->", "<<", "<="};

class Scanner {
 public:
  explicit Scanner(std::string_view text) : _text(text) { skip_spaces(); }

  bool at_end() const { return _position >= _text.size(); }

  Token next(Angles angles = Angles::BRACKETS) {
    const std::size_t start = _position;
    const TokenKind kind = skip_token(angles);
    const std::size_t end = std::min(_position, _text.size());
    skip_spaces();
    _previous = kind;
    return {.kind = kind, .text = _text.substr(start, end - start)};
  }

 private:
  char current() const { return at_end() ? '\0' : _text[_position]; }

  void skip_spaces() {
    while (!at_end() && is_space(current())) {
      ++_position;
    }
  }

  TokenKind skip_token(Angles angles) {
    const char first = current();
    if (is_digit(first)) {
      skip_number();
      return TokenKind::SYMBOL;
    }
    if (is_word_character(first)) {
      skip_word();
      return TokenKind::WORD;
    }
    if (first == '"' || first == '\'') {
      skip_literal(first);
      return TokenKind::SYMBOL;
    }
    if (const char last = closing_bracket(first);
        last != '\0' && (first != '<' || opens_template(angles))) {
      skip_group(last);
      return TokenKind::GROUP;
    }
    skip_symbol();
    return TokenKind::SYMBOL;
  }

  // Only a name has template arguments, as in "std::array<". A "<" after a
  // number or a group, as in "1 < 2", and a "<<" or "<=" are operators.
  bool opens_template(Angles angles) const {
    return angles == Angles::BRACKETS && _previous == TokenKind::WORD &&
           long_symbol_length() == 0;
  }

  std::size_t long_symbol_length() const {
    const std::string_view rest = _text.substr(_position);
    const auto symbol =
        std::ranges::find_if(LONG_SYMBOLS, [rest](std::string_view candidate) {
          return rest.starts_with(candidate);
        });
    return symbol == LONG_SYMBOLS.end() ? 0 : symbol->size();
  }

  void skip_word() {
    while (!at_end() && is_word_character(current())) {
      ++_position;
    }
  }

  // A ' in a number separates digits.
  void skip_number() {
    while (!at_end() && (is_word_character(current()) || current() == '\'')) {
      ++_position;
    }
  }

  void skip_literal(char quote) {
    ++_position;
    while (!at_end() && current() != quote) {
      _position += current() == '\\' ? 2 : 1;
    }
    ++_position;
  }

  void skip_group(char last) {
    const Angles angles = last == '>' ? Angles::BRACKETS : Angles::OPERATORS;
    ++_position;
    skip_spaces();
    _previous = TokenKind::SYMBOL;
    while (!at_end() && current() != last) {
      next(angles);
    }
    ++_position;
  }

  void skip_symbol() {
    _position += std::max<std::size_t>(long_symbol_length(), 1);
  }

  std::string_view _text;
  std::size_t _position = 0;
  TokenKind _previous = TokenKind::SYMBOL;
};

std::vector<Token> tokens_of(std::string_view text) {
  std::vector<Token> tokens;
  Scanner scanner(text);
  while (!scanner.at_end()) {
    tokens.push_back(scanner.next());
  }
  return tokens;
}

template <std::size_t Count>
bool contains(const std::array<std::string_view, Count>& words,
              std::string_view word) {
  return std::ranges::find(words, word) != words.end();
}

bool is_upper(char character) { return 'A' <= character && character <= 'Z'; }

// The words of compiler extensions, for example "__int64" and
// "__attribute__", are reserved for the implementation.
bool is_reserved(const Token& token) {
  const std::string_view word = token.text;
  return token.kind == TokenKind::WORD &&
         (word.starts_with("__") ||
          (word.size() > 1 && word[0] == '_' && is_upper(word[1])));
}

bool is_name(const Token& token) {
  return token.kind == TokenKind::WORD && !contains(KEYWORDS, token.text) &&
         !is_reserved(token);
}

bool is_group(const Token& token, char opening) {
  return token.kind == TokenKind::GROUP && token.text.starts_with(opening);
}

// As in "int value __attribute__((unused))".
bool ends_with_an_extension(Tokens tokens) {
  return tokens.size() >= 2 && is_group(tokens.back(), '(') &&
         is_reserved(tokens[tokens.size() - 2]);
}

// Array bounds, attributes and extensions after the name.
Tokens without_suffixes(Tokens tokens) {
  while (!tokens.empty()) {
    if (is_group(tokens.back(), '[')) {
      tokens = tokens.first(tokens.size() - 1);
    } else if (ends_with_an_extension(tokens)) {
      tokens = tokens.first(tokens.size() - 2);
    } else {
      break;
    }
  }
  return tokens;
}

// Attributes are also groups with [.
bool is_part_of_a_type(const Token& token) {
  if (token.kind == TokenKind::WORD) {
    return !contains(SPECIFIERS, token.text);
  }
  return token.kind == TokenKind::GROUP && !is_group(token, '[');
}

// The last word of "const Vec3" or "engine::Vec3" is a type.
std::string_view name_at_end(Tokens tokens) {
  if (tokens.empty() || !is_name(tokens.back())) {
    return {};
  }
  const Tokens before = tokens.first(tokens.size() - 1);
  const bool has_type = std::ranges::any_of(before, is_part_of_a_type);
  return has_type && before.back().text != "::" ? tokens.back().text
                                                : std::string_view{};
}

// The name in (*name), (&name), (Type::*name) or (*const name), but not the one
// in (Type* name), which is a parameter of a function.
std::string_view name_after_pointer(std::string_view group) {
  const std::vector<Token> tokens = tokens_of(group.substr(1));
  const auto pointer = std::ranges::find_if(tokens, [](const Token& token) {
    return token.text == "*" || token.text == "&";
  });
  if (pointer != tokens.begin() && std::prev(pointer)->text != "::") {
    return {};
  }
  const auto name = std::find_if(pointer, tokens.end(), is_name);
  return name == tokens.end() ? std::string_view{} : name->text;
}

// A function or a pointer, a reference or an array of functions.
std::string_view name_of_function(Tokens tokens) {
  for (std::size_t index = 1; index < tokens.size(); ++index) {
    if (is_group(tokens[index], '(') && tokens[index - 1].text != "decltype") {
      const std::string_view name = name_after_pointer(tokens[index].text);
      return name.empty() ? name_at_end(tokens.first(index)) : name;
    }
  }
  return {};
}

std::string_view parameter_name(Tokens tokens) {
  const auto result = std::ranges::find(tokens, "->", &Token::text);
  tokens = without_suffixes(
      tokens.first(static_cast<std::size_t>(result - tokens.begin())));
  const std::string_view name = name_at_end(tokens);
  return name.empty() ? name_of_function(tokens) : name;
}

std::vector<std::string_view> names_in(std::string_view parameters) {
  const std::vector<Token> tokens = tokens_of(parameters);
  std::vector<std::string_view> names;
  Tokens rest = tokens;
  while (!rest.empty()) {
    const auto comma = std::ranges::find(rest, ",", &Token::text);
    const auto length = static_cast<std::size_t>(comma - rest.begin());
    names.push_back(parameter_name(rest.first(length)));
    rest = rest.subspan(std::min(length + 1, rest.size()));
  }
  return names;
}

}  // namespace

std::vector<std::string> parameter_names(std::string_view parameters,
                                         std::size_t count) {
  std::vector<std::string_view> found = names_in(parameters);
  if (found.size() != count) {
    found.assign(count, {});
  }
  std::vector<std::string> names;
  names.reserve(count);
  for (const std::string_view name : found) {
    names.push_back(name.empty()
                        ? "argument " + std::to_string(names.size() + 1)
                        : std::string(name));
  }
  return names;
}

}  // namespace sueve::detail
