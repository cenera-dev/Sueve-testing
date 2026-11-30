#include <cstdint>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>

#include "host/test_host_temporary_file.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_host_std.hpp"
#include "sueve/sueve_host_windows.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

static_assert(!std::is_copy_constructible_v<sueve::WindowsOutputSink>);
static_assert(!std::is_copy_assignable_v<sueve::WindowsOutputSink>);
static_assert(!std::is_move_constructible_v<sueve::WindowsOutputSink>);
static_assert(!std::is_move_assignable_v<sueve::WindowsOutputSink>);

// Only a WindowsOutputSink member makes the host not copyable. This shows the
// type of the sink also in a pipe, where it finds no color support.
static_assert(!std::is_copy_constructible_v<sueve::WindowsHost>);

// The console reporter also writes to std::cout, so the capture contains no
// assertion.
std::string written_text(sueve::OutputSink& sink, std::string_view text) {
  const std::ostringstream captured;
  std::streambuf* const previous = std::cout.rdbuf(captured.rdbuf());
  sink.write(text);
  std::cout.rdbuf(previous);
  return captured.str();
}

// A WindowsOutputSink finds color support only in a console. In a pipe, the
// color support does not show the type of the sink.
void expect_windows_output_sink(sueve::OutputSink& sink) {
  const sueve::WindowsOutputSink expected;
  EXPECT_EQ(written_text(sink, "text"), "text");
  EXPECT_EQ(sink.supports_color(), expected.supports_color());
}

void expect_std_timer(const sueve::Timer& timer) {
  const sueve::StdTimer expected;
  const std::int64_t before = expected.now_ns();
  const std::int64_t now = timer.now_ns();
  const std::int64_t after = expected.now_ns();
  EXPECT_LE(before, now);
  EXPECT_LE(now, after);
}

TEST(WindowsOutputSinkTest, WritesToCout) {
  sueve::WindowsOutputSink sink;
  EXPECT_EQ(written_text(sink, "text"), "text");
}

TEST(WindowsHostTest, OutputIsOneWindowsOutputSink) {
  sueve::WindowsHost host;
  EXPECT_EQ(&host.output(), &host.output());
  expect_windows_output_sink(host.output());
}

TEST(WindowsHostTest, TimerIsOneStdTimer) {
  sueve::WindowsHost host;
  EXPECT_EQ(&host.timer(), &host.timer());
  expect_std_timer(host.timer());
}

TEST(WindowsHostTest, FileSystemIsOneStdFileSystem) {
  sueve::WindowsHost host;
  EXPECT_EQ(host.file_system(), host.file_system());
  sueve_test::expect_std_file_system(host.file_system());
}

TEST(WindowsHostTest, EachHostHasItsOwnParts) {
  sueve::WindowsHost first;
  sueve::WindowsHost second;
  EXPECT_NE(&first.output(), &second.output());
  EXPECT_NE(&first.timer(), &second.timer());
  EXPECT_NE(first.file_system(), second.file_system());
}

TEST(WindowsHostTest, LocationStyleIsMsvc) {
  const sueve::WindowsHost host;
  const sueve::Host& base = host;
  EXPECT_EQ(base.default_location_style(), sueve::LocationStyle::MSVC);
}

TEST(WindowsDefaultHostTest, BehavesAsAWindowsHost) {
  sueve::Host& host = sueve::default_host();
  expect_windows_output_sink(host.output());
  expect_std_timer(host.timer());
  EXPECT_EQ(host.default_location_style(), sueve::LocationStyle::MSVC);
}

}  // namespace
