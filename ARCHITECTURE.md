# Architecture: how the four stages work in sequence

mini_db is a pipeline. One line of SQL flows through four stages, each handing
its output to the next:

```
  text  ──Lexer──►  tokens  ──Parser──►  Statement  ──Executor──►  actions on  ──►  Storage
 (string)         (vector<Token>)        (struct)                   tables          (memory + .bin files)
```

The key idea: **each stage's output type is the next stage's input type.** No glue,
no conversion — the lexer's `vector<Token>` *is* what the parser reads, the
parser's `Statement` *is* what the executor runs.

| Stage | Folder | Turns… | …into | Main entry |
|-------|--------|--------|-------|------------|
| Lexer | `src/lexer/` | raw text | a list of tokens | `tokenize()` |
| Parser | `src/parser/` | tokens | a `Statement` | `parse()` |
| Executor | `src/executor/` | a `Statement` | real actions | `execute()` |
| Storage | `src/storage/` | actions | tables in memory + on disk | `getTable()` / `saveTable()` |

`src/main.cpp` is the REPL that chains them together, once per line you type.

---

## The data types that travel between stages

Reading these three headers is the fastest way to understand the whole project,
because the types *are* the contract between stages:

- **`Token`** (`lexer.h`) — `{ TokenType type; std::string value; }`
- **`Statement`** (`parser.h`) — `{ kind, tableName, columns, values, hasWhere, where }`
- **`Table`** (`storage.h`) — `{ name, vector<Column> columns, vector<Row> rows }`

---

## Stage 1 — Lexer: text → tokens

Walks the input one character at a time and groups it into labeled `Token`s — a
keyword, a name, a number, a symbol. Like splitting a sentence into words; it
doesn't care about grammar yet.

| Function | Role |
|----------|------|
| `tokenize()` | **entry** — loop the text, emit the token list, end with `END_OF_INPUT` |
| `peek()` / `advance()` / `isAtEnd()` | the character cursor: look / consume / detect end |
| `skipWhitespace()` | skip runs of spaces, tabs, newlines |
| `readIdentifierOrKeyword()` | read a word; keyword (`SELECT`) or name (`users`)? |
| `readIntLiteral()` / `readTextLiteral()` | read `10` / read `'Grace'` (quotes stripped) |

**Out:** `std::vector<Token>`. Throws on an unknown character.

## Stage 2 — Parser: tokens → Statement

Reads the tokens, checks the *grammar*, and fills in a `Statement` describing the
command. This is **recursive descent**: each grammar rule is its own function.

| Function | Role |
|----------|------|
| `parse()` | **entry** — `switch` on the first token, dispatch to a `parse*` helper |
| `parseCreate` / `parseInsert` / `parseSelect` / `parseDelete` / `parseDrop` / `parseShow` | one per command |
| `parseCondition()` | a WHERE clause: `column op value` |
| `current()` / `advance()` / `check()` / `expect()` | the token cursor; `expect()` throws on a grammar error |

**Out:** a `Statement`. Throws on a syntax error.

## Stage 3 — Executor: runs the Statement

Turns the parsed command into a real action by calling Storage. It is the **only**
thing that talks to Storage.

| Function | Role |
|----------|------|
| `execute(stmt)` | **entry** — `switch (stmt.kind)`, dispatch to a handler |
| `execCreateTable` | `ColumnDef`→`Column`, `createTable` + `saveTable` |
| `execInsert` | `getTable`, append the row, `saveTable` |
| `execSelect` | `getTable`, filter by WHERE, `printTable` |
| `execDelete` | `getTable`, drop matching rows, `saveTable` |
| `execDropTable` / `execShowTables` | `dropTable` / `tableNames` |
| `matchesWhere()` | does one row satisfy the WHERE? (`= != < >`) |
| `printTable()` | print a width-aligned result table |

## Stage 4 — Storage: remembers the tables

Keeps tables in a fast in-memory map (`m_tables`) and mirrors each to a
`data/<name>.bin` file so data survives between runs.

| Function | Role |
|----------|------|
| `createTable()` | add a new empty table (reject duplicate names) |
| `getTable()` | return a **pointer** to the live table — callers read/edit in place |
| `tableNames()` | list all table names |
| `dropTable()` | remove from memory **and** delete the file |
| `saveTable()` | serialize a `Table` → `data/<name>.bin` (memory → disk) |
| `loadTable()` | deserialize one `.bin` → `Table` (disk → memory) |
| `loadAll()` | at startup, load every `.bin` in `data/` |

Built on length-prefix helpers `writeString`/`readString`, `writeUint32`/`readUint32`
(see `STORAGE_CONCEPTS.md`).

---

## The glue — `main.cpp` (the REPL)

```cpp
Storage  storage;  storage.loadAll("data");   // boot: disk → memory
Executor executor(storage, "data");

while (read a line) {
    Lexer  lexer(line);    auto tokens = lexer.tokenize();   // 1. text   -> tokens
    Parser parser(tokens); auto stmt   = parser.parse();     // 2. tokens -> Statement
    executor.execute(stmt);                                  // 3. run it -> Storage
}
```

One `try/catch` wraps all three stages, so a bad query at *any* stage prints
`Error: …` instead of crashing the loop. `.help` and `.exit` are handled before
the pipeline as meta commands.

---

## Worked trace A — a WRITE query

Input: `INSERT INTO users VALUES (10, 'Grace')`

```
 1. LEXER  tokenize()
    [INSERT][INTO][IDENT users][VALUES][(][INT_LITERAL 10][,][TEXT_LITERAL Grace][)][END]

 2. PARSER  parse() → switch sees INSERT → parseInsert()
    Statement{ kind=INSERT, tableName="users", values=["10","Grace"] }

 3. EXECUTOR  execute() → execInsert()
       getTable("users")            → pointer to the live table
       check values.size()==columns → 2 == 2 ✓
       table->rows.push_back({"10","Grace"})   (change in memory)
       saveTable(*table, "data")               (memory → disk)

 4. STORAGE  saveTable()
       create_directories("data")
       write: name, column count + cols, row count + every value
       → data/users.bin rewritten so disk matches memory
```

Result printed: `1 row inserted`. The new row is now in **both** memory and disk.

---

## Worked trace B — a READ query (with WHERE)

Input: `SELECT * FROM users WHERE id > 1`, with `users` holding
`[1, Ada]` and `[10, Grace]`.

```
 1. LEXER  tokenize()
    [SELECT][STAR][FROM][IDENT users][WHERE][IDENT id][GT][INT_LITERAL 1][END]

 2. PARSER  parse() → switch sees SELECT → parseSelect() → parseCondition()
    Statement{ kind=SELECT, tableName="users",
               hasWhere=true, where={ column="id", op=">", value="1" } }

 3. EXECUTOR  execute() → execSelect()
       getTable("users")  → pointer to the live table
       for each row, matchesWhere(row, table, where):
           find column "id"  → index 0
           cell = row[0]
           op ">" and column type is INT → compare as numbers:
              row [1, Ada]   : 1  > 1  → false → skip
              row [10, Grace]: 10 > 1  → true  → keep
       printTable(table, [ [10,Grace] ])
```

Output:

```
id | name
---+------
10 | Grace
(1 row)
```

> Note: no disk access here. `loadAll` already pulled every table into memory at
> startup, so reads are served entirely from RAM. (`WHERE id > 1` matched `10`,
> not the smaller `1` — because INT columns compare **numerically**, not as text;
> as text, `"10" < "1"` would be wrong.)

---

## The two paths, summarized

- **Write path** (CREATE / INSERT / DELETE / DROP): the executor changes the table
  in memory via `getTable`, then **immediately `saveTable`** (or `dropTable`) so
  the `.bin` file always matches memory. Disk is never stale.
- **Read path** (SELECT / SHOW): the executor reads straight from memory
  (`getTable` / `tableNames`) — no disk needed, because startup `loadAll` already
  loaded everything.

```
                       ┌──────────── memory (m_tables) ────────────┐
   boot:  loadAll  ────►                                            │
   read:  SELECT/SHOW ──► getTable / tableNames  (memory only)      │
   write: INSERT/...  ──► getTable + edit ──► saveTable ──► disk ───┘
```

---

## One-sentence summary

> Text becomes **tokens** (Lexer), tokens become a **Statement** (Parser), the
> Statement becomes **actions** (Executor), and those actions read and write
> **tables** that live in memory and are mirrored to `.bin` files (Storage) —
> chained once per line by the REPL in `main.cpp`.
