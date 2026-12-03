#include "sueve/sueve_host_windows.hpp"

#include <intrin.h>
#include <io.h>
#include <windows.h>

#include <cstdio>

namespace sueve {

namespace {

constexpr UINT NO_CODE_PAGE = 0;

bool stdout_is_console() {
  DWORD mode = 0;
  return GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &mode) != FALSE;
}

bool enable_virtual_terminal(HANDLE console) {
  DWORD mode = 0;
  if (GetConsoleMode(console, &mode) == FALSE) {
    return false;
  }
  return SetConsoleMode(console, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) !=
         FALSE;
}

bool enable_console_color() {
  return _isatty(_fileno(stdout)) != 0 &&
         enable_virtual_terminal(GetStdHandle(STD_OUTPUT_HANDLE));
}

UINT switch_console_to_utf8() {
  if (!stdout_is_console()) {
    return NO_CODE_PAGE;
  }
  const UINT previous = GetConsoleOutputCP();
  if (previous == NO_CODE_PAGE || previous == CP_UTF8 ||
      SetConsoleOutputCP(CP_UTF8) == FALSE) {
    return NO_CODE_PAGE;
  }
  return previous;
}

}  // namespace

WindowsOutputSink::WindowsOutputSink()
    : _supports_color(enable_console_color()),
      _previous_code_page(switch_console_to_utf8()) {}

WindowsOutputSink::~WindowsOutputSink() {
  if (_previous_code_page == NO_CODE_PAGE) {
    return;
  }
  // Text still in the buffer must reach the console with the UTF-8 code page.
  StdOutputSink::flush();
  // A code page that other code set during the run stays.
  if (GetConsoleOutputCP() == CP_UTF8) {
    SetConsoleOutputCP(_previous_code_page);
  }
}

void WindowsHost::break_into_debugger() {
  if (IsDebuggerPresent() != FALSE) {
    __debugbreak();
  }
}

}  // namespace sueve
