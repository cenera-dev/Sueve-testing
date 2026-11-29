#ifndef TEST_UNIT_RESULT_RECORDER_HPP
#define TEST_UNIT_RESULT_RECORDER_HPP

#include "sueve/sueve_core_events.hpp"

namespace sueve_test {

class ResultRecorder final : public sueve::Reporter {
 public:
  void on_test_end(const sueve::TestResult& result) override {
    _result = result;
  }
  const sueve::TestResult& last_result() const { return _result; }

 private:
  sueve::TestResult _result;
};

}  // namespace sueve_test

#endif  // TEST_UNIT_RESULT_RECORDER_HPP
