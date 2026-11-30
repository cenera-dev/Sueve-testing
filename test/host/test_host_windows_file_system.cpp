#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/locking.h>
#include <sys/stat.h>

#include <clocale>
#include <cstdio>
#include <string>

#include "host/test_host_temporary_file.hpp"
#include "sueve/sueve_host_std.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve_test::TemporaryFile;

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

// Other file handles can open the file, but they get an error at this byte.
class LockedByte final {
 public:
  LockedByte(const std::string& path, int position) {
    _sopen_s(&_handle, path.c_str(), _O_RDWR | _O_BINARY, _SH_DENYNO,
             _S_IREAD | _S_IWRITE);
    _is_locked = _handle >= 0 &&
                 _lseek(_handle, position, SEEK_SET) == position &&
                 _locking(_handle, _LK_NBLCK, 1) == 0;
  }
  ~LockedByte() {
    if (_is_locked) {
      _locking(_handle, _LK_UNLCK, 1);
    }
    if (_handle >= 0) {
      _close(_handle);
    }
  }
  LockedByte(const LockedByte&) = delete;
  LockedByte& operator=(const LockedByte&) = delete;

  bool is_locked() const { return _is_locked; }

 private:
  int _handle = -1;
  bool _is_locked = false;
};

TEST(WindowsFileSystemTest, APartialReadIsAnError) {
  constexpr int size = 10000;
  const TemporaryFile file("locked_read.bin");
  file.set_bytes(std::string(size, 'x'));
  sueve::StdFileSystem file_system;
  {
    const LockedByte locked(file.path(), size - 1);
    ASSERT_TRUE(locked.is_locked());
    ASSERT_TRUE(file.exists());
    EXPECT_FALSE(file_system.read(file.path()).has_value());
  }
  EXPECT_TRUE(file_system.read(file.path()).has_value());
}

TEST(WindowsFileSystemTest, AWriteThatFailsInTheCloseIsAnError) {
  const TemporaryFile file("locked_write.bin");
  file.set_bytes("");
  sueve::StdFileSystem file_system;
  {
    const LockedByte locked(file.path(), 2);
    ASSERT_TRUE(locked.is_locked());
    EXPECT_TRUE(file_system.write(file.path(), ""));
    EXPECT_FALSE(file_system.write(file.path(), "text"));
  }
  EXPECT_TRUE(file_system.write(file.path(), "text"));
}

TEST(WindowsFileSystemTest, AFileThatAnotherHandleOwnsIsAnError) {
  const TemporaryFile file("exclusive.txt");
  file.set_bytes("text");
  int handle = -1;
  _sopen_s(&handle, file.path().c_str(), _O_RDWR, _SH_DENYRW, _S_IREAD);
  ASSERT_GE(handle, 0);
  sueve::StdFileSystem file_system;
  EXPECT_FALSE(file_system.read(file.path()).has_value());
  EXPECT_FALSE(file_system.write(file.path(), "other"));
  _close(handle);
  EXPECT_EQ(file.bytes(), "text");
}

TEST(WindowsFileSystemTest, APathThatCannotConvertIsAnError) {
  const Utf8Locale locale;
  ASSERT_TRUE(locale.is_set());
  const TemporaryFile file("\xff\xfe.txt");
  sueve::StdFileSystem file_system;
  EXPECT_FALSE(file_system.read(file.path()).has_value());
  EXPECT_FALSE(file_system.write(file.path(), "text"));
}

}  // namespace
