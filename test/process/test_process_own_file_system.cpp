#include <cstdio>
#include <optional>
#include <string>
#include <string_view>

#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

std::string_view failing_call;
std::string_view refused_write;

void report_if_failing(std::string_view call) {
  EXPECT_NE(call, failing_call) << "in " << call;
}

// With a shared sueve, the DLL calls these functions of the executable.
class PrintingFileSystem final : public sueve::FileSystem {
 public:
  std::optional<std::string> read(const std::string& /*path*/) override {
    return std::nullopt;
  }

  bool write(const std::string& path, std::string_view bytes) override {
    const std::string line = path + ": " + std::string(bytes);
    std::puts(line.c_str());
    ++_write_count;
    const std::string_view call =
        _write_count == 1 ? "first_write" : "second_write";
    report_if_failing(call);
    return call != refused_write;
  }

 private:
  int _write_count = 0;
};

class OwnHost final : public sueve::Host {
 public:
  sueve::OutputSink& output() override {
    return sueve::default_host().output();
  }
  sueve::Timer& timer() override { return sueve::default_host().timer(); }
  PrintingFileSystem* file_system() override {
    report_if_failing("file_system");
    return &_file_system;
  }

 private:
  PrintingFileSystem _file_system;
};

OwnHost& own_host() {
  static OwnHost host;
  return host;
}

}  // namespace

TEST(ProcessTest, Passes) { SUCCEED(); }

TEST(ProcessNestedTest, StartsANestedRun) {
  EXPECT_EQ(sueve::run_all(
                {.filter = "ProcessTest.Passes", .results_path = "nested.json"},
                own_host()),
            0);
}

int run_with_own_file_system(const char* call_that_fails,
                             const char* write_that_is_refused) {
  failing_call = call_that_fails;
  refused_write = write_that_is_refused;
  return sueve::run_all({.results_path = "results.json"}, own_host());
}
