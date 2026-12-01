#include "sueve/sueve_property.hpp"

// Two probes have a test or a benchmark with the same name in another source.
// Both must register, so that the run can report the equal names.
PROPERTY(ProcessTest, Passes, bool) { SUCCEED(); }
