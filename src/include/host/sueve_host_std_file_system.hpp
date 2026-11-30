#ifndef SUEVE_HOST_STD_FILE_SYSTEM_HPP
#define SUEVE_HOST_STD_FILE_SYSTEM_HPP

#include <cstddef>
#include <iosfwd>
#include <optional>
#include <string>

namespace sueve::detail {

inline constexpr std::size_t FILE_CHUNK_SIZE = std::size_t{64} * 1024;
inline constexpr std::size_t MAX_FILE_SIZE = std::size_t{256} * 1024 * 1024;

std::optional<std::string> read_file(const std::string& path,
                                     std::size_t max_size);
std::optional<std::string> read_stream(std::istream& stream,
                                       std::size_t max_size);

}  // namespace sueve::detail

#endif  // SUEVE_HOST_STD_FILE_SYSTEM_HPP
