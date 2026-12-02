"""Finds Visual Studio 2026, its CMake and its Clang tools.

python -I tools/sueve_vs.py version                prints the version of Visual Studio
python -I tools/sueve_vs.py cmake --version        runs cmake, also when not on the PATH
python -I tools/sueve_vs.py clang-format --version runs the clang-format of the gate
"""

import json
import os
import re
import signal
import subprocess
import sys
from pathlib import Path

COMPILER = "Microsoft.VisualStudio.Component.VC.Tools.x86.x64"
VERSIONS = "[18.0,19.0)"
MINIMUM_CMAKE = (4, 2)
CMAKE_FOLDER = Path("Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin")
CMAKE_PROGRAMS = ("cmake", "ctest")
LLVM_PROGRAMS = ("clang-format", "clang-tidy")
PROGRAM_FILES = "C:/Program Files (x86)"


def vswhere(*arguments):
    program_files = os.environ.get("ProgramFiles(x86)") or PROGRAM_FILES
    tool = Path(program_files, "Microsoft Visual Studio/Installer/vswhere.exe")
    if not tool.is_file():
        return ""
    return subprocess.run([tool, "-products", "*", "-utf8", *arguments],
                          capture_output=True, encoding="utf-8").stdout


def find_visual_studios():
    return json.loads(vswhere("-requires", COMPILER, "-version", VERSIONS,
                              "-sort", "-format", "json") or "[]")


def print_version():
    found = find_visual_studios()
    if not found:
        sys.exit("Visual Studio 2026 with the C++ tools is not installed")
    print(found[0]["installationVersion"])


# shutil.which also searches the current folder, and then a file in the
# repository could replace cmake.
def cmake_folders():
    folders = [Path(found["installationPath"], CMAKE_FOLDER)
               for found in find_visual_studios()]
    folders += [Path(folder.strip('"')) for folder
                in os.environ.get("PATH", "").split(os.pathsep)]
    return [folder for folder in folders if folder.is_absolute()]


def program_in(folder, name):
    return folder / (f"{name}.exe" if os.name == "nt" else name)


def cmake_version(folder):
    output = subprocess.run([program_in(folder, "cmake"), "--version"],
                            capture_output=True, encoding="utf-8").stdout
    match = re.search(r"(\d+)\.(\d+)", output)
    return (int(match[1]), int(match[2])) if match else (0, 0)


# An old CMake is better than none: then the check can show its version.
def find_cmake_program(name):
    folders = [folder for folder in cmake_folders()
               if all(program_in(folder, n).is_file() for n in CMAKE_PROGRAMS)]
    if not folders:
        sys.exit("CMake is not in Visual Studio 2026 and not on the PATH")
    chosen = next((folder for folder in folders
                   if cmake_version(folder) >= MINIMUM_CMAKE), folders[0])
    return program_in(chosen, name)


# The same search as find_llvm_tool() in tools/sueve_gate_support.cmake.
def find_llvm_program(name):
    found = vswhere("-latest", "-find", f"VC/Tools/Llvm/x64/bin/{name}.exe")
    program = Path(found.splitlines()[0]) if found.strip() else None
    if not program or not program.is_file():
        sys.exit(f"{name} is not in Visual Studio: add its C++ Clang tools")
    return program


# Ctrl+C goes to the program, and this waits until the program has stopped.
# Otherwise the compiler could still write files after the prompt is back.
def run(program, arguments):
    signal.signal(signal.SIGINT, lambda *_: None)
    return subprocess.Popen([program, *arguments]).wait()


def main(arguments):
    if arguments == ["version"]:
        return print_version()
    name, *rest = arguments or [""]
    if name == "cmake" and "-E" in rest[:1]:
        sys.exit("cmake -E is not permitted here")
    if name in CMAKE_PROGRAMS:
        return run(find_cmake_program(name), rest)
    if name in LLVM_PROGRAMS:
        return run(find_llvm_program(name), rest)
    sys.exit(__doc__.strip())


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
