#ifndef TEST_REPORT_FAKE_FILE_SYSTEM_HPP
#define TEST_REPORT_FAKE_FILE_SYSTEM_HPP

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/test_core_fake_host.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve_test {

struct FileWrite {
  std::string path;
  std::string bytes;
};

// Keeps each write. A full disk keeps only the first bytes of a write.
class FakeFileSystem final : public sueve::FileSystem {
 public:
  std::optional<std::string> read(const std::string& /*path*/) override {
    return std::nullopt;
  }

  bool write(const std::string& path, std::string_view bytes) override {
    _writes.push_back(
        {.path = path, .bytes = std::string(bytes.substr(0, _disk_size))});
    const bool fits = bytes.size() <= _disk_size;
    return fits && _writes.size() != _failing_write;
  }

  const std::vector<FileWrite>& writes() const { return _writes; }

  // The first write has the number 1.
  void fail_write(std::size_t number) { _failing_write = number; }
  void set_disk_size(std::size_t size) { _disk_size = size; }

 private:
  std::vector<FileWrite> _writes;
  std::size_t _failing_write = 0;
  std::size_t _disk_size = std::string_view::npos;
};

class FileHost final : public sueve::Host {
 public:
  FakeSink& output() override { return _sink; }
  FakeTimer& timer() override { return _timer; }
  FakeFileSystem* file_system() override {
    _on_file_system();
    return _has_file_system ? &_file_system : nullptr;
  }

  FakeFileSystem& files() { return _file_system; }
  const std::string& text() const { return _sink.text(); }
  void remove_file_system() { _has_file_system = false; }
  void set_on_file_system(void (*action)()) { _on_file_system = action; }

 private:
  FakeSink _sink;
  FakeTimer _timer;
  FakeFileSystem _file_system;
  bool _has_file_system = true;
  void (*_on_file_system)() = [] {};
};

}  // namespace sueve_test

#endif  // TEST_REPORT_FAKE_FILE_SYSTEM_HPP
