#include <chrono>
#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>

#include "host/test_host_temporary_file.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_host_std.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using std::string_view_literals::operator""sv;

class CountingBuffer final : public std::stringbuf {
 public:
  int sync_count() const { return _sync_count; }

 protected:
  int sync() override {
    ++_sync_count;
    return std::stringbuf::sync();
  }

 private:
  int _sync_count = 0;
};

struct CapturedCout {
  std::string text;
  int flush_count = 0;
};

// The console reporter also writes to std::cout, so the action makes no
// assertion.
template <typename Action>
CapturedCout capture_cout(const Action& action) {
  CountingBuffer buffer;
  std::streambuf* const previous = std::cout.rdbuf(&buffer);
  action();
  std::cout.rdbuf(previous);
  return {.text = buffer.str(), .flush_count = buffer.sync_count()};
}

std::string written_text(sueve::OutputSink& sink, std::string_view text) {
  return capture_cout([&] { sink.write(text); }).text;
}

void expect_flush_only(sueve::OutputSink& sink) {
  const CapturedCout captured = capture_cout([&] { sink.flush(); });
  EXPECT_GE(captured.flush_count, 1);
  EXPECT_EQ(captured.text, "");
}

std::int64_t steady_clock_ns() {
  const auto since_epoch = std::chrono::steady_clock::now().time_since_epoch();
  return std::chrono::nanoseconds(since_epoch).count();
}

void expect_steady_clock(const sueve::Timer& timer) {
  const std::int64_t before = steady_clock_ns();
  const std::int64_t now = timer.now_ns();
  const std::int64_t after = steady_clock_ns();
  EXPECT_LE(before, now);
  EXPECT_LE(now, after);
}

TEST(StdOutputSinkTest, WritesTheTextWithoutChanges) {
  sueve::StdOutputSink sink;
  EXPECT_EQ(written_text(sink, "two\nlines\r\n\t"), "two\nlines\r\n\t");
  EXPECT_EQ(written_text(sink, "\x1b[32m\xc3\xa9\xff"), "\x1b[32m\xc3\xa9\xff");
  EXPECT_EQ(written_text(sink, "a\0b\0"sv), "a\0b\0"sv);
  EXPECT_EQ(written_text(sink, std::string_view()), "");
}

TEST(StdOutputSinkTest, WritesOnlyTheGivenPartOfAText) {
  sueve::StdOutputSink sink;
  EXPECT_EQ(written_text(sink, "0123456789"sv.substr(2, 3)), "234");
}

TEST(StdOutputSinkTest, WritesTheTextsInOrder) {
  sueve::StdOutputSink sink;
  const std::string text = capture_cout([&] {
                             sink.write("first ");
                             sink.write("second");
                           }).text;
  EXPECT_EQ(text, "first second");
}

TEST(StdOutputSinkTest, IgnoresTheFieldWidthOfCout) {
  sueve::StdOutputSink sink;
  const std::streamsize previous = std::cout.width(20);
  const std::string text = written_text(sink, "text");
  std::cout.width(previous);
  EXPECT_EQ(text, "text");
}

TEST(StdOutputSinkTest, FlushFlushesCout) {
  sueve::StdOutputSink sink;
  expect_flush_only(sink);
}

TEST(StdOutputSinkTest, SupportsNoColor) {
  const sueve::StdOutputSink sink;
  const sueve::OutputSink& base = sink;
  EXPECT_FALSE(base.supports_color());
}

TEST(StdTimerTest, GivesTheSteadyClockInNanoseconds) {
  expect_steady_clock(sueve::StdTimer());
}

TEST(StdTimerTest, NeverDecreases) {
  constexpr int readings = 10000;
  const sueve::StdTimer timer;
  int decreases = 0;
  std::int64_t previous = timer.now_ns();
  for (int i = 0; i < readings; ++i) {
    const std::int64_t now = timer.now_ns();
    if (now < previous) {
      ++decreases;
    }
    previous = now;
  }
  EXPECT_EQ(decreases, 0);
}

TEST(StdHostTest, OutputIsOneStdOutputSink) {
  sueve::StdHost host;
  EXPECT_EQ(&host.output(), &host.output());
  EXPECT_EQ(written_text(host.output(), "text"), "text");
  expect_flush_only(host.output());
  EXPECT_FALSE(host.output().supports_color());
}

TEST(StdHostTest, TimerIsOneStdTimer) {
  sueve::StdHost host;
  EXPECT_EQ(&host.timer(), &host.timer());
  expect_steady_clock(host.timer());
}

TEST(StdHostTest, FileSystemIsOneStdFileSystem) {
  sueve::StdHost host;
  EXPECT_EQ(host.file_system(), host.file_system());
  sueve_test::expect_std_file_system(host.file_system());
}

TEST(StdHostTest, EachHostHasItsOwnParts) {
  sueve::StdHost first;
  sueve::StdHost second;
  EXPECT_NE(&first.output(), &second.output());
  EXPECT_NE(&first.timer(), &second.timer());
  EXPECT_NE(first.file_system(), second.file_system());
}

TEST(StdHostTest, LocationStyleIsGcc) {
  const sueve::StdHost host;
  const sueve::Host& base = host;
  EXPECT_EQ(base.default_location_style(), sueve::LocationStyle::GCC);
}

TEST(DefaultHostTest, IsOneObject) {
  EXPECT_EQ(&sueve::default_host(), &sueve::default_host());
}

TEST(DefaultHostTest, WritesToCout) {
  EXPECT_EQ(written_text(sueve::default_host().output(), "text"), "text");
}

TEST(DefaultHostTest, FlushesCout) {
  expect_flush_only(sueve::default_host().output());
}

TEST(DefaultHostTest, HasTheSteadyClock) {
  expect_steady_clock(sueve::default_host().timer());
}

TEST(DefaultHostTest, HasTheStdFileSystem) {
  sueve_test::expect_std_file_system(sueve::default_host().file_system());
}

}  // namespace
