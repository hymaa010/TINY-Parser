# TINY Parser

A C++17 implementation of a recursive-descent parser for the TINY programming language. The project provides parser AST construction, token-list input, and an SDL2 desktop GUI.

## Features

- Recursive-descent parser for TINY programs
- AST construction and syntax-tree rendering
- Token input through pasted text or a token file
- SDL2 desktop GUI
- Parser token test inputs
- Team role and implementation plans

## Technologies

- C++17
- CMake 3.16 or newer
- SDL2
- Linux, Windows, or another SDL2-supported desktop environment

## Project structure

```text
.
|-- CMakeLists.txt
|-- Parser/
|   |-- main.cpp             # GUI executable entry point
|   |-- gui/                 # SDL2 GUI, font, and tree renderer
|   |-- include/             # Token, AST, parser, and loader headers
|   |-- src/                 # Parser implementations and token loader
|   `-- tests/               # Parser token-list test cases
|-- Parser_Plan/
|   |-- Parser_Function_Assignment.md
|   `-- Team_Roles_and_Responsibilities.md
```

## Requirements

Install a C++17 compiler, CMake, and the SDL2 development package.

### Ubuntu/Debian

```bash
sudo apt update
sudo apt install build-essential cmake libsdl2-dev
```

### Windows (vcpkg and Visual Studio)

Install Visual Studio with the C++ desktop workload, CMake, and vcpkg, then:

```powershell
vcpkg install sdl2:x64-windows
```

## Build

From the repository root.

Linux/macOS:

```bash
cmake -S . -B build
cmake --build build
```

This creates `build/tiny_parser`.

Windows PowerShell (with vcpkg at `C:\vcpkg`; change the path if yours differs):

```powershell
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=C:\vcpkg\scripts\buildsystems\vcpkg.cmake -A x64
cmake --build build --config Release
```

This creates `build\Release\tiny_parser.exe`. For a dynamic SDL2 build, copy
`C:\vcpkg\installed\x64-windows\bin\SDL2.dll` next to the `.exe` before sharing it.

## Run the GUI

Linux/macOS:

```bash
./build/tiny_parser
```

Windows PowerShell:

```powershell
.\build\Release\tiny_parser.exe
```

In the GUI:

1. Paste a token list into the token box in `value, TOKEN_TYPE` format, for example:

   ```text
   x, IDENTIFIER
   :=, ASSIGN
   4, NUMBER
   ```

2. Alternatively, enter or select a path to a token file in the file-path field.
3. Press **Load File** to load tokens from disk or **Parse** to parse the entered text.
4. Successful parses display a syntax tree; rejected input displays the parser error and nearby token.
5. Use **Fit**, **+**, and **−** in the syntax-tree header to zoom, drag inside the tree to pan, scroll over the tree to move vertically (hold **Shift** for horizontal), and drag the divider between the panels to resize them.

Blank lines in token input are allowed. Valid token names and examples are documented in `Parser/include/Token.h` and `Parser_Plan/`.

## Run tests

### Parser token tests

The parser test inputs are under `Parser/tests/`. They are token-list files in `value, TOKEN_TYPE` format and can be loaded through the GUI or with the token loader when a test executable is added by the team. `Parser/tests/manual_test.tokens.txt` is a ready-to-load example covering nested factors and control flow.

The planning documents describe the intended implementation phases and assigned file ownership:

- `Parser_Plan/Parser_Function_Assignment.md`
- `Parser_Plan/Team_Roles_and_Responsibilities.md`

## Member branches

All member branches start from the same `main` base commit:

- `member-1-parser-core-shared`
- `member-2-control-statements`
- `member-3-basic-statements`
- `member-4-expression-parsing`
- `member-5-terms-token-input`
- `member-6-factors-gui`

The split is organized for independent file ownership. Members should edit only
their assigned implementation area and not another member's files.

The assignment is limited to remaining TODO functions. Completed parser
helpers, AST support, token loading, statement dispatch, GUI, font, and tree
renderer code are shared starter infrastructure and are not member assignments.

## Copilot CLI member skill

This repository includes the `/tiny-parser-member` skill at
`.agents/skills/tiny-parser-member/SKILL.md`, with a compatibility copy at
`.claude/skills/tiny-parser-member/SKILL.md`.

The skill detects the active member branch and applies that member's remaining
TODO scope and file boundaries. Invoke it with `/tiny-parser-member` or let
Copilot select it for member-specific TINY parser work.
