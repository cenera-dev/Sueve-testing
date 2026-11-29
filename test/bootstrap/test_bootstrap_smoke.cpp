#include <cmath>
#include <ostream>
#include <string>

#include "sueve/sueve_unit.hpp"

namespace {

struct IsBetween {
  int low = 0;
  int high = 0;

  bool matches(int value) const { return low <= value && value <= high; }
  void describe(std::ostream& os) const {
    os << "is between " << low << " and " << high;
  }
};

struct Position {
  int x = 0;
  int y = 0;

  bool operator==(const Position&) const = default;
};

void print_to(const Position& position, std::ostream& os) {
  os << '(' << position.x << ", " << position.y << ')';
}

void expect_passing_comparisons() {
  const int count = 2;
  EXPECT_TRUE(count == 2);
  EXPECT_FALSE(count == 3);
  EXPECT_EQ(count, 2);
  EXPECT_NE(count, 3);
  EXPECT_LT(count, 3);
  EXPECT_LE(count, 2);
  EXPECT_GT(count, 1);
  EXPECT_GE(count, 2);
}

void expect_passing_text_and_numbers() {
  const std::string name = "sueve";
  EXPECT_STREQ(name.c_str(), "sueve");
  EXPECT_STRNE("sueve", "other");
  EXPECT_FLOAT_EQ(std::nextafter(1.0F, 2.0F), 1.0F);
  EXPECT_DOUBLE_EQ(0.1 + 0.2, 0.3);
  EXPECT_NEAR(1.0, 1.25, 0.5);
}

void assert_resource_is_loaded() {
  const bool loaded = false;
  ASSERT_TRUE(loaded) << "in the helper";
  ADD_FAILURE() << "must never be reached";
}

struct FixtureCalls {
  int suite_set_up = 0;
  int set_up = 0;
  int body = 0;
  int tear_down = 0;
};

class SmokeFixture : public sueve::Test {
 public:
  static void set_up_test_suite() { ++_calls.suite_set_up; }

  static void tear_down_test_suite() {
    EXPECT_EQ(_calls.suite_set_up, 1);
    EXPECT_EQ(_calls.set_up, 1);
    EXPECT_EQ(_calls.body, 1);
    EXPECT_EQ(_calls.tear_down, 1);
    _calls = {};
  }

 protected:
  void set_up() override {
    EXPECT_EQ(_calls.suite_set_up, 1);
    ++_calls.set_up;
  }

  void tear_down() override {
    EXPECT_EQ(_calls.body, 1);
    ++_calls.tear_down;
  }

  static void record_body_call() {
    EXPECT_EQ(_calls.set_up, 1);
    EXPECT_EQ(_calls.tear_down, 0);
    ++_calls.body;
  }

 private:
  static inline FixtureCalls _calls;
};

}  // namespace

TEST(Smoke, Passes) {
  expect_passing_comparisons();
  expect_passing_text_and_numbers();
  const IsBetween is_small{.low = 0, .high = 10};
  EXPECT_THAT(5, is_small);
  EXPECT_NO_FATAL_FAILURE(expect_passing_comparisons());
}

TEST(Smoke, ExpectContinues) {
  const int count = 2;
  EXPECT_EQ(count, 3) << "first failure, count = " << count;
  EXPECT_EQ(4, count) << "second failure, count = " << count;
}

TEST(Smoke, AssertStops) {
  const bool ready = false;
  ASSERT_TRUE(ready);
  ADD_FAILURE() << "must never be reached";
}

TEST(Smoke, Skips) { SKIP("reason"); }

TEST(Smoke, FloatAndStrings) {
  const float length = 1.5F;
  EXPECT_FLOAT_EQ(length, 1.0F);
  const double ratio = 1.5;
  EXPECT_NEAR(ratio, 2.0, 0.25);
  const char* const name = "sueve";
  EXPECT_STREQ(name, "other");
}

TEST(Smoke, CustomPrint) {
  const Position actual{.x = 1, .y = 2};
  const Position expected{.x = 3, .y = 4};
  EXPECT_EQ(actual, expected);
}

TEST(Smoke, HelperFatal) {
  ASSERT_NO_FATAL_FAILURE(assert_resource_is_loaded());
  ADD_FAILURE() << "must never be reached";
}

TEST_F(SmokeFixture, SetUpAndTearDown) { record_body_call(); }
