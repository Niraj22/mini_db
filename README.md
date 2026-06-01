# mini_db

A tiny SQL database engine written from scratch in C++17.

You type SQL at a prompt, and mini_db parses it, runs it, and saves your tables
to disk. There are no external libraries and no magic — every step is plain code
you can read in an afternoon. It's built to **learn how a database works inside**,
not to power a real app.

---

## What you'll learn

Reading this codebase teaches you the same pipeline every real database uses:

1. **Lexing** — turning raw text into small labeled chunks called *tokens*.
2. **Parsing** — turning tokens into a structured command the program understands.
3. **Execution** — actually doing the work (creating tables, inserting rows, etc.).
4. **Storage** — keeping tables in memory and saving them to files on disk.

If you've ever wondered what happens between pressing Enter on a SQL query and
seeing results, this project walks you through it one small function at a time.

---

## How a query flows through the program

Everything starts in `main.cpp`, which runs a REPL (a Read-Eval-Print Loop — the
`db>` prompt that reads a line, runs it, and loops). Each line you type takes this
journey:

```
  "SELECT * FROM users"        ← what you type
            │
            ▼
   ┌─────────────────┐
   │     Lexer       │   breaks the text into tokens
   └─────────────────┘
            │   [SELECT] [*] [FROM] [users]
            ▼
   ┌─────────────────┐
   │     Parser      │   builds a Statement struct from the tokens
   └─────────────────┘
            │   Statement{ kind = SELECT, tableName = "users" }
            ▼
   ┌─────────────────┐
   │    Executor     │   carries out the Statement
   └─────────────────┘
            │   asks Storage for the table, prints the rows
            ▼
   ┌─────────────────┐
   │    Storage      │   holds tables in memory + reads/writes .bin files
   └─────────────────┘
            │
            ▼
      results printed to the screen
```

Each stage hands its output to the next. That's the whole engine.

---

## The pieces (in plain terms)

| File | What it does | Key idea |
|------|--------------|----------|
| `src/main.cpp` | The `db>` prompt. Reads a line and feeds it through the pipeline. | The "front door." |
| `src/lexer/` | **Lexer** — scans characters and groups them into `Token`s (a keyword, a number, a name…). | Like splitting a sentence into words. |
| `src/parser/` | **Parser** — reads the tokens and fills in a `Statement` (what kind of command, which table, which values). | Like understanding the grammar of the sentence. |
| `src/executor/` | **Executor** — looks at the `Statement` and performs the action against `Storage`. | The part that "does the thing." |
| `src/storage/` | **Storage** — keeps `Table`s in memory and saves/loads them as `.bin` files in `data/`. | The part that remembers. |

The data types that travel between stages live in the header (`.h`) files:
`Token` (lexer), `Statement` / `Condition` / `ColumnDef` (parser), and
`Table` / `Column` / `Row` (storage). Reading those three headers first is the
fastest way to understand the whole project — each function is documented with
what it takes, what it returns, and what it does.

---

## Folder structure

```
mini_db/
├── src/
│   ├── main.cpp          ← REPL entry point (the db> prompt)
│   ├── lexer/            ← text  → tokens
│   ├── parser/           ← tokens → Statement
│   ├── executor/         ← runs the Statement
│   └── storage/          ← in-memory tables + binary file I/O
├── data/                 ← .bin table files are saved here at runtime
├── CMakeLists.txt        ← build configuration
└── README.md             ← you are here
```

Each module is a pair: a `.h` header (the **what** — declarations and docs) and a
`.cpp` source (the **how** — the implementation).

---

## Build & run

You need a C++17 compiler and CMake (3.15+).

**macOS / Linux**
```bash
mkdir build && cd build
cmake ..
make
./mini_db
```

**Windows (Visual Studio 2022)**
Open the folder → VS detects `CMakeLists.txt` → press ▶

---

## Try it out

Once `./mini_db` is running, type SQL at the `db>` prompt:

```sql
db> CREATE TABLE users (id INT, name TEXT)
db> INSERT INTO users VALUES (1, 'Ada')
db> INSERT INTO users VALUES (2, 'Linus')
db> SELECT * FROM users
db> SELECT * FROM users WHERE id = 1
db> DELETE FROM users WHERE name = 'Linus'
db> SHOW TABLES
db> .exit
```

Your tables persist between runs because Storage writes them to `data/*.bin`.

---

## Supported commands

```sql
CREATE TABLE name (col TYPE, ...)        -- TYPE is INT or TEXT
INSERT INTO name VALUES (v1, v2, ...)
SELECT * FROM name [WHERE col = val]
DELETE FROM name WHERE col = val
DROP TABLE name
SHOW TABLES
```

Comparison operators in `WHERE`: `=`, `!=`, `<`, `>`.

Meta commands (handled by the REPL, not SQL): `.help` `.tables` `.exit`

---

## Where to start if you want to contribute

The functions are currently **stubs** — the signatures and documentation exist,
but the bodies say `// TODO: implement`. That's intentional: it's a working
skeleton you can fill in to learn. A good order to tackle them:

1. **Lexer** (`src/lexer/lexer.cpp`) — start with `peek`, `advance`, `isAtEnd`;
   then `tokenize`. Once this works you can print tokens and see the first stage.
2. **Parser** (`src/parser/parser.cpp`) — implement `parse` to dispatch to the
   `parse*` helpers based on the first keyword.
3. **Storage** (`src/storage/storage.cpp`) — get tables living in memory first
   (`createTable`, `getTable`), then add file I/O (`saveTable`, `loadTable`).
4. **Executor** (`src/executor/executor.cpp`) — wire each `exec*` handler to call
   into Storage and print results.
5. **main.cpp** — uncomment the pipeline at the bottom to connect everything.

Open the matching `.h` file alongside any `.cpp` you're working on — the header
explains every function's inputs, outputs, and purpose.

---
