#include <cstddef>
#include <string>

#include "host/sueve_host_std_file_system.hpp"
#include "host/test_host_temporary_file.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve::detail::read_file;
using sueve_test::TemporaryFile;

static_assert(sueve::detail::MAX_FILE_SIZE == 268'435'456);

TEST(FileLimitTest, OnlyAFileThatIsLargerThanTheMaximumIsAnError) {
  constexpr std::size_t chunk_size = sueve::detail::FILE_CHUNK_SIZE;
  const TemporaryFile file("limit.bin");
  for (const std::size_t size :
       {std::size_t{1}, std::size_t{1000}, chunk_size - 1, chunk_size,
        chunk_size + 1, 2 * chunk_size, (2 * chunk_size) + 1}) {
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

}  // namespace
