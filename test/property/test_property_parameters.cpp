#include <string>
#include <string_view>
#include <vector>

#include "property/sueve_property_parameters.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::parameter_names;
using Names = std::vector<std::string>;

constexpr const char* NOT_FOUND = "argument 1";

std::string name_in(std::string_view parameter) {
  return parameter_names(parameter, 1).front();
}

TEST(PropertyParametersTest, TheNameIsTheLastWord) {
  EXPECT_EQ(name_in("int count"), "count");
  EXPECT_EQ(name_in("engine::Vec3 v"), "v");
  EXPECT_EQ(name_in("::Vec3 v"), "v");
  EXPECT_EQ(name_in("const engine::Vec3& v"), "v");
  EXPECT_EQ(name_in("const engine::Vec3 &v"), "v");
  EXPECT_EQ(name_in("Vec3 const & v"), "v");
  EXPECT_EQ(name_in("struct Vec3 v"), "v");
  EXPECT_EQ(name_in("unsigned long long v"), "v");
  EXPECT_EQ(name_in(" \tint\n  v\r\n"), "v");
  EXPECT_EQ(name_in("int const_value"), "const_value");
}

TEST(PropertyParametersTest, ACommaSplitsTheParameters) {
  EXPECT_EQ(parameter_names("int a,float b , bool c", 3),
            (Names{"a", "b", "c"}));
}

TEST(PropertyParametersTest, ACommaInBracketsSplitsNothing) {
  EXPECT_EQ(parameter_names("std::pair<int, bool> a, int b", 2),
            (Names{"a", "b"}));
  EXPECT_EQ(
      parameter_names("std::map<int, std::pair<A, B>> a, std::tuple<> b", 2),
      (Names{"a", "b"}));
  EXPECT_EQ(parameter_names("Sized<f(1, 2)> a, Sized<g{1, 2}> b", 2),
            (Names{"a", "b"}));
}

TEST(PropertyParametersTest, InOtherBracketsASmallerSignIsNoBracket) {
  EXPECT_EQ(parameter_names("Sized<(1 < 2)> a, Sized<(1 > 2)> b", 2),
            (Names{"a", "b"}));
  EXPECT_EQ(parameter_names("Sized<f[1 < 2]> a, Sized<f{1 < 2}> b", 2),
            (Names{"a", "b"}));
}

TEST(PropertyParametersTest, AComparisonOrAShiftInATemplateIsNoBracket) {
  EXPECT_EQ(parameter_names("std::array<bool, 1 << 1> shifted, int after", 2),
            (Names{"shifted", "after"}));
  EXPECT_EQ(parameter_names("Sized<1 <= 2> a, Sized<2 < 3> b, int c", 3),
            (Names{"a", "b", "c"}));
  EXPECT_EQ(parameter_names("Sized<(1) < 2> a, Sized<N<<1> b, int c", 3),
            (Names{"a", "b", "c"}));
  EXPECT_EQ(parameter_names("Sized<1 <=> 2 == 0> a, int b", 2),
            (Names{"a", "b"}));
}

TEST(PropertyParametersTest, ALiteralHasNoBracketsAndNoCommas) {
  EXPECT_EQ(parameter_names("Text<'<', ','> a, int b", 2), (Names{"a", "b"}));
  EXPECT_EQ(parameter_names("Text<\"(,\\\"<\"> a, int b", 2),
            (Names{"a", "b"}));
  EXPECT_EQ(parameter_names("Text<'\\''> a, int b", 2), (Names{"a", "b"}));
  EXPECT_EQ(parameter_names("Sized<1'000> a, Sized<0xA'B> b", 2),
            (Names{"a", "b"}));
  EXPECT_EQ(parameter_names("Text<u8'<'> a, int b", 2), (Names{"a", "b"}));
}

TEST(PropertyParametersTest, AttributesAreNoNames) {
  EXPECT_EQ(name_in("[[maybe_unused]] int v"), "v");
  EXPECT_EQ(name_in("[[a, b(\")\")]] int v"), "v");
  EXPECT_EQ(name_in("int v [[maybe_unused]]"), "v");
  EXPECT_EQ(name_in("[[maybe_unused]] Vec3"), NOT_FOUND);
}

TEST(PropertyParametersTest, AnExtensionAfterTheNameIsNoName) {
  EXPECT_EQ(name_in("int value __attribute__((unused))"), "value");
  EXPECT_EQ(name_in("int value __attribute__((unused)) __attribute__((a))"),
            "value");
  EXPECT_EQ(name_in("int value __declspec(align(16))"), "value");
  EXPECT_EQ(name_in("int __attribute__((unused))"), NOT_FOUND);
  EXPECT_EQ(parameter_names("int a __attribute__((unused)), int b", 2),
            (Names{"a", "b"}));
}

TEST(PropertyParametersTest, FunctionTypes) {
  EXPECT_EQ(name_in("std::function<void(int, A)> f"), "f");
  EXPECT_EQ(name_in("Vec3 (*f)(int, A)"), "f");
  EXPECT_EQ(name_in("Vec3 (*const f)(int)"), "f");
  EXPECT_EQ(name_in("const Vec3 (&f)(int)"), "f");
  EXPECT_EQ(name_in("Vec3 (World::*f)(int) const noexcept"), "f");
  EXPECT_EQ(name_in("Vec3 f(int, A)"), "f");
  EXPECT_EQ(name_in("Vec3 f(A* a)"), "f");
  EXPECT_EQ(name_in("auto (*f)(int) -> const Vec3"), "f");
  EXPECT_EQ(name_in("Vec3 (*f[2])(int)"), "f");
}

TEST(PropertyParametersTest, AFunctionTypeCanHaveNoName) {
  EXPECT_EQ(name_in("Vec3 (*)(int)"), NOT_FOUND);
  EXPECT_EQ(name_in("Vec3 (World::*)(int)"), NOT_FOUND);
  EXPECT_EQ(name_in("Vec3(int)"), NOT_FOUND);
  EXPECT_EQ(name_in("Vec3(A* a)"), NOT_FOUND);
  EXPECT_EQ(name_in("void(int)"), NOT_FOUND);
}

TEST(PropertyParametersTest, Decltype) {
  EXPECT_EQ(name_in("decltype(*pointer) v"), "v");
  EXPECT_EQ(name_in("const decltype(*pointer)& v"), "v");
  EXPECT_EQ(name_in("const decltype(*pointer)&"), NOT_FOUND);
}

TEST(PropertyParametersTest, AnArrayHasItsNameBeforeTheBrackets) {
  EXPECT_EQ(name_in("int v[3]"), "v");
  EXPECT_EQ(name_in("int (&v)[3]"), "v");
}

TEST(PropertyParametersTest, ATypeIsNoName) {
  EXPECT_EQ(name_in("int"), NOT_FOUND);
  EXPECT_EQ(name_in("unsigned int"), NOT_FOUND);
  EXPECT_EQ(name_in("Vec3"), NOT_FOUND);
  EXPECT_EQ(name_in("const Vec3"), NOT_FOUND);
  EXPECT_EQ(name_in("Vec3 const"), NOT_FOUND);
  EXPECT_EQ(name_in("const Vec3&"), NOT_FOUND);
  EXPECT_EQ(name_in("struct Vec3"), NOT_FOUND);
  EXPECT_EQ(name_in("engine::Vec3"), NOT_FOUND);
  EXPECT_EQ(name_in("::Vec3"), NOT_FOUND);
  EXPECT_EQ(name_in("std::vector<int>"), NOT_FOUND);
  EXPECT_EQ(name_in("Outer<int>::Inner"), NOT_FOUND);
}

TEST(PropertyParametersTest, AWordOfTheImplementationIsNoName) {
  EXPECT_EQ(name_in("unsigned __int64"), NOT_FOUND);
  EXPECT_EQ(name_in("unsigned _Reserved"), NOT_FOUND);
  EXPECT_EQ(name_in("unsigned __int64 value"), "value");
  EXPECT_EQ(name_in("__int64 value"), "value");
  EXPECT_EQ(name_in("int _lower"), "_lower");
  EXPECT_EQ(parameter_names("int a, unsigned _Reserved", 2),
            (Names{"a", "argument 2"}));
}

TEST(PropertyParametersTest, TheOtherParametersKeepTheirNames) {
  EXPECT_EQ(parameter_names("int a, Vec3, int c", 3),
            (Names{"a", "argument 2", "c"}));
}

TEST(PropertyParametersTest, AMacroInTheTextStaysAsWritten) {
  EXPECT_EQ(parameter_names("VECTOR_TYPE a, MACRO(x, y) b", 2),
            (Names{"a", "b"}));
}

TEST(PropertyParametersTest, AnotherNumberOfParametersGivesNoNames) {
  EXPECT_EQ(parameter_names("ALL_PARAMETERS", 2),
            (Names{"argument 1", "argument 2"}));
  EXPECT_EQ(parameter_names("int a, int b", 1), Names{"argument 1"});
  EXPECT_EQ(parameter_names("", 2), (Names{"argument 1", "argument 2"}));
  EXPECT_EQ(parameter_names("int a", 0), Names{});
}

TEST(PropertyParametersTest, OtherCharactersOfANameStayAsTheyAre) {
  EXPECT_EQ(name_in("int gr\xc3\xb6\xc3\x9f"
                    "e"),
            "gr\xc3\xb6\xc3\x9f"
            "e");
  EXPECT_EQ(name_in("int a$b"), "a$b");
  EXPECT_EQ(name_in("int _1"), "_1");
}

// No real parameter list, but each must end.
TEST(PropertyParametersTest, OpenBracketsAndLiteralsEnd) {
  for (const std::string_view text :
       {"a <", "a (", "a [", "a {", "a '", "a \"", "a \"\\", "a )", "a >", ",",
        "a ->", "(", "a (*", "::", "\\"}) {
    EXPECT_EQ(parameter_names(text, 5).size(), 5U) << text;
  }
}

}  // namespace
