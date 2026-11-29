#include <string_view>

#include "sueve/sueve_core_export.hpp"

#define SUEVE_TEST_STRING(...) std::string_view(#__VA_ARGS__)
#define SUEVE_TEST_EXPANDED(...) SUEVE_TEST_STRING(__VA_ARGS__)

namespace {

constexpr bool USES_DECLSPEC = SUEVE_TEST_USES_DECLSPEC != 0;
constexpr bool IS_SHARED = SUEVE_TEST_IS_SHARED != 0;

constexpr std::string_view NO_TEXT;
constexpr auto VISIBILITY =
    SUEVE_TEST_EXPANDED(__attribute__((visibility("default"))));
constexpr auto EXPORT_TEXT =
    USES_DECLSPEC ? SUEVE_TEST_EXPANDED(__declspec(dllexport)) : VISIBILITY;
constexpr auto IMPORT_TEXT =
    USES_DECLSPEC ? SUEVE_TEST_EXPANDED(__declspec(dllimport)) : VISIBILITY;

consteval bool is_same(std::string_view actual, std::string_view expected) {
  return actual == expected;
}

static_assert(is_same(SUEVE_TEST_EXPANDED(SUEVE_API),
                      IS_SHARED ? IMPORT_TEXT : NO_TEXT),
              "wrong SUEVE_API in a project that links sueve");

// COMPILE_ERROR OTHER_TEXT: wrong SUEVE_API without a shared build
#ifdef OTHER_TEXT
constexpr auto EXPECTED_STATIC_TEXT = EXPORT_TEXT;
#else
constexpr auto EXPECTED_STATIC_TEXT = NO_TEXT;
#endif

}  // namespace

#undef SUEVE_CORE_EXPORT_HPP
#undef SUEVE_API
#undef SUEVE_DLL
#undef SUEVE_BUILDING_DLL
#include "sueve/sueve_core_export.hpp"
static_assert(is_same(SUEVE_TEST_EXPANDED(SUEVE_API), EXPECTED_STATIC_TEXT),
              "wrong SUEVE_API without a shared build");

#undef SUEVE_CORE_EXPORT_HPP
#undef SUEVE_API
#define SUEVE_DLL
#include "sueve/sueve_core_export.hpp"
static_assert(is_same(SUEVE_TEST_EXPANDED(SUEVE_API), IMPORT_TEXT),
              "wrong SUEVE_API with SUEVE_DLL");

#undef SUEVE_CORE_EXPORT_HPP
#undef SUEVE_API
#define SUEVE_BUILDING_DLL
#include "sueve/sueve_core_export.hpp"
static_assert(is_same(SUEVE_TEST_EXPANDED(SUEVE_API), EXPORT_TEXT),
              "wrong SUEVE_API in the shared build");

#undef SUEVE_CORE_EXPORT_HPP
#undef SUEVE_API
#undef SUEVE_DLL
#include "sueve/sueve_core_export.hpp"
static_assert(is_same(SUEVE_TEST_EXPANDED(SUEVE_API), EXPORT_TEXT),
              "wrong SUEVE_API with SUEVE_BUILDING_DLL only");
