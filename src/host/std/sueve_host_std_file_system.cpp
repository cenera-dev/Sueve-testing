#include <cstddef>
#include <fstream>
#include <ios>
#include <locale>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "sueve/sueve_host_std.hpp"

namespace sueve {

namespace {

constexpr std::size_t CHUNK_SIZE = std::size_t{64} * 1024;

// The global locale of the program could convert the bytes.
template <typename Stream>
void open_binary(Stream& stream, const std::string& path) {
  stream.imbue(std::locale::classic());
  stream.open(path.c_str(), std::ios::binary);
}

// Negative for a file without an end position, for example a pipe.
std::streamoff end_position(std::ifstream& stream) {
  stream.seekg(0, std::ios::end);
  const std::streamoff end = stream.tellg();
  stream.clear();
  stream.seekg(0, std::ios::beg);
  stream.clear();
  return end;
}

std::string read_chunks(std::ifstream& stream) {
  std::string bytes;
  std::string chunk(CHUNK_SIZE, '\0');
  while (stream.good()) {
    stream.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
    bytes.append(chunk, 0, static_cast<std::size_t>(stream.gcount()));
  }
  return bytes;
}

}  // namespace

std::optional<std::string> StdFileSystem::read(const std::string& path) {
  std::ifstream stream;
  open_binary(stream, path);
  if (!stream.is_open()) {
    return std::nullopt;
  }
  const std::streamoff end = end_position(stream);
  std::string bytes = read_chunks(stream);
  // The MSVC library reports a read error as the end of the file.
  if (stream.bad() || std::cmp_less(bytes.size(), end)) {
    return std::nullopt;
  }
  return bytes;
}

bool StdFileSystem::write(const std::string& path, std::string_view bytes) {
  std::ofstream stream;
  open_binary(stream, path);
  stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  stream.close();
  return stream.good();
}

}  // namespace sueve
