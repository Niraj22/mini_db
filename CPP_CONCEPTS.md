# C++ Concepts Used in the Parser

A beginner-friendly breakdown of **what C++ features the parser uses** and what
each one means. Every concept is tied to the actual code in
`src/parser/parser.h` and `src/parser/parser.cpp`.

---

## The big picture: two files

- **`parser.h`** (the header) = the *declarations*. It announces "here are the
  data types and the functions that exist" — like a table of contents.
- **`parser.cpp`** (the source) = the *definitions*. The actual code/bodies of
  those functions.

This split is a core C++ idea: you *declare* something in a `.h` so other files
know it exists, and *define* it once in a `.cpp`.

---

## Concept 1: `#pragma once` and `#include`

```cpp
#pragma once
#include <string>
#include "lexer/lexer.h"
```

- `#include` literally pastes another file's contents in. `<string>` (angle
  brackets) = a standard library file. `"lexer/lexer.h"` (quotes) = a file in
  your project. You include `lexer.h` because the parser needs the `Token`
  type, which is defined there.
- `#pragma once` = "only paste this file in once, even if it's included from
  many places." Prevents duplicate-definition errors.

---

## Concept 2: `enum class` — a fixed set of named choices

```cpp
enum class StatementKind {
    CREATE_TABLE, DROP_TABLE, INSERT, SELECT, DELETE, SHOW_TABLES
};
```

An `enum` is a type that can only be one of a fixed list of named values.
Instead of storing the command as a string `"SELECT"` (easy to typo, slow to
compare), you store `StatementKind::SELECT`. The compiler guarantees it's one
of these six.

The `class` part (`enum class`) means you **must** write the full name
`StatementKind::SELECT`, not just `SELECT`. That avoids name clashes — which is
why your code uses `TokenType::SELECT` and `StatementKind::SELECT` and they
don't collide.

---

## Concept 3: `struct` — bundling related data together

```cpp
struct Condition {
    std::string column;
    std::string op;
    std::string value;
};
```

A `struct` groups several variables into one named package. A `Condition` holds
three strings that belong together (`id`, `=`, `1`). Your `Statement` struct
bundles everything the parser produces:

```cpp
struct Statement {
    StatementKind            kind;
    std::string              tableName;
    std::vector<ColumnDef>   columns;
    std::vector<std::string> values;
    bool                     hasWhere = false;   // ← default value
    Condition                where;
};
```

`hasWhere = false` is a **default member value** — if nobody sets it, it starts
as `false`. That's why `SELECT * FROM users` (no WHERE) correctly has
`hasWhere` stay false.

You access struct fields with a dot: `stmt.kind`, `cond.column`.

---

## Concept 4: `std::string` and `std::vector`

These are two standard-library tools you lean on constantly:

- `std::string` = text that can grow/shrink (unlike C's fixed char arrays).
  `"users"` lives in one.
- `std::vector<T>` = a resizable list of items of type `T`.
  `std::vector<ColumnDef>` is "a list of column definitions." You add to it
  with `.push_back(...)`:

```cpp
stmt.columns.push_back(col);   // append col to the list
```

The `<...>` is a **template** — `vector` is generic, and you fill in *what type*
it holds. `vector<std::string>` vs `vector<Token>` etc.

---

## Concept 5: `class` with `public` / `private`

```cpp
class Parser {
public:
    explicit Parser(const std::vector<Token>& tokens);
    Statement parse();
private:
    std::vector<Token> m_tokens;
    size_t             m_pos;
    Token& current();
    // ...
};
```

A `class` is like a `struct` but it bundles **data + the functions that work on
that data**, and controls access:

- `public:` = the outside world can use these (`parse()` is the one entry point
  others call).
- `private:` = only the Parser's own code can touch these. `m_tokens`,
  `m_pos`, and the helpers like `current()` are internal machinery — hidden so
  nobody else can mess with the cursor.

The `m_` prefix on `m_tokens`/`m_pos` is just a naming convention meaning
"member variable." These two **persist** across all the helper calls — they're
the parser's memory.

---

## Concept 6: The constructor and the initializer list

```cpp
Parser::Parser(const std::vector<Token>& tokens) : m_tokens(tokens), m_pos(0) {}
```

A **constructor** runs when you create a `Parser`. It has the same name as the
class.

- `Parser::Parser` — the `::` means "the `Parser` constructor that belongs to
  the `Parser` class." (You use `::` to attach `.cpp` definitions to the class
  declared in the `.h`.)
- The part after `:` is the **member initializer list**: `m_tokens(tokens)`
  copies the incoming tokens into the member, and `m_pos(0)` starts the cursor
  at position 0.
- `explicit` (in the header) is a safety keyword that stops C++ from
  auto-converting things into a Parser by accident. Minor, but good practice.

---

## Concept 7: References `&` and `const` — the most important C++ idea here

```cpp
Parser(const std::vector<Token>& tokens);
```

- `&` means **reference** = "work with the *original*, don't make a copy." A
  vector of tokens could be large; copying it is wasteful. `&` lets the
  function see the original directly.
- `const` means **read-only** = "I promise not to change it."
  `const std::vector<Token>&` = "I'll look at your tokens without copying them
  and without modifying them." This combo (`const T&`) is the standard way to
  pass things into functions efficiently and safely.

Your helpers return `Token&` (a reference to a token) so callers can read the
real token without copying it:

```cpp
Token& Parser::current() { return m_tokens[m_pos]; }
```

`bool Parser::check(TokenType t) const` — the `const` at the *end* means "this
function doesn't change the Parser." `check` only peeks, so it's marked const.

---

## Concept 8: The cursor pattern (`switch`, `m_pos++`)

```cpp
Token& Parser::advance() {
    Token& tok = m_tokens[m_pos];
    if (!check(TokenType::END_OF_INPUT)) m_pos++;
    return tok;
}
```

- `m_tokens[m_pos]` — square brackets get the item at that index in the vector
  (0-based).
- `m_pos++` — increment the cursor by 1 (move to the next token).
- The `if` guard stops the cursor from running off the end past
  `END_OF_INPUT`.

```cpp
Statement Parser::parse() {
    switch (current().type) {
        case TokenType::CREATE: advance(); return parseCreate();
        case TokenType::SELECT: advance(); return parseSelect();
        // ...
        default:
            throw std::runtime_error("expected a command keyword...");
    }
}
```

A `switch` is a clean multi-way branch: "look at `current().type`, and jump to
the matching `case`." Cleaner than a long `if / else if` chain. `default:`
handles "none of the above."

---

## Concept 9: Exceptions — `throw` and `std::runtime_error`

```cpp
Token& Parser::expect(TokenType t, const std::string& msg) {
    if (!check(t)) {
        throw std::runtime_error(msg + " (got '" + current().value + "')");
    }
    return advance();
}
```

When the input is malformed, you can't return a normal `Statement`. So you
**`throw`** an error. This immediately stops the current code and "bubbles up"
until something **catches** it. In `parser_demo.cpp`:

```cpp
try {
    Statement stmt = parser.parse();
    printStatement(stmt);
} catch (const std::exception& e) {
    std::cout << "SYNTAX ERROR: " << e.what() << "\n";
}
```

- `try { ... }` = "attempt this; it might throw."
- `catch (...) { ... }` = "if it threw, run this instead" — so a bad query
  prints a clean message instead of crashing.
- `std::runtime_error` is a ready-made error type that carries a message;
  `e.what()` retrieves that message.
- The `+` is **string concatenation** — gluing pieces of text together to build
  the message.

---

## Concept 10: Loops with `while (true)`, `break`, `continue`

```cpp
while (true) {
    ColumnDef col;
    col.name = expect(TokenType::IDENT, "expected column name").value;
    // ... read the type ...
    stmt.columns.push_back(col);

    if (check(TokenType::COMMA)) { advance(); continue; }  // more columns → loop again
    break;                                                  // no comma → stop
}
```

This reads a comma-separated list of unknown length:

- `while (true)` = loop forever, until something breaks out.
- `continue` = "skip to the next loop iteration" (here: there's a comma, so read
  another column).
- `break` = "exit the loop now" (no comma, the list is done).

---

## Putting it together — the mental model

1. Someone hands the `Parser` a `vector<Token>` (constructor stores it, cursor
   at 0).
2. They call `parse()`. It `switch`es on the first token and dispatches to a
   helper.
3. The helper walks forward with `current()` / `advance()` / `check()` /
   `expect()`, filling in a `Statement` struct.
4. It either `return`s the finished `Statement`, or `throw`s a clear error if
   the tokens don't fit the grammar.

That's **recursive descent**: each grammar rule (CREATE, INSERT, …) is its own
small function that consumes exactly the tokens it expects.

---

## Quick reference — concept → where to see it

| C++ concept                     | Where in the code                          |
|---------------------------------|--------------------------------------------|
| `#include` / `#pragma once`     | top of `parser.h`, `parser.cpp`            |
| `enum class`                    | `StatementKind` (parser.h), `TokenType` (lexer.h) |
| `struct`                        | `Statement`, `Condition`, `ColumnDef`      |
| `std::string` / `std::vector`   | fields of `Statement`                      |
| `class` + public/private        | `class Parser`                             |
| constructor + initializer list  | `Parser::Parser(...) : m_tokens(...)`      |
| references `&` + `const`        | `current()`, `expect()`, constructor param |
| `switch` / cursor               | `parse()`, `advance()`                     |
| exceptions (`throw`/`try`/`catch`) | `expect()`, `parser_demo.cpp`           |
| loops (`while`/`break`/`continue`) | `parseCreate()`, `parseInsert()`        |
