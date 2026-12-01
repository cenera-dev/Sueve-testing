#include <array>
#include <cstdio>
#include <optional>
#include <string>
#include <string_view>

#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

void print_line(const std::string& line) { std::puts(line.c_str()); }

class FailingSink final : public sueve::OutputSink {
 public:
  void write(std::string_view text) override {
    if (text.find("GATE FAILED") != std::string_view::npos) {
      ADD_FAILURE() << "in the sink";
    }
  }
};

class PrintingFileSystem final : public sueve::FileSystem {
 public:
  std::optional<std::string> read(const std::string& /*path*/) override {
    return std::nullopt;
  }

  bool write(const std::string& /*path*/, std::string_view bytes) override {
    print_line("file: " + std::string(bytes));
    return true;
  }
};

class GateHost final : public sueve::Host {
 public:
  sueve::OutputSink& output() override { return _sink; }
  sueve::Timer& timer() override { return sueve::default_host().timer(); }
  PrintingFileSystem* file_system() override { return &_file_system; }

 private:
  FailingSink _sink;
  PrintingFileSystem _file_system;
};

class FailurePrinter final : public sueve::Reporter {
 public:
  void on_run_level_failure(const sueve::Failure& failure) override {
    print_line("event: " + failure.message);
  }
};

}  // namespace

TEST(ProcessTest, Passes) { EXPECT_EQ(1, 1); }

// A failure that the first run does not send would fail the second run.
void run_with_a_failing_sink(bool writes_results) {
  GateHost host;
  FailurePrinter printer;
  const std::array<sueve::Reporter*, 1> reporters{&printer};
  sueve::RunConfig no_match{.filter = "None.*", .strict = true};
  if (writes_results) {
    no_match.results_path = "results.json";
  }
  const int first = sueve::run_all(no_match, host, reporters);
  const int second = sueve::run_all({.strict = true}, host, reporters);
  print_line("exit codes: " + std::to_string(first) + " " +
             std::to_string(second));
}
