#include "core/sueve_core_agent_reporter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/sueve_core_console_reporter.hpp"
#include "core/sueve_core_gate.hpp"
#include "core/sueve_core_text.hpp"

namespace sueve::detail {

namespace {

using Lines = std::vector<std::string>;

constexpr std::size_t MAX_BLOCKS = 10;
constexpr std::size_t MAX_FAILURES = 5;
constexpr std::size_t MAX_BLOCK_LINES = 20;
constexpr std::size_t MAX_LINE_BYTES = 300;

constexpr std::string_view CUT_MARK = " [cut]";
constexpr std::string_view RUN_LEVEL_HEADER = "FAIL (run level)";

constexpr unsigned char CONTINUATION_MASK = 0xC0U;
constexpr unsigned char CONTINUATION_BITS = 0x80U;
constexpr std::size_t MAX_CONTINUATION_BYTES = 3;

bool is_continuation_byte(char byte) {
  return (static_cast<unsigned char>(byte) & CONTINUATION_MASK) ==
         CONTINUATION_BITS;
}

// Text that is not UTF-8 is cut at the index.
std::size_t character_start(std::string_view text, std::size_t index) {
  std::size_t start = index;
  while (start > 0 && index - start < MAX_CONTINUATION_BYTES &&
         is_continuation_byte(text[start])) {
    --start;
  }
  return is_continuation_byte(text[start]) ? index : start;
}

std::string with_cut_mark(std::string_view line) {
  const std::size_t room = MAX_LINE_BYTES - CUT_MARK.size();
  const std::size_t end =
      line.size() <= room ? line.size() : character_start(line, room);
  return std::string(line.substr(0, end)).append(CUT_MARK);
}

std::string within_line_limit(std::string_view line) {
  return line.size() <= MAX_LINE_BYTES ? std::string(line)
                                       : with_cut_mark(line);
}

void mark_cut(std::string& line) {
  if (!line.ends_with(CUT_MARK)) {
    line = with_cut_mark(line);
  }
}

std::string_view without_carriage_return(std::string_view line) {
  return line.ends_with('\r') ? line.substr(0, line.size() - 1) : line;
}

void add_lines(std::string_view text, Lines& lines) {
  std::size_t start = 0;
  std::size_t end = text.find('\n');
  while (end != std::string_view::npos) {
    lines.push_back(within_line_limit(
        without_carriage_return(text.substr(start, end - start))));
    start = end + 1;
    end = text.find('\n', start);
  }
  const bool ends_with_line_end = start > 0 && start == text.size();
  if (!ends_with_line_end) {
    lines.push_back(
        within_line_limit(without_carriage_return(text.substr(start))));
  }
}

Lines failure_lines(std::span<const Failure> failures, LocationStyle style) {
  Lines lines;
  const std::size_t shown = std::min(failures.size(), MAX_FAILURES);
  for (const Failure& failure : failures.first(shown)) {
    add_lines(location_text(failure.file, failure.line, style) +
                  ": error: " + failure.message,
              lines);
  }
  if (shown < failures.size() && !lines.empty()) {
    mark_cut(lines.back());
  }
  return lines;
}

Lines block_of(std::string_view header, Lines body,
               const std::optional<std::string>& last) {
  const std::size_t room = MAX_BLOCK_LINES - 1 - (last.has_value() ? 1 : 0);
  if (body.size() > room) {
    body.resize(room);
    mark_cut(body.back());
  }
  Lines lines{within_line_limit(header)};
  std::ranges::move(body, std::back_inserter(lines));
  if (last.has_value()) {
    lines.push_back(within_line_limit(*last));
  }
  return lines;
}

// A property prints its own reproduce line in its failure.
std::optional<std::string> repro_line(const TestCase& test_case,
                                      std::uint64_t seed) {
  if (test_case.kind == Kind::PROPERTY) {
    return std::nullopt;
  }
  std::string line =
      "repro: --filter=" + full_name(test_case.suite, test_case.name);
  if (seed != 0) {
    line += " --seed=" + std::to_string(seed);
  }
  return line;
}

std::string reason_counts(const std::vector<GateReason>& reasons) {
  std::array<std::size_t, GATE_REASON_KIND_COUNT> counts{};
  for (const GateReason& reason : reasons) {
    ++counts[static_cast<std::size_t>(reason.kind)];
  }
  std::string text;
  for (std::size_t kind = 0; kind < counts.size(); ++kind) {
    if (counts[kind] == 0) {
      continue;
    }
    text += text.empty() ? "" : ", ";
    text += gate_reason_name(static_cast<GateReasonKind>(kind));
    text += " " + std::to_string(counts[kind]);
  }
  return text;
}

std::string gate_text(const GateResult& gate) {
  if (gate.passed) {
    return ", gate PASSED";
  }
  const std::string counts = reason_counts(gate.reasons);
  return counts.empty() ? ", gate FAILED" : ", gate FAILED (" + counts + ")";
}

}  // namespace

AgentReporter::AgentReporter(OutputSink& sink, LocationStyle style)
    : _sink(&sink), _style(style) {}

void AgentReporter::on_run_start(const RunInfo& info) { _seed = info.seed; }

void AgentReporter::on_run_level_failure(const Failure& failure) {
  write_block(block_of(RUN_LEVEL_HEADER,
                       failure_lines(std::span(&failure, 1), _style),
                       std::nullopt));
}

void AgentReporter::on_test_end(const TestResult& result) {
  switch (result.status) {
    case TestStatus::PASSED:
      ++_passed;
      return;
    case TestStatus::SKIPPED:
      ++_skipped;
      return;
    case TestStatus::FAILED:
      ++_failed;
      break;
  }
  const TestCase& test_case = *result.test_case;
  write_block(block_of("FAIL " + full_name(test_case.suite, test_case.name),
                       failure_lines(result.failures, _style),
                       repro_line(test_case, _seed)));
}

void AgentReporter::on_warning(std::string_view text) {
  write_text("warning: " + std::string(text));
  _sink->flush();
}

void AgentReporter::on_error(std::string_view text) {
  write_text("error: " + std::string(text));
  _sink->flush();
}

void AgentReporter::write_summary(int exit_code,
                                  const std::optional<GateResult>& gate,
                                  bool results_file_written) {
  if (_blocks > MAX_BLOCKS) {
    write_line("... and " + std::to_string(_blocks - MAX_BLOCKS) + " more." +
               (results_file_written ? " See the results file." : ""));
  }
  if (gate.has_value() && !gate->passed) {
    for (const std::string& line : gate_reason_lines(gate->reasons)) {
      write_line(within_line_limit(line));
    }
  }
  write_line("sueve: " + std::to_string(_passed) + " passed, " +
             std::to_string(_failed) + " failed, " + std::to_string(_skipped) +
             " skipped, exit " + std::to_string(exit_code) +
             (gate.has_value() ? gate_text(*gate) : ""));
  _summary_written = true;
  _sink->flush();
}

// A block after the summary explains a changed exit code, so it always prints.
void AgentReporter::write_block(const Lines& lines) {
  if (++_blocks > MAX_BLOCKS && !_summary_written) {
    return;
  }
  for (const std::string& line : lines) {
    write_line(line);
  }
  _sink->flush();
}

void AgentReporter::write_text(std::string_view text) {
  Lines lines;
  add_lines(text, lines);
  for (const std::string& line : lines) {
    write_line(line);
  }
}

void AgentReporter::write_line(std::string_view text) {
  _sink->write(text);
  _sink->write("\n");
}

}  // namespace sueve::detail
