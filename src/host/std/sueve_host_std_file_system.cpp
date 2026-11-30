#include "host/sueve_host_std_file_system.hpp"

#include <cstddef>
#include <fstream>
#include <ios>
#include <istream>
#include <locale>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "sueve/sueve_host_std.hpp"

namespace sueve {

namespace {

// The global locale of the program could convert the bytes.
template <typename Stream>
void open_binary(Stream& stream, const std::string& path) {
  stream.imbue(std::locale::classic());
  // A C string ends at the first null character, so it names another file.
  if (path.find('\0') == std::string::npos) {
    stream.open(path.c_str(), std::ios::binary);
  }
}

// Negative for a file without an end position, for example a pipe.
std::streamoff end_position(std::istream& stream) {
  stream.seekg(0, std::ios::end);
  const std::streamoff end = stream.tellg();
  stream.clear();
  stream.seekg(0, std::ios::beg);
  stream.clear();
  return end;
}

std::optional<std::string> read_chunks(std::istream& stream,
                                       std::size_t max_size) {
  std::string bytes;
  std::string chunk(detail::FILE_CHUNK_SIZE, '\0');
  while (stream.good()) {
    stream.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
    const auto count = static_cast<std::size_t>(stream.gcount());
    if (count > max_size - bytes.size()) {
      return std::nullopt;
    }
    bytes.append(chunk, 0, count);
  }
  return bytes;
}

}  // namespace

std::optional<std::string> detail::read_file(const std::string& path,
                                             std::size_t max_size) {
  std::ifstream stream;
  open_binary(stream, path);
  if (!stream.is_open()) {
    return std::nullopt;
  }
  return read_stream(stream, max_size);
}

std::optional<std::string> detail::read_stream(std::istream& stream,
                                               std::size_t max_size) {
  const std::streamoff end = end_position(stream);
  if (std::cmp_greater(end, max_size)) {
    return std::nullopt;
  }
  std::optional<std::string> bytes = read_chunks(stream, max_size);
  // The MSVC library reports a read error as the end of the file.
  if (stream.bad() || (bytes && std::cmp_less(bytes->size(), end))) {
    return std::nullopt;
  }
  return bytes;
}

std::optional<std::string> StdFileSystem::read(const std::string& path) {
  return detail::read_file(path, detail::MAX_FILE_SIZE);
}

bool StdFileSystem::write(const std::string& path, std::string_view bytes) {
  std::ofstream stream;
  open_binary(stream, path);
  stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  stream.close();
  return stream.good();
}

}  // namespace sueve
