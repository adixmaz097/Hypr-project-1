# Bond IDE

Bond is a native desktop IDE written in C++17 with Qt 6 Widgets. Version 0.1 focuses on a simple workflow: **open or write a C++ file, press F5, and see the result**.

## What it does

- Browse a folder in the Explorer and open files in tabs.
- Edit UTF-8 text with line numbers, C++ syntax highlighting, auto-indent, and unsaved-change prompts.
- Build and run a single `.cpp`, `.cc`, `.cxx`, or `.c++` file with `g++` or `clang++`.
- View compiler diagnostics and program output. Double-click a diagnostic to jump to its file and line.
- Send stdin one line at a time, send EOF, or stop the current build/process with **Shift+F5**.

## Build and launch

Requirements: Qt **6.2+** with Widgets, CMake **3.21+**, and a C++17 toolchain. Bond itself can be built with a compatible C++ compiler, but the **Run** feature expects `g++` or `clang++` on `PATH`. Set `BOND_CXX` to an executable name or full path (no flags) to override discovery.

### Linux (Debian 12 / Ubuntu 24.04)

```sh
sudo apt update
sudo apt install build-essential cmake qt6-base-dev
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
./build/Bond
```

### Windows (MSYS2 UCRT64)

In the **UCRT64** shell, install dependencies and build with the same toolchain:

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,qt6-base}
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/Bond.exe
```

Launch from that shell so Bond can find both MinGW's `g++` and the Qt DLLs.

### macOS (Homebrew)

Install the Xcode Command Line Tools (`xcode-select --install`) if needed, then:

```sh
brew install cmake qtbase
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix qtbase)"
cmake --build build --parallel
open build/Bond.app
```

## First run

1. Launch Bond. An untitled tab opens with a small Hello World program.
2. Press **F5** and save it as `main.cpp` when prompted.
3. Look for `Hello from Bond!` in the **Output** panel.

Bond runs your program in the source file's directory. It builds the executable in a temporary directory and removes it after the run. Programs execute with your normal user permissions; only run code you trust. The Output panel is not a terminal emulator: it supports line-based input, not full-screen terminal apps. Multi-file builds, autocomplete, and debugging are not part of this version.

## Tests

```sh
ctest --test-dir build --output-on-failure
```

Tests cover the UI startup, a successful compile/run with stdin, compiler errors, a nonzero exit code, and stopping a running program. The runner test skips if neither supported compiler is available.
