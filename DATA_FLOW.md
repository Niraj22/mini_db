# Data Flow: what travels between stages, in what format, and why

This document follows a single SQL line through the four stages and, at every
hand-off, names **what data is sent**, **what data structure / format carries
it**, and **why that representation was chosen** over the alternatives.

For the *control* flow (which function calls which) see
[ARCHITECTURE.md](ARCHITECTURE.md). This file is only about the *data*.

```
  text          tokens             Statement          live Table          bytes
 (string)  ─►  (vector<Token>) ─► (struct)      ─►   (Table*) ─────────► (.bin file)
   │              │                  │                  │                    │
  Lexer         Parser            Executor           Storage             Storage
                                                    (memory)             (disk)
```

The guiding rule of the whole project: **each stage's output type is the next
stage's input type.** That single decision is why no stage needs adapters,
converters, or glue structs between it and its neighbour.

---

## Hand-off 0 — User → REPL

| | |
|---|---|
| **What is sent** | One line of SQL the user typed, e.g. `INSERT INTO users VALUES (10, 'Grace')` |
| **Data structure** | `std::string` (one line, read with `std::getline`) |
| **Why this format** | Text is the user's native interface. A line is the natural unit of one command, so the REPL processes the pipeline once per line. Keeping it a plain `std::string` means the lexer can index into it character by character with `m_pos`. |

Meta-commands (`.help`, `.exit`) are matched as raw strings **before** the
pipeline, so they never become tokens — they aren't SQL.

---

## Hand-off 1 — Lexer → Parser

| | |
|---|---|
| **What is sent** | The line broken into its smallest meaningful pieces ("words"): keywords, names, numbers, operators, punctuation |
| **Data structure** | `std::vector<Token>`, where `Token = { TokenType type; std::string value; }`, always terminated by an `END_OF_INPUT` token |
| **Why a `vector<Token>`** | A vector is a contiguous, index-addressable sequence — exactly what the parser's cursor (`m_pos`) needs to walk forward and `peek`/`advance`. The order of tokens *is* the order of the input, so no extra positioning data is required. |
| **Why split `type` from `value`** | `type` is the *category* the parser branches on (it never compares strings like `"SELECT"`); `value` is the *payload* it later copies (a table name, a number, a string literal). Separating them means the parser does fast enum comparisons for grammar and only touches the string when it needs the actual content. |
| **Why a terminating `END_OF_INPUT`** | A sentinel token means the parser can always call `current()` safely — it never has to bounds-check before looking at the "next" token. End-of-input becomes just another token type to match on. |

Example for `INSERT INTO users VALUES (10, 'Grace')`:

```
[INSERT] [INTO] [IDENT "users"] [VALUES] [LPAREN]
[INT_LITERAL "10"] [COMMA] [TEXT_LITERAL "Grace"] [RPAREN] [END_OF_INPUT]
```

Note: quotes are stripped from `TEXT_LITERAL` here, and `10` is still the
**string** `"10"` — the lexer classifies, it does not convert types. (Numeric
meaning is applied later, only when comparing.)

---

## Hand-off 2 — Parser → Executor

| | |
|---|---|
| **What is sent** | A single structured description of *what command to run* and *with which arguments* — grammar already validated |
| **Data structure** | one `Statement` struct |
| **Why a single struct (not a class hierarchy)** | All six commands fit in one flat struct with a `kind` tag; the executor does `switch (stmt.kind)`. For six small command shapes, a tagged struct is simpler to build, copy, and read than a polymorphic AST with virtual dispatch — and it keeps the parser/executor contract to one type. |

The `Statement` fields, and why each exists:

```cpp
struct Statement {
    StatementKind            kind;            // which command — the switch tag
    std::string              tableName;       // every command targets one table
    std::vector<ColumnDef>   columns;         // CREATE TABLE: column name+type list
    std::vector<std::string> values;          // INSERT: the row's values, in order
    bool                     hasWhere = false;// SELECT/DELETE: is there a filter?
    Condition                where;           // the filter, valid only if hasWhere
};
```

| Field | Carried as | Why |
|-------|-----------|-----|
| `kind` | `enum StatementKind` | An enum is the cheapest, clearest dispatch key; the executor's whole body is a switch on it. |
| `columns` | `vector<ColumnDef>` (`{name, type}`) | CREATE needs an **ordered** list of columns; order defines the column positions every later row relies on. |
| `values` | `vector<std::string>` | INSERT values are kept as **strings, in column order** — position `i` is column `i`. Strings because storage itself is string-typed (see below); no parsing of `10` into an int is needed or wanted here. |
| `hasWhere` + `where` | `bool` + `Condition` | A WHERE clause is optional, so a presence flag avoids needing a nullable/optional. `Condition = { column, op, value }` captures exactly `col <op> val`, all as strings. |

Why is `where.op` a `std::string` (`"="`, `">"`) rather than an enum? It is small
and only ever compared inside `matchesWhere`; keeping it a string keeps the
parser trivial and the comparison readable. (An enum would be marginally faster
but this is not a hot path.)

---

## Hand-off 3 — Executor ↔ Storage (in memory)

This is the only place the executor reaches into stored data, and it does **not**
copy the table — it asks for a pointer.

| | |
|---|---|
| **What is sent (request)** | A table name (`std::string`) |
| **What is returned** | `Table*` — a pointer to the **live** table in memory (or `nullptr` if it doesn't exist) |
| **Why a pointer, not a copy** | The executor mutates rows in place (INSERT appends, DELETE erases). Returning a pointer means the edit *is* the stored state — there's no "save the copy back" step that could drift. `nullptr` doubles as the "no such table" signal without exceptions. |

The `Table` it points at:

```cpp
using Row = std::vector<std::string>;          // one row = its cells, in column order

struct Column { std::string name; std::string type; };  // type = "INT" | "TEXT"

struct Table {
    std::string         name;
    std::vector<Column> columns;   // the schema, ordered
    std::vector<Row>    rows;      // the data, each row aligned to `columns`
};
```

| Choice | Why |
|--------|-----|
| **Row = `vector<string>`** | A row is a positional list whose `i`-th cell belongs to `columns[i]`. Vector gives O(1) indexed access by column position, which is exactly how `matchesWhere` resolves a column to a cell. |
| **Everything stored as `std::string`** | One uniform cell type means rows, serialization, and printing never branch on type. INT vs TEXT only matters in *one* place — comparison — where `matchesWhere` parses an INT column's strings to numbers on the fly (so `10 > 1`, not the lexical `"10" < "1"`). Type lives in the schema, not in every cell. |
| **Tables kept in an `unordered_map<string, Table>`** | Lookups are by name and must be fast; a hash map gives average O(1) `getTable`/`createTable`/`dropTable`. Ordering of tables doesn't matter (hence `tableNames()` is documented as unordered). |

For **reads** (SELECT/SHOW) the executor only reads through the pointer and never
touches disk — `loadAll` already pulled everything into the map at startup. For
**writes** it edits through the pointer, then immediately calls `saveTable` so
disk can't fall behind memory.

### What format the Executor actually sends to Storage

The executor never sends bytes, SQL, or any wire format to storage. It sends
**C++ values across a function-call boundary** — there is no serialization
*between* them. The format *is* the in-memory data structure:

| Operation | What the executor passes | C++ type sent |
|-----------|--------------------------|---------------|
| CREATE | the table name + a list of columns it built from `stmt.columns` | `std::string`, `std::vector<Column>` |
| INSERT | edits the row vector through the returned pointer | mutates `Table::rows` (a `vector<Row>`) in place |
| DELETE | rebuilds the kept rows, then assigns them back through the pointer | `std::vector<Row>` |
| SELECT/SHOW | asks for the data, reads it | gets back `Table*` / `vector<string>` |
| persist | hands the whole table to `saveTable` | `const Table&` (by reference, no copy) |

So the "format from executor to storage" is just the `Table` / `Row` / `Column`
structs passed by pointer or reference. Concretely, INSERT is two lines:

```cpp
table->rows.push_back(stmt.values);     // push a Row (vector<string>) onto the table
m_storage.saveTable(*table, m_dataDir); // hand the whole Table to be written
```

`stmt.values` is already a `vector<string>` and a `Row` is a `vector<string>`,
so the INSERT value list *is* the row — it drops straight in with no conversion.
(CREATE is the one place a tiny copy happens: parser `ColumnDef{name,type}` →
storage `Column{name,type}`, same two fields, different struct names.)

**Binary only appears at the very next step**, when `saveTable` turns that
in-memory `Table` into bytes on disk.

---

## Hand-off 4 — Storage → Disk: how the binary works

| | |
|---|---|
| **What is sent** | A whole `Table` serialized to bytes |
| **Format** | A custom **length-prefixed binary** layout in `data/<name>.bin` |
| **Why binary, not text/SQL/JSON** | The in-memory shape is already simple and known; a binary mirror is the smallest, fastest thing to write and read back, with no escaping, quoting, or parsing. We control both writer and reader, so a bespoke format costs nothing and avoids a serialization dependency. |
| **Why length-prefixed** | Strings can contain any byte (spaces, even the field delimiter you'd otherwise pick). Writing `length` then exactly that many bytes means the reader always knows precisely how much to read — no delimiters, no ambiguity, no escaping. Counts are written before lists for the same reason: read the count, then loop that many times. |

### The two primitives the whole format is built from

Everything on disk is just these two operations, applied repeatedly:

```cpp
// a fixed 4-byte little-endian number — used for every length and count
void writeUint32(ostream& os, uint32_t v) { os.write(&v, 4); }

// a string = its length (uint32) THEN exactly that many raw bytes
void writeString(ostream& os, const string& s) {
    writeUint32(os, s.size());     // 4 bytes: how long
    os.write(s.data(), s.size());  // then the characters themselves
}
```

`readUint32` / `readString` are the exact reverse: read 4 bytes into a number,
then (for a string) read *that many* following bytes. Because the reader uses the
length the writer stored, the two always agree on where each field ends — that is
the entire trick. The file is opened with `std::ios::binary` so bytes are written
verbatim (no newline translation).

### The byte layout of one `.bin` file

`saveTable` writes the table top to bottom in this exact order:

```
┌─ table name ──────────────────────────────────┐
│  uint32  name length                           │
│  bytes   name                                  │
├─ schema ──────────────────────────────────────┤
│  uint32  column count = C                      │
│  repeat C times:                               │
│     uint32  col name length   + bytes          │
│     uint32  col type length   + bytes  (INT/TEXT)
├─ data ────────────────────────────────────────┤
│  uint32  row count = R                         │
│  repeat R times:                               │
│     repeat C times:                            │
│        uint32  cell length    + bytes          │
└────────────────────────────────────────────────┘
```

Note there is **no per-row count** — every row has exactly `C` cells (enforced at
INSERT time), so the reader just loops `C` times per row. The column count read
once at the top drives every later loop.

### A real file, byte for byte

Table `users(id INT, name TEXT)` holding one row `[10, Grace]` becomes:

```
offset  bytes (hex)                 meaning
------  --------------------------  ------------------------------
0000    05 00 00 00                 name length = 5
0004    75 73 65 72 73              "users"
0009    02 00 00 00                 column count = 2
000d    02 00 00 00 69 64           len 2, "id"
0013    03 00 00 00 49 4e 54        len 3, "INT"
001a    04 00 00 00 6e 61 6d 65     len 4, "name"
0024    04 00 00 00 54 45 58 54     len 4, "TEXT"
002c    01 00 00 00                 row count = 1
0030    02 00 00 00 31 30           len 2, "10"     ← note: the digits "10",
0036    05 00 00 00 47 72 61 63 65  len 5, "Grace"     stored as text, not 0x0A
```

`10` is written as the two **characters** `'1' '0'`, not as a binary integer —
because in memory every cell is a `std::string`. Types are remembered in the
schema, not baked into the cell bytes.

### Reading it back (`loadTable` / `loadAll`)

`loadTable` runs the mirror image: read name, read `C`, loop `C` times for the
columns, read `R`, loop `R`×`C` times for the cells — rebuilding the identical
`Table`. At startup `loadAll` scans `data/` and calls `loadTable` on every `.bin`,
inserting each into the in-memory `unordered_map`. After that, reads are served
from memory and the file is only rewritten on the next write.

> One whole-file rewrite per write: `saveTable` always writes the *entire* table,
> not a delta. Simple and always-consistent (the file is never half-updated), at
> the cost of being O(table size) per change — fine for a teaching DB.

---

## The full round trip, one table

```
"INSERT INTO users VALUES (10, 'Grace')"          std::string        (user → REPL)
        │  Lexer
        ▼
[INSERT][INTO][IDENT users][VALUES][(]
[INT_LITERAL 10][,][TEXT_LITERAL Grace][)][END]    vector<Token>      (Lexer → Parser)
        │  Parser
        ▼
Statement{ kind=INSERT, tableName="users",
           values=["10","Grace"] }                 Statement struct   (Parser → Executor)
        │  Executor: getTable("users") → Table*
        ▼
table->rows.push_back({"10","Grace"})              Table in memory    (Executor ↔ Storage)
        │  Executor: saveTable(*table)
        ▼
data/users.bin  (name, cols, rows as
                 length-prefixed bytes)            binary file        (Storage → disk)
```

---

## Why this set of choices hangs together

- **One string type for cells** keeps every stage that *moves* data (parse,
  store, serialize, print) type-agnostic; only the one stage that *compares* data
  cares about INT vs TEXT.
- **Vectors everywhere there's order** (tokens, columns, values, rows) because
  position carries meaning — token order is the sentence, column order defines
  the row layout, value order matches columns.
- **A hash map only where lookup-by-name matters** (the table catalogue).
- **A pointer, not a copy, at the memory boundary** so edits and storage never
  diverge.
- **Length-prefixed binary on disk** because we own both ends and want the
  cheapest exact mirror of the in-memory `Table`.

> In one line: data starts as text, becomes an ordered list of typed tokens, then
> a single tagged struct, then ordered string-cell rows living in a name-keyed
> map, and finally a length-prefixed byte mirror on disk — each representation
> chosen to be the simplest thing the *next* stage can consume directly.
