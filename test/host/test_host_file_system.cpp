#include <cstddef>
#include <cwchar>
#include <locale>
#include <optional>
#include <string>
#include <string_view>

#include "host/test_host_temporary_file.hpp"
#include "sueve/sueve_host_std.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using sueve_test::folder_path;
using sueve_test::TemporaryFile;
using std::string_literals::operator""s;
using std::string_view_literals::operator""sv;

constexpr std::string_view SPECIAL_BYTES = "a\r\nb\n\rc\x1a\0\xff\xc3\xa9\n"sv;

std::string pattern(std::size_t size) {
  constexpr std::size_t prime = 251;
  std::string bytes;
  bytes.reserve(size);
  for (std::size_t i = 0; i < size; ++i) {
    bytes += static_cast<char>(i % prime);
  }
  return bytes;
}

class ReplacingCodecvt final : public std::codecvt<char, char, std::mbstate_t> {
 protected:
  result do_out(state_type& /*state*/, const char* from, const char* from_end,
                const char*& from_next, char* to, char* to_end,
                char*& to_next) const override {
    return replace(from, from_end, from_next, to, to_end, to_next);
  }
  result do_in(state_type& /*state*/, const char* from, const char* from_end,
               const char*& from_next, char* to, char* to_end,
               char*& to_next) const override {
    return replace(from, from_end, from_next, to, to_end, to_next);
  }
  int do_encoding() const noexcept override { return 1; }
  bool do_always_noconv() const noexcept override { return false; }

 private:
  static result replace(const char* from, const char* from_end,
                        const char*& from_next, char* to, const char* to_end,
                        char*& to_next) {
    while (from != from_end && to != to_end) {
      *to++ = 'x';
      ++from;
    }
    from_next = from;
    to_next = to;
    return from == from_end ? ok : partial;
  }
};

class ReplacingGlobalLocale final {
 public:
  ReplacingGlobalLocale()
      : _previous(std::locale::global(
            std::locale(std::locale::classic(), new ReplacingCodecvt))) {}
  ~ReplacingGlobalLocale() { std::locale::global(_previous); }
  ReplacingGlobalLocale(const ReplacingGlobalLocale&) = delete;
  ReplacingGlobalLocale& operator=(const ReplacingGlobalLocale&) = delete;

 private:
  std::locale _previous;
};

TEST(StdFileSystemTest, WritesTheBytesWithoutChanges) {
  const TemporaryFile file("write.bin");
  sueve::StdFileSystem file_system;
  EXPECT_TRUE(file_system.write(file.path(), SPECIAL_BYTES));
  EXPECT_EQ(file.bytes(), SPECIAL_BYTES);
}

TEST(StdFileSystemTest, ReadsTheBytesWithoutChanges) {
  const TemporaryFile file("read.bin");
  file.set_bytes(SPECIAL_BYTES);
  sueve::StdFileSystem file_system;
  EXPECT_EQ(file_system.read(file.path()), SPECIAL_BYTES);
}

TEST(StdFileSystemTest, WritesOnlyTheGivenPartOfAText) {
  const TemporaryFile file("part.txt");
  sueve::StdFileSystem file_system;
  EXPECT_TRUE(file_system.write(file.path(), "0123456789"sv.substr(2, 3)));
  EXPECT_EQ(file.bytes(), "234");
}

TEST(StdFileSystemTest, ReplacesALongerFile) {
  const TemporaryFile file("longer.txt");
  file.set_bytes("a long text");
  sueve::StdFileSystem file_system;
  EXPECT_TRUE(file_system.write(file.path(), "short"));
  EXPECT_EQ(file.bytes(), "short");
}

TEST(StdFileSystemTest, WritesAnEmptyFile) {
  const TemporaryFile file("write_empty.txt");
  file.set_bytes("text");
  sueve::StdFileSystem file_system;
  EXPECT_TRUE(file_system.write(file.path(), std::string_view()));
  EXPECT_TRUE(file.exists());
  EXPECT_EQ(file.bytes(), "");
}

TEST(StdFileSystemTest, AnEmptyFileIsNotAMissingFile) {
  const TemporaryFile file("read_empty.txt");
  sueve::StdFileSystem file_system;
  EXPECT_FALSE(file_system.read(file.path()).has_value());
  file.set_bytes("");
  EXPECT_EQ(file_system.read(file.path()), "");
}

TEST(StdFileSystemTest, AReadMakesNoFile) {
  const TemporaryFile file("missing.txt");
  sueve::StdFileSystem file_system;
  EXPECT_FALSE(file_system.read(file.path()).has_value());
  EXPECT_FALSE(file.exists());
}

TEST(StdFileSystemTest, ReadsAndWritesFilesOfManySizes) {
  constexpr std::size_t chunk_size = std::size_t{64} * 1024;
  constexpr std::size_t large_size = (std::size_t{3} * 1024 * 1024) + 1;
  const TemporaryFile file("size.bin");
  sueve::StdFileSystem file_system;
  for (const std::size_t size : {std::size_t{1}, chunk_size - 1, chunk_size,
                                 chunk_size + 1, 2 * chunk_size, large_size}) {
    const std::string bytes = pattern(size);
    EXPECT_TRUE(file_system.write(file.path(), bytes)) << size;
    EXPECT_TRUE(file.bytes() == bytes) << size;
    EXPECT_TRUE(file_system.read(file.path()) == bytes) << size;
  }
}

TEST(StdFileSystemTest, AFolderIsAnError) {
  sueve::StdFileSystem file_system;
  EXPECT_FALSE(file_system.read(folder_path()).has_value());
  EXPECT_FALSE(file_system.write(folder_path(), "text"));
  EXPECT_FALSE(file_system.read(folder_path() + "/").has_value());
  EXPECT_FALSE(file_system.write(folder_path() + "/", ""));
}

TEST(StdFileSystemTest, AMissingParentFolderIsAnErrorAndIsNotMade) {
  const TemporaryFile in_place_of_folder("missing_folder");
  const TemporaryFile file("missing_folder/file.txt");
  sueve::StdFileSystem file_system;
  EXPECT_FALSE(file_system.read(file.path()).has_value());
  EXPECT_FALSE(file_system.write(file.path(), "text"));
  EXPECT_FALSE(file_system.write(file.path(), ""));
  EXPECT_TRUE(file_system.write(in_place_of_folder.path(), "not a folder"));
}

TEST(StdFileSystemTest, TheGlobalLocaleDoesNotConvertTheBytes) {
  const TemporaryFile file("locale.txt");
  sueve::StdFileSystem file_system;
  bool is_written = false;
  std::optional<std::string> bytes;
  {
    const ReplacingGlobalLocale locale;
    is_written = file_system.write(file.path(), "text");
    bytes = file_system.read(file.path());
  }
  EXPECT_TRUE(is_written);
  EXPECT_EQ(file.bytes(), "text");
  EXPECT_EQ(bytes, "text");
}

TEST(StdFileSystemTest, AnEmptyPathIsAnError) {
  sueve::StdFileSystem file_system;
  EXPECT_FALSE(file_system.read("").has_value());
  EXPECT_FALSE(file_system.write("", "text"));
}

TEST(StdFileSystemTest, AReadWithANullCharacterInThePathIsAnError) {
  const TemporaryFile file("null_read.txt");
  file.set_bytes("text");
  sueve::StdFileSystem file_system;
  EXPECT_FALSE(file_system.read(file.path() + '\0').has_value());
  EXPECT_FALSE(file_system.read(file.path() + "\0.txt"s).has_value());
  EXPECT_FALSE(file_system.read('\0' + file.path()).has_value());
}

TEST(StdFileSystemTest, AWriteWithANullCharacterInThePathMakesNoFile) {
  const TemporaryFile file("null_write.txt");
  sueve::StdFileSystem file_system;
  for (const std::string_view bytes : {"text"sv, ""sv}) {
    EXPECT_FALSE(file_system.write(file.path() + '\0', bytes));
    EXPECT_FALSE(file_system.write(file.path() + "\0.txt"s, bytes));
    EXPECT_FALSE(file_system.write('\0' + file.path(), bytes));
  }
  EXPECT_FALSE(file.exists());
}

TEST(StdFileSystemTest, AWriteWithANullCharacterInThePathChangesNoFile) {
  const TemporaryFile file("null_keep.txt");
  file.set_bytes("text");
  sueve::StdFileSystem file_system;
  EXPECT_FALSE(file_system.write(file.path() + "\0.txt"s, "other"));
  EXPECT_EQ(file.bytes(), "text");
}

}  // namespace
