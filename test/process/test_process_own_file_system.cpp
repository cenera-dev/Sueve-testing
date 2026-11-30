#include <cstdio>
#include <optional>
#include <string>
#include <string_view>

#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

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
    if (_checks_second_write) {
      EXPECT_LT(_write_count, 2) << "in the second write";
    }
    return true;
  }

  void check_second_write() { _checks_second_write = true; }

 private:
  bool _checks_second_write = false;
  int _write_count = 0;
};

class OwnHost final : public sueve::Host {
 public:
  sueve::OutputSink& output() override {
    return sueve::default_host().output();
  }
  sueve::Timer& timer() override { return sueve::default_host().timer(); }
  PrintingFileSystem* file_system() override { return &_file_system; }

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

int run_with_own_file_system(bool checks_second_write) {
  if (checks_second_write) {
    own_host().file_system()->check_second_write();
  }
  return sueve::run_all({.results_path = "results.json"}, own_host());
}
