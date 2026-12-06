#include <array>
#include <atomic>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <limits>
#include <list>
#include <map>
#include <optional>
#include <ostream>
#include <ranges>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace printer_test {

struct WithoutPrintTo {
  std::uint8_t value = 7;
};

struct OperatorBeforeHeader {
  std::uint8_t value = 7;
};

}  // namespace printer_test

std::ostream& operator<<(std::ostream& os,
                         const printer_test::OperatorBeforeHeader& /*value*/) {
  return os << "global operator before the header";
}

// Ordinary lookup in the header could find it, because it is declared first.
void print_to(const printer_test::WithoutPrintTo& /*value*/, std::ostream& os) {
  os << "found without argument-dependent lookup";
}

#include "sueve/sueve_core_printer.hpp"
#include "sueve/sueve_unit.hpp"

namespace printer_test {

struct OperatorAfterHeader {
  std::uint8_t value = 7;
};

}  // namespace printer_test

std::ostream& operator<<(std::ostream& os,
                         const printer_test::OperatorAfterHeader& /*value*/) {
  return os << "global operator after the header";
}

namespace {

using sueve::detail::printed_value;

struct Custom {};
void print_to(const Custom& /*value*/, std::ostream& os) { os << "custom"; }

struct CustomStream {};
void print_to(const CustomStream& /*value*/, std::ostream& os) {
  os << "custom";
}
[[maybe_unused]] std::ostream& operator<<(std::ostream& os,
                                          const CustomStream& /*value*/) {
  return os << "stream";
}

enum class CustomEnum : std::uint8_t { VALUE };
void print_to(CustomEnum /*value*/, std::ostream& os) { os << "custom"; }

enum class ReferenceEnum : std::uint8_t { VALUE };
void print_to(const ReferenceEnum& /*value*/, std::ostream& os) {
  os << "custom";
}

struct CustomRange : std::vector<int> {};
void print_to(const CustomRange& /*value*/, std::ostream& os) {
  os << "custom";
}

struct Pointee {};
void print_to(const Pointee* /*value*/, std::ostream& os) { os << "custom"; }

struct Key {};
void print_to(const std::pair<Key, int>& /*value*/, std::ostream& os) {
  os << "custom";
}
void print_to(const std::optional<Key>& /*value*/, std::ostream& os) {
  os << "custom";
}

struct Streamed {};
std::ostream& operator<<(std::ostream& os, const Streamed& /*value*/) {
  return os << "stream";
}
std::ostream& operator<<(std::ostream& os,
                         const std::optional<Streamed>& /*value*/) {
  return os << "streamed optional";
}
std::ostream& operator<<(std::ostream& os,
                         const std::pair<Streamed, int>& /*value*/) {
  return os << "streamed pair";
}

struct StreamedRange : std::vector<int> {};
std::ostream& operator<<(std::ostream& os, const StreamedRange& /*value*/) {
  return os << "streamed range";
}

enum class StreamedEnum : std::uint8_t { VALUE = 3 };
[[maybe_unused]] std::ostream& operator<<(std::ostream& os,
                                          StreamedEnum /*value*/) {
  return os << "stream";
}

struct TextWithOperator : std::atomic<const char*> {
  using std::atomic<const char*>::atomic;
};
std::ostream& operator<<(std::ostream& os, const TextWithOperator& /*text*/) {
  return os << "own operator";
}

enum class ScopedEnum : std::int16_t { NEGATIVE = -500 };
enum class ByteEnum : std::uint8_t { A = 97 };
enum class LargeEnum : std::uint64_t {
  MAX = std::numeric_limits<std::uint64_t>::max()
};

struct TriviallyCopyable {
  std::array<std::uint8_t, 2> bytes;
};

struct NotTriviallyCopyable {
  std::string text;
};

struct WithMember {
  int member;
};

class WithFunction {
 public:
  void call() {}
};

template <typename Literal>
using ArrayOf = std::remove_cvref_t<Literal>;

struct VolatileCustom {};
void print_to(const volatile VolatileCustom& /*value*/, std::ostream& os) {
  os << "custom";
}

struct VolatileStreamed {};
std::ostream& operator<<(std::ostream& os,
                         const volatile VolatileStreamed& /*value*/) {
  return os << "stream";
}

// The standard traits give value_type and difference_type. A void Value
// gives no value_type.
template <typename Value, auto Make>
class IndexIterator : public std::indirectly_readable_traits<Value*>,
                      public std::incrementable_traits<int*> {
 public:
  IndexIterator() = default;
  explicit IndexIterator(int index) : _index(index) {}
  decltype(Make(0)) operator*() const { return Make(_index); }
  IndexIterator& operator++() {
    ++_index;
    return *this;
  }
  void operator++(int) { ++_index; }
  bool operator==(const IndexIterator& other) const {
    return _index == other._index;
  }

 private:
  int _index = 0;
};

template <typename Range>
concept has_value_type =
    requires { typename std::ranges::range_value_t<Range>; };

template <typename Iterator>
class IndexRange {
 public:
  explicit IndexRange(int size) : _size(size) {}
  Iterator begin() const { return Iterator{}; }
  Iterator end() const { return Iterator{_size}; }

 private:
  int _size;
};

struct Row {};

struct RowProxy : Row {};
void print_to(const RowProxy& /*value*/, std::ostream& os) { os << "row"; }

RowProxy make_row_proxy(int /*index*/) { return {}; }

struct LevelProxy : std::integral_constant<int, 1> {};
void print_to(const LevelProxy& /*value*/, std::ostream& os) { os << "level"; }

LevelProxy make_level_proxy(int /*index*/) { return {}; }
int make_number(int index) { return index; }
const char* make_null_text(int /*index*/) { return nullptr; }

template <typename T>
std::string printed_volatile() {
  static volatile T value{};
  return printed_value(value);
}

TEST(PrinterOrderTest, PrintToIsBeforeAllOtherRules) {
  const Pointee* pointer = nullptr;
  EXPECT_EQ(printed_value(Custom{}), "custom");
  EXPECT_EQ(printed_value(CustomStream{}), "custom");
  EXPECT_EQ(printed_value(CustomEnum::VALUE), "custom");
  EXPECT_EQ(printed_value(CustomRange{}), "custom");
  EXPECT_EQ(printed_value(pointer), "custom");
  EXPECT_EQ(printed_value(std::pair(Key{}, 1)), "custom");
  EXPECT_EQ(printed_value(std::optional<Key>()), "custom");
}

TEST(PrinterOrderTest, PrintToNeedsArgumentDependentLookup) {
  EXPECT_EQ(printed_value(printer_test::WithoutPrintTo{}),
            "<1-byte object 07>");
}

TEST(PrinterOrderTest, EnumerationIsBeforeTheStreamOperator) {
  EXPECT_EQ(printed_value(StreamedEnum::VALUE), "3");
}

TEST(PrinterOrderTest, StreamOperatorIsBeforeTheContainerRules) {
  EXPECT_EQ(printed_value(Streamed{}), "stream");
  EXPECT_EQ(printed_value(std::optional<Streamed>()), "streamed optional");
  EXPECT_EQ(printed_value(std::pair(Streamed{}, 1)), "streamed pair");
  EXPECT_EQ(printed_value(StreamedRange{}), "streamed range");
  EXPECT_EQ(printed_value(std::filesystem::path("a")), "\"a\"");
}

TEST(PrinterOrderTest, RangeIsBeforeTheBytesOfTheObject) {
  EXPECT_EQ(printed_value(std::array<int, 2>{1, 2}), "{ 1, 2 }");
}

TEST(PrinterRuleTest, BoolPrintsAsAWord) {
  const volatile bool volatile_value = true;
  EXPECT_EQ(printed_value(true), "true");
  EXPECT_EQ(printed_value(false), "false");
  EXPECT_EQ(printed_value(volatile_value), "true");
}

TEST(PrinterRuleTest, EachCharacterTypePrintsAsACharacter) {
  EXPECT_EQ(printed_value('a'), "'a' (97)");
  EXPECT_EQ(printed_value(u8'a'), "'a' (97)");
  EXPECT_EQ(printed_value(u'a'), "'a' (97)");
  EXPECT_EQ(printed_value(U'a'), "'a' (97)");
  EXPECT_EQ(printed_value(L'a'), "'a' (97)");
}

TEST(PrinterRuleTest, BytesPrintAsNumbers) {
  EXPECT_EQ(printed_value(static_cast<signed char>(-97)), "-97");
  EXPECT_EQ(printed_value(static_cast<unsigned char>(200)), "200");
  EXPECT_EQ(printed_value(std::byte{97}), "97");
}

TEST(PrinterRuleTest, StringTypesPrintInQuotes) {
  std::string text = "text";
  char* const pointer = text.data();
  EXPECT_EQ(printed_value(text), "\"text\"");
  EXPECT_EQ(printed_value(std::string_view(text)), "\"text\"");
  EXPECT_EQ(printed_value(pointer), "\"text\"");
  EXPECT_EQ(printed_value(text.c_str()), "\"text\"");
  EXPECT_EQ(printed_value("text"), "\"text\"");
}

TEST(PrinterRuleTest, NullCStringPrintsNull) {
  const char* const_text = nullptr;
  char* text = nullptr;
  EXPECT_EQ(printed_value(const_text), "NULL");
  EXPECT_EQ(printed_value(text), "NULL");
}

TEST(PrinterRuleTest, CharArrayPrintsToTheFirstNull) {
  EXPECT_EQ(printed_value("ab\0cd"), "\"ab\"");
  EXPECT_EQ(printed_value(""), "\"\"");
}

TEST(PrinterRuleTest, UnterminatedCharArrayPrintsToItsEnd) {
  const ArrayOf<decltype("ab")> text = {'a', 'b', 'c'};
  EXPECT_EQ(printed_value(text), "\"abc\"");
}

TEST(PrinterRuleTest, OtherArraysPrintAsRanges) {
  const volatile ArrayOf<decltype("a")> volatile_text = {'a', '\0'};
  EXPECT_EQ(printed_value(u8"a"), "{ 'a' (97), '\\x00' (0) }");
  EXPECT_EQ(printed_value(u"a"), "{ 'a' (97), '\\x00' (0) }");
  EXPECT_EQ(printed_value(U"a"), "{ 'a' (97), '\\x00' (0) }");
  EXPECT_EQ(printed_value(L"a"), "{ 'a' (97), '\\x00' (0) }");
  EXPECT_EQ(printed_value(volatile_text), "{ 'a' (97), '\\x00' (0) }");
}

template <typename T>
std::string expected_address(T* pointer) {
  std::ostringstream os;
  sueve::detail::print_address(os, std::bit_cast<std::uintptr_t>(pointer));
  return std::move(os).str();
}

TEST(PrinterRuleTest, PointersPrintTheAddress) {
  const int value = 0;
  const std::string address = printed_value(&value);
  const int* const pointer = &value;
  EXPECT_EQ(address, expected_address(&value));
  EXPECT_EQ(printed_value(&pointer), expected_address(&pointer));
  EXPECT_EQ(printed_value(static_cast<const void*>(&value)), address);
  EXPECT_EQ(printed_value(static_cast<const volatile int*>(&value)), address);
}

TEST(PrinterRuleTest, TextOfOtherCharacterTypesPrintsTheAddress) {
  const volatile char volatile_text = 'a';
  const wchar_t wide_text = L'a';
  const unsigned char byte = 97;
  EXPECT_TRUE(printed_value(&volatile_text).starts_with("0x"));
  EXPECT_TRUE(printed_value(&wide_text).starts_with("0x"));
  EXPECT_TRUE(printed_value(&byte).starts_with("0x"));
}

void empty_function() {}

TEST(PrinterRuleTest, FunctionPointerPrintsTheAddress) {
  EXPECT_EQ(printed_value(&empty_function), expected_address(&empty_function));
}

int noexcept_function(int value) noexcept { return value; }

void print_to(CustomEnum (* /*function*/)(), std::ostream& os) {
  os << "custom";
}
CustomEnum function_with_print_to() { return CustomEnum::VALUE; }

TEST(PrinterRuleTest, FunctionPrintsAsAPointer) {
  EXPECT_EQ(printed_value(empty_function), expected_address(&empty_function));
  EXPECT_EQ(printed_value(noexcept_function),
            expected_address(&noexcept_function));
  EXPECT_EQ(printed_value(function_with_print_to), "custom");
}

TEST(PrinterRuleTest, NullPointersPrintNullptr) {
  const int* object = nullptr;
  void (*function)() = nullptr;
  const unsigned char* byte = nullptr;
  EXPECT_EQ(printed_value(nullptr), "(nullptr)");
  EXPECT_EQ(printed_value(object), "(nullptr)");
  EXPECT_EQ(printed_value(function), "(nullptr)");
  EXPECT_EQ(printed_value(byte), "(nullptr)");
}

TEST(PrinterRuleTest, FloatingPointPrintsTheShortestForm) {
  EXPECT_EQ(printed_value(0.1F), "0.1");
  EXPECT_EQ(printed_value(0.1), "0.1");
  EXPECT_EQ(printed_value(0.5L), "0.5");
  EXPECT_EQ(printed_value(1.0), "1");
  EXPECT_EQ(printed_value(-0.0), "-0");
  EXPECT_EQ(printed_value(1e22), "1e+22");
  EXPECT_EQ(printed_value(0.1 + 0.2), "0.30000000000000004");
  EXPECT_EQ(printed_value(16777217.0), "16777217");
  EXPECT_EQ(printed_value(std::numeric_limits<double>::infinity()), "inf");
  EXPECT_EQ(printed_value(std::numeric_limits<float>::max()), "3.4028235e+38");
}

template <std::floating_point T>
T read_value(const char* text, char** end) {
  if constexpr (std::same_as<T, float>) {
    return std::strtof(text, end);
  } else if constexpr (std::same_as<T, double>) {
    return std::strtod(text, end);
  } else {
    return std::strtold(text, end);
  }
}

// The functions of the C library also read other texts.
bool is_plain_decimal(std::string_view text) {
  return !text.starts_with('+') &&
         text.find_first_not_of("0123456789.e+-") == std::string_view::npos;
}

template <std::floating_point T>
bool converts_back(T value) {
  const std::string text = printed_value(value);
  char* end = nullptr;
  return is_plain_decimal(text) && read_value<T>(text.c_str(), &end) == value &&
         end == text.c_str() + text.size();
}

template <std::floating_point T>
bool limits_convert_back(T /*type*/) {
  return converts_back(std::numeric_limits<T>::max()) &&
         converts_back(-std::numeric_limits<T>::min()) &&
         converts_back(std::numeric_limits<T>::denorm_min());
}

TEST(PrinterRuleTest, PrintedFloatingPointConvertsBack) {
  EXPECT_TRUE(converts_back(1.0F / 3));
  EXPECT_TRUE(converts_back(1.0 / 3));
  EXPECT_TRUE(converts_back(1.0L / 3));
  EXPECT_TRUE(limits_convert_back(1.0F));
  EXPECT_TRUE(limits_convert_back(1.0));
  EXPECT_TRUE(limits_convert_back(1.0L));
}

TEST(PrinterRuleTest, EnumerationsPrintTheUnderlyingValue) {
  EXPECT_EQ(printed_value(ScopedEnum::NEGATIVE), "-500");
  EXPECT_EQ(printed_value(ByteEnum::A), "97");
  EXPECT_EQ(printed_value(LargeEnum::MAX), "18446744073709551615");
  EXPECT_EQ(printed_value(std::round_to_nearest), "1");
}

TEST(PrinterRuleTest, NullTextOfAnObjectPrintsNull) {
  EXPECT_EQ(printed_value(std::atomic<const char*>(nullptr)), "NULL");
  EXPECT_EQ(printed_value(std::atomic<char*>(nullptr)), "NULL");
  EXPECT_EQ(printed_value(std::atomic<const signed char*>(nullptr)), "NULL");
  EXPECT_EQ(printed_value(std::atomic<unsigned char*>(nullptr)), "NULL");
}

TEST(PrinterRuleTest, TextOfAnObjectPrintsAsTheOperatorWritesIt) {
  const std::array<signed char, 2> signed_text{'s', '\0'};
  const std::array<unsigned char, 2> unsigned_text{'u', '\0'};
  const std::atomic<const signed char*> signed_object(signed_text.data());
  const std::atomic<const unsigned char*> unsigned_object(unsigned_text.data());
  EXPECT_EQ(printed_value(std::atomic<const char*>("text")), "text");
  EXPECT_EQ(printed_value(signed_object), "s");
  EXPECT_EQ(printed_value(unsigned_object), "u");
}

TEST(PrinterRuleTest, ObjectWithItsOwnOperatorUsesIt) {
  EXPECT_EQ(printed_value(TextWithOperator(nullptr)), "own operator");
  EXPECT_EQ(printed_value(TextWithOperator("text")), "own operator");
}

TEST(PrinterRuleTest, GlobalOperatorMustBeDeclaredBeforeTheHeader) {
  EXPECT_EQ(printed_value(printer_test::OperatorBeforeHeader{}),
            "global operator before the header");
  EXPECT_EQ(printed_value(printer_test::OperatorAfterHeader{}),
            "<1-byte object 07>");
}

TEST(PrinterRuleTest, OptionalPrintsItsValue) {
  const std::optional<std::optional<std::string>> nested("a");
  EXPECT_EQ(printed_value(std::optional<int>()), "(nullopt)");
  EXPECT_EQ(printed_value(std::optional<int>(5)), "5");
  EXPECT_EQ(printed_value(std::optional<std::string>("a")), "\"a\"");
  EXPECT_EQ(printed_value(std::optional<Custom>(Custom{})), "custom");
  EXPECT_EQ(printed_value(nested), "\"a\"");
}

TEST(PrinterRuleTest, NulloptPrintsAsAnEmptyOptional) {
  EXPECT_EQ(printed_value(std::nullopt), "(nullopt)");
  EXPECT_EQ(printed_value(std::pair(std::nullopt, 1)), "((nullopt), 1)");
}

TEST(PrinterRuleTest, PairAndTuplePrintEachElement) {
  EXPECT_EQ(printed_value(std::pair(1, 'a')), "(1, 'a' (97))");
  EXPECT_EQ(printed_value(std::tuple<>()), "()");
  EXPECT_EQ(printed_value(std::tuple(true)), "(true)");
  EXPECT_EQ(printed_value(std::tuple(1, std::string("a"), Custom{})),
            "(1, \"a\", custom)");
}

TEST(PrinterRuleTest, RangePrintsEachElement) {
  EXPECT_EQ(printed_value(std::vector<int>{1}), "{ 1 }");
  EXPECT_EQ(printed_value(std::list<int>{1, 2, 3}), "{ 1, 2, 3 }");
  EXPECT_EQ(printed_value(std::vector<bool>{true, false}), "{ true, false }");
  EXPECT_EQ(printed_value(std::vector<std::string>{"a"}), "{ \"a\" }");
  EXPECT_EQ(printed_value(std::vector<Custom>(2)), "{ custom, custom }");
  EXPECT_EQ(printed_value(std::map<int, char>{{1, 'a'}}), "{ (1, 'a' (97)) }");
  EXPECT_EQ(printed_value(std::vector<std::vector<int>>{{1}, {}}),
            "{ { 1 }, {} }");
  EXPECT_EQ(printed_value(std::wstring(L"a")), "{ 'a' (97) }");
}

TEST(PrinterRuleTest, ProxyElementPrintsAsTheValueTypeOfTheRange) {
  std::vector<bool> bits{true, false};
  const std::ranges::subrange proxies(bits.begin(), bits.end());
  static_assert(std::same_as<std::ranges::range_reference_t<decltype(proxies)>,
                             std::vector<bool>::reference>);
  EXPECT_EQ(printed_value(proxies), "{ true, false }");
}

TEST(PrinterRuleTest, ProxyElementOfAClassValueTypeUsesItsOwnRule) {
  const IndexRange<IndexIterator<Row, make_row_proxy>> rows(2);
  static_assert(std::same_as<std::ranges::range_value_t<decltype(rows)>, Row>);
  EXPECT_EQ(printed_value(rows), "{ row, row }");
}

TEST(PrinterRuleTest, ProxyElementOfAnArithmeticValueTypeKeepsItsPrintTo) {
  const IndexRange<IndexIterator<int, make_level_proxy>> levels(2);
  static_assert(
      std::same_as<std::ranges::range_value_t<decltype(levels)>, int>);
  EXPECT_EQ(printed_value(levels), "{ level, level }");
}

TEST(PrinterRuleTest, NullTextElementOfAStringValueTypePrintsNull) {
  const IndexRange<IndexIterator<std::string, make_null_text>> texts(1);
  EXPECT_EQ(printed_value(texts), "{ NULL }");
}

TEST(PrinterRuleTest, RangeWithoutAValueTypePrintsEachElement) {
  const IndexRange<IndexIterator<void, make_number>> numbers(2);
  static_assert(std::ranges::range<decltype(numbers)>);
  static_assert(!has_value_type<decltype(numbers)>);
  EXPECT_EQ(printed_value(numbers), "{ 0, 1 }");
}

TEST(PrinterRuleTest, EmptyRangePrintsBraces) {
  EXPECT_EQ(printed_value(std::vector<int>()), "{}");
}

TEST(PrinterRuleTest, RangePrintsAMaximumOf32Elements) {
  std::string text = "{ 0";
  for (int i = 1; i < 32; ++i) {
    text += ", " + std::to_string(i);
  }
  EXPECT_EQ(printed_value(std::views::iota(0, 32)), text + " }");
  EXPECT_EQ(printed_value(std::views::iota(0, 33)), text + ", ... }");
  EXPECT_EQ(printed_value(std::views::iota(0)), text + ", ... }");
}

TEST(PrinterRuleTest, OtherObjectsPrintTheirBytes) {
  const TriviallyCopyable object{.bytes = {0x0A, 0x1B}};
  EXPECT_EQ(printed_value(object), "<2-byte object 0A 1B>");
  EXPECT_EQ(printed_value(NotTriviallyCopyable{}), "<unprintable object>");
}

template <typename T>
std::string expected_bytes(const T& value) {
  std::ostringstream os;
  sueve::detail::print_object_bytes(os, std::as_bytes(std::span(&value, 1)));
  return std::move(os).str();
}

TEST(PrinterRuleTest, MonostatePrintsItsByte) {
  const std::monostate value;
  EXPECT_EQ(printed_value(value), expected_bytes(value));
}

TEST(PrinterRuleTest, VolatileObjectPrintsAsUnprintable) {
  const std::string text = "<unprintable object>";
  EXPECT_EQ(printed_volatile<TriviallyCopyable>(), text);
  EXPECT_EQ(printed_volatile<NotTriviallyCopyable>(), text);
  EXPECT_EQ(printed_volatile<Custom>(), text);
  EXPECT_EQ(printed_volatile<Streamed>(), text);
  EXPECT_EQ(printed_volatile<std::string>(), text);
  EXPECT_EQ(printed_volatile<std::optional<int>>(), text);
  EXPECT_EQ((printed_volatile<std::pair<int, int>>()), text);
  EXPECT_EQ(printed_volatile<std::vector<int>>(), text);
  EXPECT_EQ(printed_volatile<int WithMember::*>(), text);
}

TEST(PrinterRuleTest, VolatileObjectUsesItsOwnRule) {
  EXPECT_EQ(printed_volatile<VolatileCustom>(), "custom");
  EXPECT_EQ(printed_volatile<VolatileStreamed>(), "stream");
  EXPECT_EQ(printed_volatile<std::atomic<int>>(), "0");
  EXPECT_EQ(printed_volatile<std::atomic<const char*>>(), "NULL");
}

TEST(PrinterRuleTest, VolatileScalarPrintsAsItsType) {
  EXPECT_EQ(printed_volatile<int>(), "0");
  EXPECT_EQ(printed_volatile<char>(), "'\\x00' (0)");
  EXPECT_EQ(printed_volatile<double>(), "0");
  EXPECT_EQ(printed_volatile<CustomEnum>(), "custom");
  EXPECT_EQ(printed_value(ReferenceEnum::VALUE), "custom");
  EXPECT_EQ(printed_volatile<ReferenceEnum>(), "0");
  EXPECT_EQ(printed_volatile<int*>(), "(nullptr)");
  EXPECT_EQ(printed_volatile<const char*>(), "NULL");
}

TEST(PrinterRuleTest, MemberPointersPrintAsObjects) {
  const std::string size = std::to_string(sizeof(&WithMember::member));
  const std::string call_size = std::to_string(sizeof(&WithFunction::call));
  EXPECT_TRUE(printed_value(&WithMember::member)
                  .starts_with("<" + size + "-byte object "));
  EXPECT_TRUE(printed_value(&WithFunction::call)
                  .starts_with("<" + call_size + "-byte object "));
}

}  // namespace
