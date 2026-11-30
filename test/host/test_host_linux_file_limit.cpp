#include <cstddef>
#include <fstream>
#include <ios>
#include <string>
#include <string_view>

#include "host/sueve_host_std_file_system.hpp"
#include "host/test_host_temporary_file.hpp"
#include "sueve/sueve_host_std.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::MAX_FILE_SIZE;
using sueve::detail::read_file;
using sueve_test::TemporaryFile;
using std::string_view_literals::operator""sv;

// The file system keeps only the last byte on the disk.
void make_sparse_file(const TemporaryFile& file, std::size_t size) {
  std::ofstream stream(file.path(), std::ios::binary);
  stream.seekp(static_cast<std::streamoff>(size - 1));
  stream.put('x');
}

TEST(LinuxFileLimitTest, AFileWithoutAnEndPositionHasTheMaximum) {
  const char* const path = "/proc/self/status";
  constexpr std::size_t small_size = 10;
  std::ifstream stream(path, std::ios::binary);
  ASSERT_FALSE(stream.seekg(0, std::ios::end).good());
  EXPECT_TRUE(read_file(path, MAX_FILE_SIZE).has_value());
  EXPECT_FALSE(read_file(path, small_size).has_value());
}

TEST(LinuxFileLimitTest, StdFileSystemReadsAFileOfTheMaximumSize) {
  const TemporaryFile file("limit_sparse.bin");
  make_sparse_file(file, MAX_FILE_SIZE);
  const std::string bytes =
      sueve::StdFileSystem().read(file.path()).value_or("");
  EXPECT_EQ(bytes.size(), MAX_FILE_SIZE);
  EXPECT_TRUE(bytes.ends_with("\0x"sv));
}

TEST(LinuxFileLimitTest, StdFileSystemReadsNoLargerFile) {
  const TemporaryFile file("limit_sparse.bin");
  make_sparse_file(file, MAX_FILE_SIZE + 1);
  ASSERT_TRUE(file.exists());
  EXPECT_FALSE(sueve::StdFileSystem().read(file.path()).has_value());
}

}  // namespace
