# The Parser

This file explains, in plain language, what the **parser** is, what goes *in*,
what comes *out*, and how to run it.

---

## 1. What is a parser?

A database can't "understand" the text you type. When you write:

```sql
SELECT * FROM users WHERE id = 1
```

…to the computer that's just a string of characters. Turning that string into
something the program can *act on* happens in three steps:

```
  "SELECT * FROM users WHERE id = 1"   ← raw text you type
            │
            ▼
   ┌─────────────┐
   │   LEXER     │   splits the text into small labeled pieces ("tokens")
   └─────────────┘
            │   [SELECT] [*] [FROM] [users] [WHERE] [id] [=] [1]
            ▼
   ┌─────────────┐
   │   PARSER    │   ← THIS IS MY PART
   └─────────────┘   reads the tokens and figures out the *meaning*
            │   "This is a SELECT, on table 'users', with a filter id = 1"
            ▼
   ┌─────────────┐
   │  EXECUTOR   │   actually does the work (fetches the rows)
   └─────────────┘
```

**The parser is the middle step.** It does not read raw text, and it does not
touch the database. Its only job is:

> Take the list of tokens and decide **what command this is** and **what its
> parts are**, then package that into one neat struct.

Think of it like reading a sentence. The lexer splits the sentence into words.
The parser understands the *grammar* — which word is the verb, which is the
subject, what the sentence is asking for.

---

## 2. Input and output

### Input: a list of `Token`s

A token is a tiny labeled piece of the query. In code (`src/lexer/lexer.h`):

```cpp
struct Token {
    TokenType   type;    // a label, e.g. SELECT, IDENT, INT_LITERAL
    std::string value;   // the actual text, e.g. "users", "1"
};
```

So the query `SELECT * FROM users` arrives at the parser as a list like this:

| type          | value    |
|---------------|----------|
| `SELECT`      | "SELECT" |
| `STAR`        | "*"      |
| `FROM`        | "FROM"   |
| `IDENT`       | "users"  |
| `END_OF_INPUT`| ""       |

(`IDENT` means "identifier" — a name the user chose, like a table or column
name. `END_OF_INPUT` is a marker that says "the tokens stop here.")

### Output: one `Statement` struct

The parser produces a single `Statement` (defined in `src/parser/parser.h`):

```cpp
struct Statement {
    StatementKind            kind;       // which command: SELECT, INSERT, ...
    std::string              tableName;  // which table it acts on
    std::vector<ColumnDef>   columns;    // used by CREATE TABLE
    std::vector<std::string> values;     // used by INSERT
    bool                     hasWhere;   // is there a WHERE filter?
    Condition                where;      // the filter, if hasWhere is true
};
```

For `SELECT * FROM users WHERE id = 1`, the parser fills it in like this:

```
kind      = SELECT
tableName = "users"
hasWhere  = true
where     = { column: "id", op: "=", value: "1" }
```

That `Statement` is what the executor will later run. **Tokens in → one
`Statement` out.** That is the whole job of the parser.

---

## 2b. Full worked examples (input from lexer → output from parser)

These show the exact handoff: the **left** side is what the lexer gives the
parser (a list of tokens), and the **right** side is what the parser produces
(a `Statement`).

### Example A — `CREATE TABLE users (id INT, name TEXT)`

**INPUT (tokens from the lexer):**

```
[CREATE "CREATE"] [TABLE "TABLE"] [IDENT "users"] [LPAREN "("]
[IDENT "id"] [TYPE_INT "INT"] [COMMA ","]
[IDENT "name"] [TYPE_TEXT "TEXT"] [RPAREN ")"]
[END_OF_INPUT ""]
```

**OUTPUT (Statement from the parser):**

```
kind      = CREATE_TABLE
tableName = "users"
columns   = [ {name:"id", type:"INT"}, {name:"name", type:"TEXT"} ]
hasWhere  = false
```

---

### Example B — `INSERT INTO users VALUES (1, 'Ada')`

**INPUT (tokens from the lexer):**

```
[INSERT "INSERT"] [INTO "INTO"] [IDENT "users"]
[VALUES "VALUES"] [LPAREN "("]
[INT_LITERAL "1"] [COMMA ","] [TEXT_LITERAL "Ada"] [RPAREN ")"]
[END_OF_INPUT ""]
```

**OUTPUT (Statement from the parser):**

```
kind      = INSERT
tableName = "users"
values    = [ "1", "Ada" ]
hasWhere  = false
```

---

### Example C — `SELECT * FROM users WHERE id = 1`

**INPUT (tokens from the lexer):**

```
[SELECT "SELECT"] [STAR "*"] [FROM "FROM"] [IDENT "users"]
[WHERE "WHERE"] [IDENT "id"] [EQ "="] [INT_LITERAL "1"]
[END_OF_INPUT ""]
```

**OUTPUT (Statement from the parser):**

```
kind      = SELECT
tableName = "users"
hasWhere  = true
where     = { column:"id", op:"=", value:"1" }
```

---

### Example D — a broken query `CREATE TABLE users (id INT`  (missing `)`)

**INPUT (tokens from the lexer):**

```
[CREATE "CREATE"] [TABLE "TABLE"] [IDENT "users"] [LPAREN "("]
[IDENT "id"] [TYPE_INT "INT"]
[END_OF_INPUT ""]
```

**OUTPUT (the parser does NOT return a Statement — it throws an error):**

```
SYNTAX ERROR: expected ')' after column list (got '')
```

> Notice the parser never reads raw text like `"users"` from the query string —
> it only ever sees **tokens** (the labeled pieces). And it never returns text
> back; it returns a structured **`Statement`** (or throws an error). That is
> the contract between the lexer, the parser, and the executor.

---

## 3. The commands it understands

| You type                                      | kind           | What gets filled in            |
|-----------------------------------------------|----------------|--------------------------------|
| `CREATE TABLE users (id INT, name TEXT)`      | `CREATE_TABLE` | tableName, columns             |
| `INSERT INTO users VALUES (1, 'Ada')`         | `INSERT`       | tableName, values              |
| `SELECT * FROM users`                         | `SELECT`       | tableName                      |
| `SELECT * FROM users WHERE id = 1`            | `SELECT`       | tableName, where               |
| `DELETE FROM users WHERE name = 'Linus'`      | `DELETE`       | tableName, where               |
| `DROP TABLE users`                            | `DROP_TABLE`   | tableName                      |
| `SHOW TABLES`                                 | `SHOW_TABLES`  | (nothing else)                 |

If the tokens don't match any valid command (for example a missing `)` or a
made-up keyword), the parser **throws an error** with a clear message instead
of crashing. That error handling is part of the parser's job too.

---

## 4. How the parser works (the idea)

The parser keeps a **cursor** — a position marker pointing at the current
token. It reads tokens left to right using four small helpers:

| Helper        | What it does                                                        |
|---------------|---------------------------------------------------------------------|
| `current()`   | look at the token under the cursor (don't move)                     |
| `advance()`   | take the current token and move the cursor forward one              |
| `check(t)`    | yes/no: is the current token of type `t`? (used to peek ahead)      |
| `expect(t)`   | the current token *must* be type `t` — consume it, or throw an error |

The main `parse()` function looks at the **first** token to decide which kind
of command it is, then calls the matching helper:

- sees `SELECT` → `parseSelect()`
- sees `INSERT` → `parseInsert()`
- sees `CREATE` → `parseCreate()`
- …and so on.

Each helper then walks through the tokens it expects. For example
`parseSelect()` says: "I expect a `*`, then `FROM`, then a table name, and
*maybe* a `WHERE`." This style is called a **recursive-descent parser** — a
common, readable way to write parsers by hand.

---

## 5. How to run the demo

The lexer and executor (my teammates' parts) aren't finished yet, so I can't
type real SQL end-to-end. Instead I built a small demo program that creates
token lists *by hand* (exactly what the lexer will produce) and prints the
`Statement` the parser builds from them.

```bash
cd build
cmake ..
make parser_demo
./parser_demo
```

Expected output (shortened):

```
=== SELECT * FROM users WHERE id = 1 ===
  kind      : SELECT
  table     : users
  where     : id = 1

=== CREATE TABLE users (id INT   [broken: missing ')'] ===
  SYNTAX ERROR: expected ')' after column list (got '')
```

The last case is a deliberately broken query — it shows the parser reports a
clean error instead of crashing.

> Note: `./mini_db` (the full program) won't run yet because it needs the lexer
> and executor. Demo `./parser_demo`, which tests **only** the parser.

---

## 6. Where the code lives

| File                        | What's in it                                        |
|-----------------------------|-----------------------------------------------------|
| `src/parser/parser.h`       | the data types (`Statement`, `Condition`, ...) and function declarations |
| `src/parser/parser.cpp`     | the actual parser code (my work)                    |
| `tools/parser_demo.cpp`     | the standalone demo that runs the parser            |
| `src/lexer/lexer.h`         | the `Token` / `TokenType` definitions (the input)   |

---

## 7. One-sentence summary (for the demo)

> "The parser is the stage that takes the lexer's tokens and turns them into a
> structured `Statement` the executor can run — tokens in, one `Statement` out
> — and it reports a clear error if the query is malformed."
