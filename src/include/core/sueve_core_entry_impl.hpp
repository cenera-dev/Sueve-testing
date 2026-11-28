#ifndef SUEVE_CORE_ENTRY_IMPL_HPP
#define SUEVE_CORE_ENTRY_IMPL_HPP

#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_run_config.hpp"

namespace sueve::detail {

// A copy, because init() can change the stored config during a run.
RunConfig stored_run_config();
InitStatus stored_init_status();

}  // namespace sueve::detail

#endif  // SUEVE_CORE_ENTRY_IMPL_HPP
