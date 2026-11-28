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
  bool supports_color() const override { return _supports_color; }

 private:
  bool _supports_color;
};

class WindowsHost : public Host {
 public:
  OutputSink& output() override { return _output; }
  Timer& timer() override { return _timer; }
  LocationStyle default_location_style() const override {
    return LocationStyle::MSVC;
  }

 private:
  WindowsOutputSink _output;
  StdTimer _timer;
};

}  // namespace sueve

#endif  // SUEVE_HOST_WINDOWS_HPP
