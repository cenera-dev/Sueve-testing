#ifndef TEST_PROPERTY_CASE_RUN_HPP
#define TEST_PROPERTY_CASE_RUN_HPP

#include <array>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "core/sueve_core_runner.hpp"
#include "core/test_core_event_recorder.hpp"
#include "core/test_core_fake_host.hpp"
#include "property/sueve_property_case.hpp"
#include "property/sueve_property_choices.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_test_case.hpp"
#include "sueve/sueve_property_property.hpp"

namespace sueve_test {

using Lines = std::vector<std::string>;

// One test case in a nested run. Put the assertions after its end: in the run,
// a failed assertion would go to the tested context.
class TestedRun {
 public:
  static Lines events_of(const std::function<void()>& body) {
    const std::array tests{sueve::TestCase{.suite = "A",
                                           .name = "1",
                                           .location = {},
                                           .run = [] { (*_body)(); },
                                           .suite_hooks = {}}};
    FakeHost host;
    EventRecorder recorder;
    const std::array<sueve::Reporter*, 1> reporters{&recorder};
    const std::function<void()>* const outer = std::exchange(_body, &body);
    sueve::detail::run_tests(tests, {}, host, reporters);
    _body = outer;
    Lines events = recorder.events();
    std::erase_if(events, [](const std::string& event) {
      return event.find("failure") == std::string::npos &&
             event.find("test_end") == std::string::npos;
    });
    return events;
  }

 private:
  static inline const std::function<void()>* _body = nullptr;
};

struct CaseRun {
  sueve::detail::CaseResult result;
  Lines events;
};

template <typename... Params>
CaseRun run_case(void (*body)(Params...), sueve::detail::Choices choices = {}) {
  const sueve::detail::TypedPropertyFunction<Params...> function(body);
  CaseRun run;
  run.events = TestedRun::events_of([&] {
    sueve::detail::ChoiceStream stream(std::move(choices));
    run.result = sueve::detail::run_property_case(function, stream);
  });
  return run;
}

inline Lines messages_of(const std::vector<sueve::Failure>& failures) {
  Lines messages;
  messages.reserve(failures.size());
  for (const sueve::Failure& failure : failures) {
    messages.push_back((failure.fatal ? "fatal " : "nonfatal ") +
                       failure.message);
  }
  return messages;
}

}  // namespace sueve_test

#endif  // TEST_PROPERTY_CASE_RUN_HPP
