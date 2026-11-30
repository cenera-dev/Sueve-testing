#include <algorithm>
#include <array>
#include <cstddef>
#include <ios>
#include <istream>
#include <optional>
#include <streambuf>
#include <string>

#include "host/sueve_host_std_file_system.hpp"
#include "host/test_host_temporary_file.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::read_file;
using sueve::detail::read_stream;
using sueve_test::TemporaryFile;

static_assert(sueve::detail::MAX_FILE_SIZE == 268'435'456);

constexpr std::size_t CHUNK_SIZE = sueve::detail::FILE_CHUNK_SIZE;
constexpr std::array<std::size_t, 7> SIZES = {1,
                                              1000,
                                              CHUNK_SIZE - 1,
                                              CHUNK_SIZE,
                                              CHUNK_SIZE + 1,
                                              2 * CHUNK_SIZE,
                                              (2 * CHUNK_SIZE) + 1};
constexpr std::streamoff NO_END_POSITION = -1;

struct FakeFile {
  std::size_t size = 0;
  std::streamoff end_position = NO_END_POSITION;
};

class FakeFileBuffer final : public std::streambuf {
 public:
  explicit FakeFileBuffer(const FakeFile& file)
      : _end_position(file.end_position),
        _remaining(static_cast<std::streamsize>(file.size)) {}

  bool is_read() const { return _is_read; }

 protected:
  pos_type seekoff(off_type /*offset*/, std::ios::seekdir /*direction*/,
                   std::ios::openmode /*mode*/) override {
    return {_end_position};
  }

  std::streamsize xsgetn(char* bytes, std::streamsize count) override {
    _is_read = true;
    const std::streamsize read_count = std::min(count, _remaining);
    std::fill_n(bytes, read_count, 'x');
    _remaining -= read_count;
    return read_count;
  }

 private:
  std::streamoff _end_position;
  std::streamsize _remaining;
  bool _is_read = false;
};

std::optional<std::string> read_fake(const FakeFile& file,
                                     std::size_t max_size) {
  FakeFileBuffer buffer(file);
  std::istream stream(&buffer);
  return read_stream(stream, max_size);
}

TEST(FileLimitTest, OnlyAFileThatIsLargerThanTheMaximumIsAnError) {
  const TemporaryFile file("limit.bin");
  for (const std::size_t size : SIZES) {
    const std::string bytes(size, 'x');
    file.set_bytes(bytes);
    EXPECT_FALSE(read_file(file.path(), size - 1).has_value()) << size;
    EXPECT_TRUE(read_file(file.path(), size) == bytes) << size;
    EXPECT_TRUE(read_file(file.path(), size + 1) == bytes) << size;
  }
}

TEST(FileLimitTest, AnEmptyFileIsNotLargerThanAMaximumOfZero) {
  const TemporaryFile file("limit_empty.bin");
  file.set_bytes("");
  EXPECT_EQ(read_file(file.path(), 0), "");
}

TEST(FileLimitTest, AnEndPositionAboveTheMaximumIsAnErrorBeforeTheRead) {
  for (const std::size_t size : SIZES) {
    const auto end_position = static_cast<std::streamoff>(size);
    FakeFileBuffer buffer({.size = size, .end_position = end_position});
    std::istream stream(&buffer);
    EXPECT_FALSE(read_stream(stream, size - 1).has_value()) << size;
    EXPECT_FALSE(buffer.is_read()) << size;
    EXPECT_TRUE(read_stream(stream, size) == std::string(size, 'x')) << size;
    EXPECT_TRUE(buffer.is_read()) << size;
  }
}

TEST(FileLimitTest, AFileWithoutAnEndPositionHasTheMaximum) {
  for (const std::size_t size : SIZES) {
    const FakeFile file = {.size = size, .end_position = NO_END_POSITION};
    EXPECT_FALSE(read_fake(file, size - 1).has_value()) << size;
    EXPECT_TRUE(read_fake(file, size) == std::string(size, 'x')) << size;
  }
}

TEST(FileLimitTest, AFileThatGrowsAfterItsEndPositionHasTheMaximum) {
  for (const std::size_t size : SIZES) {
    const auto end_position = static_cast<std::streamoff>(size - 1);
    const FakeFile file = {.size = size, .end_position = end_position};
    EXPECT_FALSE(read_fake(file, size - 1).has_value()) << size;
    EXPECT_TRUE(read_fake(file, size) == std::string(size, 'x')) << size;
  }
}

}  // namespace
