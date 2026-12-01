#ifndef TEST_BENCH_BASELINE_HOST_HPP
#define TEST_BENCH_BASELINE_HOST_HPP

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve_test {

// Files in memory, and one line for each call, for example "read a.json".
class MemoryFileSystem final : public sueve::FileSystem {
 public:
  std::optional<std::string> read(const std::string& path) override {
    _calls.push_back("read " + path);
    const auto found = _files.find(path);
    return found == _files.end() ? std::nullopt : std::optional(found->second);
  }

  bool write(const std::string& path, std::string_view bytes) override {
    _calls.push_back("write " + path);
    _files[path] = bytes;
    return !_write_fails;
  }

  void set_file(const std::string& path, const std::string& bytes) {
    _files[path] = bytes;
  }
  void fail_writes() { _write_fails = true; }

  std::string file(const std::string& path) const {
    const auto found = _files.find(path);
    return found == _files.end() ? std::string() : found->second;
  }
  const std::vector<std::string>& calls() const { return _calls; }

 private:
  std::map<std::string, std::string> _files;
  std::vector<std::string> _calls;
  bool _write_fails = false;
};

class MemoryHost final : public sueve::Host {
 public:
  FakeSink& output() override { return _sink; }
  FakeTimer& timer() override { return _timer; }
  MemoryFileSystem* file_system() override {
    _on_file_system();
    return _has_file_system ? &_file_system : nullptr;
  }

  MemoryFileSystem& files() { return _file_system; }
  const std::string& text() const { return _sink.text(); }
  void remove_file_system() { _has_file_system = false; }
  void set_on_file_system(void (*action)()) { _on_file_system = action; }

 private:
  FakeSink _sink;
  FakeTimer _timer;
  MemoryFileSystem _file_system;
  bool _has_file_system = true;
  void (*_on_file_system)() = [] {};
};

}  // namespace sueve_test

#endif  // TEST_BENCH_BASELINE_HOST_HPP
