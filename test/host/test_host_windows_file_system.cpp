#include <clocale>
#include <string>

#include "host/test_host_temporary_file.hpp"
#include "sueve/sueve_host_std.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

class Utf8Locale final {
 public:
  Utf8Locale() : _previous(std::setlocale(LC_ALL, nullptr)) {
    _is_set = std::setlocale(LC_ALL, ".UTF8") != nullptr;
  }
  ~Utf8Locale() { std::setlocale(LC_ALL, _previous.c_str()); }
  Utf8Locale(const Utf8Locale&) = delete;
  Utf8Locale& operator=(const Utf8Locale&) = delete;

  bool is_set() const { return _is_set; }

 private:
  std::string _previous;
  bool _is_set = false;
};

TEST(WindowsFileSystemTest, APathThatCannotConvertIsAnError) {
  const Utf8Locale locale;
  ASSERT_TRUE(locale.is_set());
  const sueve_test::TemporaryFile file("\xff\xfe.txt");
  sueve::StdFileSystem file_system;
  EXPECT_FALSE(file_system.read(file.path()).has_value());
  EXPECT_FALSE(file_system.write(file.path(), "text"));
}

}  // namespace
