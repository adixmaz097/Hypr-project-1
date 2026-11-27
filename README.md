# Bond IDE

Bond is a native desktop IDE written in C++17 with Qt 6 Widgets. Bond can build and run **multi-file CMake projects** as well as individual C++ files.

## What it does

- Browse a folder in the Explorer and open files in tabs.
- Edit UTF-8 text with line numbers, C++ syntax highlighting, auto-indent, and unsaved-change prompts.
- Create a starter C++17 CMake project, or open an existing project folder and optionally select an executable target.
- Build and run a single `.cpp`, `.cc`, `.cxx`, or `.c++` file with `g++` or `clang++`.
- View compiler diagnostics and program output. Double-click a diagnostic to jump to its file and line.
- Send stdin one line at a time, send EOF, or stop the current build/process with **Shift+F5**.

## Workspace layout

- The left activity rail has **Explorer**, **Search**, **Source Control**, **Run & Debug**, and **Extensions**, with **Help** and **Settings** at the bottom.
- **File**, **Edit**, **Selection**, **View**, **Go**, and **Run** expose the workspace commands, including Find, Replace All, and Go to Line. Running code opens Output automatically.
- Hover over a toolbar or rail icon for its name and shortcut. In **Settings**, change the editor font size and line numbers. The UI uses the bundled **Google Sans** font; the code editor and console remain monospace.
- The right **Workspace** panel shows a project checklist and recent build activity. Its command box runs local shortcuts, not AI chat. Type `help` for commands such as `run`, `run file`, `output`, and `clear`. The toolbar panel icon (or **Ctrl+Shift+B**) toggles it.

## Activity panels

- **Explorer:** open and browse a project folder.
- **Search:** search saved UTF-8 text across the opened folder, optionally match case, and double-click a result to jump to its line. Hidden and common build folders are skipped; large searches are capped.
- **Source Control:** if `git` is on `PATH`, browse changes, view diffs, stage/unstage files, and commit staged changes in the local repository. This panel does not push or pull.
- **Run & Debug:** with `gdb` on `PATH` (**or** `BOND_GDB` set to its executable), use **F9** to toggle a breakpoint on a saved file and **F6** to start GDB. Bond pauses at `main`, supports continue and stepping, and shows locals and the call stack in Output. Edited breakpoints apply to the next debug session. The debugger is intended for non-interactive programs; use normal **F5** to send program input.
- **Extensions:** insert snippets from the built-in pack or import, enable, disable, and remove local Bond JSON snippet packs. Try [the example pack](examples/cpp-snippet-pack.json). Bond does not install VS Code extensions or connect to its Marketplace.

## Build and launch

Requirements: Qt **6.2+** with Widgets, CMake **3.21+**, and a C++17 toolchain. Bond itself can be built with a compatible C++ compiler, but the **Run** feature expects `g++` or `clang++` on `PATH`. Set `BOND_CXX` to an executable name or full path (no flags) to override discovery. **CMake project mode** also needs `cmake` 3.21+ and `ninja` on `PATH`.

### Linux (Debian 12 / Ubuntu 24.04)

```sh
sudo apt update
sudo apt install build-essential cmake ninja-build qt6-base-dev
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

Launch from that shell so Bond can find both MinGW's `g++` and the Qt DLLs. For Source Control and Run & Debug, optionally install these tools there:

```sh
pacman -S --needed git mingw-w64-ucrt-x86_64-gdb
```

### macOS (Homebrew)

Install the Xcode Command Line Tools (`xcode-select --install`) if needed, then:

```sh
brew install cmake ninja qtbase
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$(brew --prefix qtbase)"
cmake --build build --parallel
open build/Bond.app
```

## Try it

### Run a single C++ file

1. Launch Bond. An untitled tab opens with a small Hello World program.
2. Press **F5** and save it as `main.cpp` when prompted.
3. Look for `Hello from Bond!` in the **Output** panel.

Single-file mode runs the executable in the source file's directory and removes the temporary build after the run. In a CMake workspace, **Ctrl+F5** (**Run → Run Current File**) still runs an individual file without linking the project.

### Build and run a CMake project

1. Click **New C++ Project…**, enter a name like `HelloBond`, and choose a parent folder (for example, `F:\Projects`). Bond creates a new subfolder with `CMakeLists.txt`, `main.cpp`, `greeting.cpp`, and `greeting.h`.
2. Press **F5** (**Run Project**). Bond saves modified project files, configures a Debug build with Ninja, and runs the executable. If the project has several executable targets, pick one when prompted.
3. The starter project prints `Hello from a Bond CMake project!` in the **Output** panel.

To build an existing project, use **Open Folder** and pick the folder containing the top-level `CMakeLists.txt`. Bond stores reusable build files in `.bond-build/` and runs the executable from the project root. If you move the project or change toolchains, remove `.bond-build/` in the project before trying again. This version uses its own Debug configuration; CMake presets, custom build settings, and semantic autocomplete are not yet supported.

Only build and run projects you trust: CMake scripts and programs execute with your normal user permissions. The Output panel supports line-based input, not full-screen terminal apps.

## Tests

```sh
ctest --test-dir build --output-on-failure
```

Tests cover UI startup and navigation, single-file compilation, CMake projects, search, Git staging and diffs, snippets, and the debugger protocol. The native GDB test skips if the tool is not installed.

## Font license

Google Sans is distributed under the SIL Open Font License 1.1. See [the included license](assets/google-sans-OFL.txt) and the [upstream font project](https://github.com/googlefonts/googlesans).
