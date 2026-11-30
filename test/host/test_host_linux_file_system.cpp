#include <fstream>
#include <string>

#include "host/test_host_temporary_file.hpp"
#include "sueve/sueve_host_std.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

TEST(LinuxFileSystemTest, AWriteThatFailsInTheCloseIsAnError) {
  ASSERT_EQ(std::ifstream("/dev/full").get(), 0);
  sueve::StdFileSystem file_system;
  EXPECT_TRUE(file_system.write("/dev/full", ""));
  EXPECT_FALSE(file_system.write("/dev/full", "text"));
}

TEST(LinuxFileSystemTest, AReadErrorIsAnErrorAlsoWithoutAnEndPosition) {
  ASSERT_TRUE(std::ifstream("/proc/self/mem").is_open());
  sueve::StdFileSystem file_system;
  EXPECT_FALSE(file_system.read("/proc/self/mem").has_value());
}

// The end position of this file is one page, but it has only a few bytes.
TEST(LinuxFileSystemTest, AFileShorterThanItsEndPositionIsAnError) {
  ASSERT_GT(std::ifstream("/sys/class/net/lo/mtu").get(), 0);
  sueve::StdFileSystem file_system;
  EXPECT_FALSE(file_system.read("/sys/class/net/lo/mtu").has_value());
}

TEST(LinuxFileSystemTest, AFileWithoutAnEndPositionIsReadCompletely) {
  sueve::StdFileSystem file_system;
  const std::string status = file_system.read("/proc/self/status").value_or("");
  EXPECT_NE(status.find("Name:"), std::string::npos);
}

TEST(LinuxFileSystemTest, APathThatIsNotUtf8IsAUsualPath) {
  const sueve_test::TemporaryFile file("\xff\xfe.txt");
  sueve::StdFileSystem file_system;
  EXPECT_TRUE(file_system.write(file.path(), "text"));
  EXPECT_EQ(file_system.read(file.path()), "text");
}

}  // namespace
