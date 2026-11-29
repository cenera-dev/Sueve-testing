#ifndef TEST_CORE_FAKE_HOST_HPP
#define TEST_CORE_FAKE_HOST_HPP

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve_test {

class FakeSink final : public sueve::OutputSink {
 public:
  void write(std::string_view text) override { _text += text; }
  void flush() override { _flushed_size = _text.size(); }
  bool supports_color() const override { return _supports_color; }

  const std::string& text() const { return _text; }
  std::string_view flushed_text() const {
    return std::string_view(_text).substr(0, _flushed_size);
  }
  void set_supports_color(bool value) { _supports_color = value; }

 private:
  std::string _text;
  std::size_t _flushed_size = 0;
  bool _supports_color = false;
};

class FakeTimer final : public sueve::Timer {
 public:
  std::int64_t now_ns() const override { return _now_ns; }
  void advance_ns(std::int64_t step) { _now_ns += step; }

 private:
  std::int64_t _now_ns = 0;
};

class FakeHost final : public sueve::Host {
 public:
  FakeSink& output() override { return _sink; }
  FakeTimer& timer() override { return _timer; }
  sueve::LocationStyle default_location_style() const override {
    return _location_style;
  }

  const std::string& text() const { return _sink.text(); }
  void set_location_style(sueve::LocationStyle style) {
    _location_style = style;
  }

 private:
  FakeSink _sink;
  FakeTimer _timer;
  sueve::LocationStyle _location_style = sueve::LocationStyle::GCC;
};

}  // namespace sueve_test

#endif  // TEST_CORE_FAKE_HOST_HPP
