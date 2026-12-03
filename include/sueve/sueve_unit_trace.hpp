#ifndef SUEVE_UNIT_TRACE_HPP
#define SUEVE_UNIT_TRACE_HPP

#include <cstdint>
#include <string>
#include <string_view>

#include "sueve/sueve_core_context.hpp"
#include "sueve/sueve_unit_compare.hpp"

namespace sueve {

// While the object lives, each failure gets a trace line with the location and
// the message. The message is streamed like the text after `<<` on a check.
// Destroy the objects in the reverse order of their construction.
class ScopedTrace {
 public:
  template <typename T>
  ScopedTrace(std::string_view file, std::uint_least32_t line,
              const T& message) {
    detail::Message text;
    text << message;
    detail::push_trace(file, line, std::string(text.text()));
  }
  ~ScopedTrace() { detail::pop_trace(); }
  ScopedTrace(const ScopedTrace&) = delete;
  ScopedTrace& operator=(const ScopedTrace&) = delete;
  ScopedTrace(ScopedTrace&&) = delete;
  ScopedTrace& operator=(ScopedTrace&&) = delete;
};

}  // namespace sueve

#define SUEVE_DETAIL_TRACE_JOIN(first, second) first##second
#define SUEVE_DETAIL_TRACE_NAME(line) \
  SUEVE_DETAIL_TRACE_JOIN(sueve_detail_trace_, line)

#define SUEVE_SCOPED_TRACE(message)                             \
  const ::sueve::ScopedTrace SUEVE_DETAIL_TRACE_NAME(__LINE__)( \
      __FILE__, __LINE__, (message))

#ifndef SUEVE_NO_SHORT_MACROS
#define SCOPED_TRACE SUEVE_SCOPED_TRACE
#endif

#endif  // SUEVE_UNIT_TRACE_HPP
