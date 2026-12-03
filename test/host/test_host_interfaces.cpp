#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"
#include "sueve/sueve_unit.hpp"

namespace {

using LifeToken = std::shared_ptr<int>;

class MinimalSink : public sueve::OutputSink {
 public:
  void write(std::string_view text) override {
    _text += text;
    ++_write_count;
  }

  const std::string& text() const { return _text; }
  int write_count() const { return _write_count; }

 private:
  std::string _text;
  int _write_count = 0;
};

class MinimalTimer : public sueve::Timer {
 public:
  std::int64_t now_ns() const override { return 0; }
};

class MinimalFileSystem : public sueve::FileSystem {
 public:
  std::optional<std::string> read(const std::string& /*path*/) override {
    return std::nullopt;
  }
  bool write(const std::string& /*path*/, std::string_view /*bytes*/) override {
    return false;
  }
};

class MinimalHost : public sueve::Host {
 public:
  sueve::OutputSink& output() override { return _sink; }
  sueve::Timer& timer() override { return _timer; }

  const MinimalSink& sink() const { return _sink; }

 private:
  MinimalSink _sink;
  MinimalTimer _timer;
};

template <typename Minimal>
class Tracked final : public Minimal {
 public:
  explicit Tracked(LifeToken token) : _token(std::move(token)) {}

 private:
  LifeToken _token;
};

template <typename Interface, typename Minimal>
bool interface_destroys() {
  const LifeToken token = std::make_shared<int>(0);
  std::unique_ptr<Interface> object = std::make_unique<Tracked<Minimal>>(token);
  const bool was_alive = token.use_count() == 2;
  object.reset();
  return was_alive && token.use_count() == 1;
}

TEST(HostInterfacesTest, FlushDoesNothingByDefault) {
  MinimalSink sink;
  sueve::OutputSink& base = sink;
  base.write("before");
  base.flush();
  EXPECT_EQ(sink.text(), "before");
  EXPECT_EQ(sink.write_count(), 1);
}

TEST(HostInterfacesTest, SinkSupportsNoColorByDefault) {
  const MinimalSink sink;
  const sueve::OutputSink& base = sink;
  EXPECT_FALSE(base.supports_color());
}

TEST(HostInterfacesTest, LocationStyleIsGccByDefault) {
  const MinimalHost host;
  const sueve::Host& base = host;
  EXPECT_EQ(base.default_location_style(), sueve::LocationStyle::GCC);
}

TEST(HostInterfacesTest, HostHasNoFileSystemByDefault) {
  MinimalHost host;
  sueve::Host& base = host;
  EXPECT_EQ(base.file_system(), nullptr);
}

TEST(HostInterfacesTest, BreakIntoDebuggerDoesNothingByDefault) {
  MinimalHost host;
  sueve::Host& base = host;
  base.break_into_debugger();
  EXPECT_EQ(host.sink().write_count(), 0);
}

TEST(HostInterfacesTest, InterfaceDestroysTheImplementation) {
  EXPECT_TRUE((interface_destroys<sueve::OutputSink, MinimalSink>()));
  EXPECT_TRUE((interface_destroys<sueve::Timer, MinimalTimer>()));
  EXPECT_TRUE((interface_destroys<sueve::FileSystem, MinimalFileSystem>()));
  EXPECT_TRUE((interface_destroys<sueve::Host, MinimalHost>()));
}

}  // namespace
