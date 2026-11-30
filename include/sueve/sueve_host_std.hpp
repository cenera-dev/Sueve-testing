#ifndef SUEVE_HOST_STD_HPP
#define SUEVE_HOST_STD_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve {

class SUEVE_API StdOutputSink : public OutputSink {
 public:
  void write(std::string_view text) override;
  void flush() override;
};

class SUEVE_API StdTimer : public Timer {
 public:
  std::int64_t now_ns() const override;
};

class SUEVE_API StdFileSystem : public FileSystem {
 public:
  std::optional<std::string> read(const std::string& path) override;
  bool write(const std::string& path, std::string_view bytes) override;
};

class StdHost : public Host {
 public:
  OutputSink& output() override { return _output; }
  Timer& timer() override { return _timer; }
  LocationStyle default_location_style() const override {
    return LocationStyle::GCC;
  }
  FileSystem* file_system() override { return &_file_system; }

 private:
  StdOutputSink _output;
  StdTimer _timer;
  StdFileSystem _file_system;
};

}  // namespace sueve

#endif  // SUEVE_HOST_STD_HPP
