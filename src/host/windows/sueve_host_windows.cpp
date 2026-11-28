#include "sueve/sueve_host_windows.hpp"

#include <io.h>
#include <windows.h>

#include <cstdio>

namespace sueve {

namespace {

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

}  // namespace

WindowsOutputSink::WindowsOutputSink()
    : _supports_color(enable_console_color()) {}

}  // namespace sueve
