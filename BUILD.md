

---

## 1. The big idea

C++ source files (`.cpp`) are *not* run directly. They first have to be
**compiled** into a machine-code program (a "binary"), and then you run that
binary. We use a tool called **CMake** to organize the compiling.

```
   your .cpp files  ──[ CMake + compiler ]──►  an executable  ──►  you run it
```

---

## 2. What CMake builds (`CMakeLists.txt`)

`CMakeLists.txt` is the recipe. It defines **two** programs:

| Program       | What goes into it                                  | Why it exists                          |
|---------------|----------------------------------------------------|----------------------------------------|
| `mini_db`     | every `.cpp` under `src/` (lexer, parser, etc.)    | the real database (still in progress)  |
| `parser_demo` | `tools/parser_demo.cpp` + `src/parser/parser.cpp`  | test **only** the parser, by itself    |

A few details worth knowing:

- `set(CMAKE_CXX_STANDARD 17)` — compile using the C++17 version of the language.
- `file(GLOB_RECURSE SOURCES "src/*.cpp")` — "grab every `.cpp` file under `src/`
  automatically" so we don't have to list them by hand.
- `target_include_directories(... PRIVATE src)` — this is why `#include
  "parser/parser.h"` works. It tells the compiler "start looking for headers
  inside the `src/` folder."

### Why `parser_demo` only needs `parser.cpp`

`parser_demo` does **not** compile `lexer.cpp`. It can skip it because
`parser.h` only includes `lexer.h` for the *Token definitions* — and those live
entirely in the header file. No lexer code is needed to link, so the parser can
be built and tested completely on its own.

(The next section explains *why* that works.)

---

## 3. How `#include` and building actually work

This is the part that confuses everyone at first. There are **two** separate
mechanisms, and the key rule is:

> **`.h` files get `#include`d (copy-pasted). `.cpp` files do NOT — they are
> compiled separately and then linked together.**

### Mechanism 1: `#include` is just copy-paste

`#include "foo.h"` literally means *"paste the entire contents of foo.h right
here."* It happens before real compilation (a step called the *preprocessor*).
So `#include` only ever pulls in **header files** (`.h`), never `.cpp` files.

When the compiler processes `parser_demo.cpp`, its includes expand like a tree:

```
parser_demo.cpp
├── #include <iostream>      ┐
├── #include <stdexcept>     │  standard library headers
├── #include <string>        │  (come with the compiler)
├── #include <vector>        ┘
├── #include "lexer/lexer.h"     ← our header
│       ├── #include <string>
│       └── #include <vector>
└── #include "parser/parser.h"   ← our header
        ├── #include <string>
        ├── #include <vector>
        └── #include "lexer/lexer.h"   ← pulled in AGAIN
```

So the other includes **are automatic**: once you `#include "parser/parser.h"`,
you transitively get everything *it* includes (`lexer.h`, `<string>`,
`<vector>`). You only write the top-level includes yourself.

> **"Pulled in again?"** Notice `lexer.h` appears twice (directly, and via
> `parser.h`). Pasting it twice would normally be an error. It's prevented by an
> *include guard* (`#pragma once`) at the top of each header — it tells the
> preprocessor "if you've already pasted me, skip me."

### Mechanism 2: each `.cpp` is compiled, then linked

This is the part `CMakeLists.txt` controls. `parser_demo` is built from **two**
`.cpp` files:

```
add_executable(parser_demo tools/parser_demo.cpp src/parser/parser.cpp)
```

Each `.cpp` is compiled **on its own** into an object file (`.o`), then the
**linker** stitches them into one binary:

```
  tools/parser_demo.cpp ──compile──► parser_demo.o ┐
                                                    ├──link──► parser_demo
  src/parser/parser.cpp ──compile──► parser.o      ┘
```

- `parser_demo.cpp` **declares** it will use a `Parser` (it saw the declaration
  via `#include "parser/parser.h"`), but it does **not** contain the *code* for
  `Parser::parse()`.
- `parser.cpp` **defines** that code (its own `#include "parser.h"` lets the
  declarations and definitions match up).
- The **linker** connects the two: "the `parse()` you called lives in
  `parser.o`." That's why both `.cpp` files must be listed in `add_executable` —
  `#include` alone is not enough.

### Why this is why `parser_demo` skips `lexer.cpp`

Now section 2's claim makes sense:

- `parser_demo.cpp` and `parser.h` both `#include "lexer/lexer.h"` only to get
  the **`Token` / `TokenType` definitions**, which live entirely *in the header*.
- They never *call* a lexer function whose body lives in `lexer.cpp`.
- So there is no missing code for the linker to find → `lexer.cpp` isn't needed.

If `parser.cpp` ever called, say, a `Lexer::next()` defined in `lexer.cpp`, the
link step would fail with an *"undefined reference"* error until you added
`lexer.cpp` to the target.

### One-line summary

| Question | Answer |
|----------|--------|
| Did we include `parser.h`? | Yes — `parser_demo.cpp`, via `#include`. |
| Did we include `parser.cpp`? | **No.** `.cpp` files are never `#include`d. It's *compiled + linked* in because `CMakeLists.txt` lists it in `add_executable`. |
| Are the other includes automatic? | Yes — `parser.h` transitively pulls in `lexer.h`, `<string>`, `<vector>`. |

So **"include" (headers, copy-pasted) and "build into the program" (`.cpp`,
compiled + linked) are two different things.** That distinction is the whole
story.

---

## 4. How to build

Everything happens inside a `build/` folder (so generated files don't clutter
the source). This folder is already set up, so day-to-day you just need:

```sh
cd build
cmake --build . --target parser_demo
```

`cmake --build .` is the portable way to compile; behind the scenes it runs the
`Makefile` that CMake generated. Use `--target parser_demo` to build just the
parser demo, or leave it off to build everything.

> **First time only** (if `build/` doesn't exist yet):
> ```sh
> mkdir build && cd build
> cmake ..        # reads ../CMakeLists.txt and sets up the build
> cmake --build .
> ```

---

## 5. How to run

```sh
./parser_demo        # from inside build/
```

### What the demo actually does

Normally the parser gets its tokens from the **lexer**. But the lexer is still a
stub, so `parser_demo.cpp` **fakes** them: it hand-writes token lists (exactly
what the lexer will eventually produce) and feeds each one through the parser,
then prints the resulting `Statement`.

```
   hand-built tokens  ──►  Parser::parse()  ──►  Statement  ──►  printed
```

### Example output

```
=== SELECT * FROM users WHERE id = 1 ===
  kind      : SELECT
  table     : users
  where     : id = 1

=== CREATE TABLE users (id INT   [broken: missing ')'] ===
  SYNTAX ERROR: expected ')' after column list (got '')
```

The last case is broken on purpose (missing `)`), to show that the parser
**rejects** bad input instead of silently accepting it.

---

## 6. Quick reference

```sh
# build + run the parser demo, from the project root:
cd build
cmake --build . --target parser_demo
./parser_demo
```

The other binary, `mini_db`, builds the same way (`cmake --build . --target
mini_db`), but its lexer and executor are still stubs — so for now
`parser_demo` is how you actually see the parser work.
