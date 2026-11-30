#ifndef TEST_HOST_TEMPORARY_FILE_HPP
#define TEST_HOST_TEMPORARY_FILE_HPP

#include <cstdio>
#include <fstream>
#include <ios>
#include <sstream>
#include <string>
#include <string_view>

#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

namespace sueve_test {

inline constexpr std::string_view FILE_PREFIX = SUEVE_TEST_FILE_PREFIX;

inline std::string file_path(std::string_view name) {
  return std::string(FILE_PREFIX).append(name);
}

inline std::string folder_path() {
  return std::string(FILE_PREFIX.substr(0, FILE_PREFIX.rfind('/')));
}

class TemporaryFile final {
 public:
  explicit TemporaryFile(std::string_view name) : _path(file_path(name)) {
    remove();
  }
  ~TemporaryFile() { remove(); }
  TemporaryFile(const TemporaryFile&) = delete;
  TemporaryFile& operator=(const TemporaryFile&) = delete;

  const std::string& path() const { return _path; }

  bool exists() const {
    return std::ifstream(_path.c_str(), std::ios::binary).is_open();
  }

  std::string bytes() const {
    const std::ifstream stream(_path.c_str(), std::ios::binary);
    std::ostringstream text;
    text << stream.rdbuf();
    return text.str();
  }

  void set_bytes(std::string_view bytes) const {
    std::ofstream stream(_path.c_str(), std::ios::binary);
    stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  }

 private:
  void remove() const { std::remove(_path.c_str()); }

  std::string _path;
};

inline void expect_std_file_system(sueve::FileSystem* file_system) {
  ASSERT_NE(file_system, nullptr);
  const TemporaryFile file("host.txt");
  EXPECT_FALSE(file_system->read(file.path()).has_value());
  EXPECT_TRUE(file_system->write(file.path(), "text\n"));
  EXPECT_EQ(file.bytes(), "text\n");
  EXPECT_EQ(file_system->read(file.path()), "text\n");
}

}  // namespace sueve_test

#endif  // TEST_HOST_TEMPORARY_FILE_HPP
