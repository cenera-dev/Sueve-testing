#ifndef SUEVE_HOST_HPP
#define SUEVE_HOST_HPP

#include <cstdint>
#include <string_view>

#include "sueve/sueve_core_export.hpp"
#include "sueve/sueve_core_run_config.hpp"

namespace sueve {

class SUEVE_API OutputSink {
 public:
  virtual ~OutputSink() = default;
  virtual void write(std::string_view text) = 0;
  virtual void flush() {}
  virtual bool supports_color() const { return false; }
};

class SUEVE_API Timer {
 public:
  virtual ~Timer() = default;
  virtual std::int64_t now_ns() const = 0;
};

class SUEVE_API Host {
 public:
  virtual ~Host() = default;
  virtual OutputSink& output() = 0;
  virtual Timer& timer() = 0;
  virtual LocationStyle default_location_style() const {
    return LocationStyle::GCC;
  }
};

SUEVE_API Host& default_host();

}  // namespace sueve

#endif  // SUEVE_HOST_HPP
