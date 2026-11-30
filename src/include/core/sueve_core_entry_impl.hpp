#ifndef SUEVE_CORE_ENTRY_IMPL_HPP
#define SUEVE_CORE_ENTRY_IMPL_HPP

#include <span>

#include "report/sueve_report_results_output.hpp"
#include "sueve/sueve_core_entry.hpp"
#include "sueve/sueve_core_events.hpp"
#include "sueve/sueve_core_run_config.hpp"
#include "sueve/sueve_host.hpp"

namespace sueve::detail {

const RunConfig& stored_run_config();
InitStatus stored_init_status();

// run_all(), but the caller gives the place: only an OUTERMOST run writes the
// results file.
int run_and_write_results(const RunConfig& config, Host& host,
                          std::span<Reporter* const> extra_reporters,
                          RunPlace place);

}  // namespace sueve::detail

#endif  // SUEVE_CORE_ENTRY_IMPL_HPP
