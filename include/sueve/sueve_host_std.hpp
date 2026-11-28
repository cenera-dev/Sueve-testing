#ifndef SUEVE_HOST_STD_HPP
#define SUEVE_HOST_STD_HPP

#include <cstdint>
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

class StdHost : public Host {
 public:
  OutputSink& output() override { return _output; }
  Timer& timer() override { return _timer; }
  LocationStyle default_location_style() const override {
    return LocationStyle::GCC;
  }

 private:
  StdOutputSink _output;
  StdTimer _timer;
};

}  // namespace sueve

#endif  // SUEVE_HOST_STD_HPP
