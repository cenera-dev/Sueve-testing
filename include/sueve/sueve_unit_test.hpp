#ifndef SUEVE_UNIT_TEST_HPP
#define SUEVE_UNIT_TEST_HPP

#include <concepts>
#include <memory>
#include <source_location>
#include <type_traits>

#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_registry.hpp"
#include "sueve/sueve_core_test_case.hpp"

namespace sueve {

class Test;

namespace detail {

SUEVE_API void run_test(Test& test);

}  // namespace detail

class Test {
 public:
  virtual ~Test() = default;
  Test(const Test&) = delete;
  Test& operator=(const Test&) = delete;

 protected:
  Test() = default;
  virtual void set_up() {}
  virtual void tear_down() {}

 private:
  virtual void sueve_detail_body() = 0;

  friend void detail::run_test(Test& test);
};

namespace detail {

// The parameter of the next fixture that the run constructs.
template <typename T>
const T*& next_param() {
  static const T* param = nullptr;
  return param;
}

// Writes the reason to the standard error stream and ends the process with the
// exit code 3, as abort() does with MSVC, but without a dialog.
[[noreturn]] SUEVE_API void stop_without_param() noexcept;

}  // namespace detail

template <typename T>
class TestWithParam : public Test {
  static_assert(std::is_object_v<T> && std::is_same_v<T, std::remove_cv_t<T>>,
                "the parameter type must be an object type without const or "
                "volatile");

 public:
  using ParamType = T;

  // Only a fixture that TEST_P makes has a value. Another fixture ends the
  // process.
  const T& get_param() const {
    if (_param == nullptr) {
      detail::stop_without_param();
    }
    return *_param;
  }

 protected:
  TestWithParam() : _param(detail::next_param<T>()) {}

 private:
  const T* _param;
};

namespace detail {

template <typename Fixture>
concept param_fixture = requires {
  typename Fixture::ParamType;
} && std::derived_from<Fixture, TestWithParam<typename Fixture::ParamType>>;

template <std::derived_from<Test> Fixture>
void run_new_test_object() {
  const auto test = std::make_unique<Fixture>();
  ::sueve::detail::run_test(*test);
}

template <std::derived_from<Test> Fixture>
void run_test_object() {
  static_assert(!param_fixture<Fixture>,
                "a fixture with a parameter needs TEST_P, not TEST_F");
  ::sueve::detail::run_new_test_object<Fixture>();
}

// How TEST and TEST_F run and register a test case.
class PlainTestCase {
 public:
  template <std::derived_from<Test> TestClass>
  static void run_test_case() {
    ::sueve::detail::run_test_object<TestClass>();
  }
  static bool register_test_case(const TestCase& test_case) {
    return ::sueve::register_test(test_case);
  }
};

struct SuiteHookNames {
  int set_up_test_suite = 0;
  int tear_down_test_suite = 0;
};

// A name that is also in the fixture is ambiguous here. The compiler checks
// this before access and overloads, so private and overloaded hooks are found.
template <std::derived_from<Test> Fixture>
class SuiteHookNameProbe : public Fixture, public SuiteHookNames {};

template <std::derived_from<Test> Fixture>
constexpr bool names_set_up_hook() {
  return !requires { &SuiteHookNameProbe<Fixture>::set_up_test_suite; };
}

template <std::derived_from<Test> Fixture>
constexpr bool names_tear_down_hook() {
  return !requires { &SuiteHookNameProbe<Fixture>::tear_down_test_suite; };
}

// Derives from the fixture, so protected suite hooks are found too.
// MSVC with /permissive finds a name in the fixture first, so the parameter has
// a reserved name and each name of a namespace is qualified.
template <std::derived_from<Test> SueveDetailFixture>
class SuiteHookFinder : public SueveDetailFixture {
 public:
  static constexpr ::sueve::SuiteHooks sueve_detail_hooks() {
    return {.set_up = sueve_detail_set_up_hook(),
            .tear_down = sueve_detail_tear_down_hook()};
  }

 private:
  static constexpr ::sueve::HookFn sueve_detail_set_up_hook() {
    if constexpr (::sueve::detail::names_set_up_hook<SueveDetailFixture>()) {
      static_assert(
          requires {
            &SuiteHookFinder::set_up_test_suite;
            ::sueve::HookFn{&SuiteHookFinder::set_up_test_suite};
          },
          "set_up_test_suite() must be one static void function without "
          "parameters, public or protected");
      return &SuiteHookFinder::set_up_test_suite;
    } else {
      return nullptr;
    }
  }

  static constexpr ::sueve::HookFn sueve_detail_tear_down_hook() {
    if constexpr (::sueve::detail::names_tear_down_hook<SueveDetailFixture>()) {
      static_assert(
          requires {
            &SuiteHookFinder::tear_down_test_suite;
            ::sueve::HookFn{&SuiteHookFinder::tear_down_test_suite};
          },
          "tear_down_test_suite() must be one static void function without "
          "parameters, public or protected");
      return &SuiteHookFinder::tear_down_test_suite;
    } else {
      return nullptr;
    }
  }
};

template <std::derived_from<Test> Fixture>
constexpr SuiteHooks suite_hooks_of() {
  return SuiteHookFinder<Fixture>::sueve_detail_hooks();
}

template <std::derived_from<Test> Fixture>
const void* fixture_tag() noexcept {
  // Writable on purpose: the linker can fold identical read-only data
  // (MSVC /OPT:ICF), which would give two fixtures the same address.
  static char tag = 0;
  return &tag;
}

// A const or volatile alias gives the same base class.
template <std::derived_from<Test> Fixture>
const void* fixture_id_of() noexcept {
  return ::sueve::detail::fixture_tag<std::remove_cv_t<Fixture>>();
}

}  // namespace detail

}  // namespace sueve

// A name that is also a macro stays as written only as an operand of # or ##.
#define SUEVE_TEST(suite_name, test_name)                              \
  SUEVE_DETAIL_TEST(suite_name##_##test_name##_SueveTest, #suite_name, \
                    #test_name, ::sueve::Test, ::sueve::detail::PlainTestCase)
#define SUEVE_TEST_F(fixture, test_name)                                     \
  SUEVE_DETAIL_TEST(fixture##_##test_name##_SueveTest, #fixture, #test_name, \
                    fixture, ::sueve::detail::PlainTestCase)

// type is the test class. way is the class with run_test_case<type>() and
// register_test_case(TestCase).
#define SUEVE_DETAIL_TEST(type, suite_text, test_text, base, way)    \
  /* NOLINTNEXTLINE(bugprone-macro-parentheses) */                   \
  class type final : public base {                                   \
   public:                                                           \
    static void sueve_detail_run_case() {                            \
      way::template run_test_case<type>();                           \
    }                                                                \
                                                                     \
   private:                                                          \
    static_assert(sizeof(suite_text) > 1, "empty suite name");       \
    static_assert(sizeof(test_text) > 1, "empty test name");         \
    void sueve_detail_body() override;                               \
    /* NOLINTNEXTLINE(bugprone-throwing-static-initialization) */    \
    static inline const bool _sueve_detail_registered =              \
        way::register_test_case(                                     \
            {.kind = ::sueve::Kind::UNIT,                            \
             .suite = (suite_text),                                  \
             .name = (test_text),                                    \
             .location = ::std::source_location::current(),          \
             .run = &sueve_detail_run_case,                          \
             .suite_hooks = ::sueve::detail::suite_hooks_of<base>(), \
             .fixture_id = ::sueve::detail::fixture_id_of<base>()}); \
  };                                                                 \
  void type::sueve_detail_body()

#ifndef SUEVE_NO_SHORT_MACROS
// Not aliases on purpose: forwarding would expand a name that is also a macro,
// and an object-like alias would also replace TEST where no ( follows it.
#define TEST(suite_name, test_name)                                    \
  SUEVE_DETAIL_TEST(suite_name##_##test_name##_SueveTest, #suite_name, \
                    #test_name, ::sueve::Test, ::sueve::detail::PlainTestCase)
#define TEST_F(fixture, test_name)                                           \
  SUEVE_DETAIL_TEST(fixture##_##test_name##_SueveTest, #fixture, #test_name, \
                    fixture, ::sueve::detail::PlainTestCase)
#endif

#endif  // SUEVE_UNIT_TEST_HPP
