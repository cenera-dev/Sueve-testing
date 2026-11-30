#include <cstddef>
#include <fstream>
#include <ios>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "sueve/sueve_host_std.hpp"

namespace sueve {

namespace {

constexpr std::size_t CHUNK_SIZE = std::size_t{64} * 1024;

std::string read_chunks(std::ifstream& stream) {
  std::string bytes;
  std::string chunk(CHUNK_SIZE, '\0');
  while (stream.good()) {
    stream.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
    bytes.append(chunk, 0, static_cast<std::size_t>(stream.gcount()));
  }
  return bytes;
}

// The MSVC library reports a read error as the end of the file. A pipe has no
// end position, so only a larger position is an error.
bool ends_after(std::ifstream& stream, std::size_t size) {
  stream.clear();
  stream.seekg(0, std::ios::end);
  const std::streamoff end = stream.tellg();
  return std::cmp_greater(end, size);
}

}  // namespace

std::optional<std::string> StdFileSystem::read(const std::string& path) {
  std::ifstream stream(path.c_str(), std::ios::binary);
  if (!stream.is_open()) {
    return std::nullopt;
  }
  std::string bytes = read_chunks(stream);
  if (stream.bad() || ends_after(stream, bytes.size())) {
    return std::nullopt;
  }
  return bytes;
}

bool StdFileSystem::write(const std::string& path, std::string_view bytes) {
  std::ofstream stream(path.c_str(), std::ios::binary);
  stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  stream.close();
  return stream.good();
}

}  // namespace sueve
