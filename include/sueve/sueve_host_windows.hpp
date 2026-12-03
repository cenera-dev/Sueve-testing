#ifndef SUEVE_HOST_WINDOWS_HPP
#define SUEVE_HOST_WINDOWS_HPP

#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_host_std.hpp"

namespace sueve {

class SUEVE_API WindowsOutputSink : public StdOutputSink {
 public:
  WindowsOutputSink();
  ~WindowsOutputSink() override;
  WindowsOutputSink(const WindowsOutputSink&) = delete;
  WindowsOutputSink& operator=(const WindowsOutputSink&) = delete;
  WindowsOutputSink(WindowsOutputSink&&) = delete;
  WindowsOutputSink& operator=(WindowsOutputSink&&) = delete;

  bool supports_color() const override { return _supports_color; }

 private:
  bool _supports_color;
  unsigned int _previous_code_page;
};

class SUEVE_API WindowsHost : public Host {
 public:
  OutputSink& output() override { return _output; }
  Timer& timer() override { return _timer; }
  LocationStyle default_location_style() const override {
    return LocationStyle::MSVC;
  }
  FileSystem* file_system() override { return &_file_system; }
  void break_into_debugger() override;

 private:
  WindowsOutputSink _output;
  StdTimer _timer;
  StdFileSystem _file_system;
};

}  // namespace sueve

#endif  // SUEVE_HOST_WINDOWS_HPP
