# The Storage layer (the part that *remembers*)

This file explains, in plain language, what the **storage layer** is, what it
holds in memory, how it writes tables to disk as `.bin` files, and how those two
sides stay in sync. Storage is the last stage of the pipeline and the one that
makes your data survive after you close the program.

---

## 1. What is the storage layer?

The lexer and parser only *understand* a query. The executor *decides* what to
do. But something has to actually **keep the tables** — the columns, the rows,
the data you inserted — and remember them the next time you open `mini_db`.

That something is **Storage**.

```
   "INSERT INTO users VALUES (1, 'Ada')"
            │  Lexer + Parser turn this into a Statement
            ▼
   ┌─────────────┐
   │  EXECUTOR   │   decides: "append a row to the users table"
   └─────────────┘
            │  calls into…
            ▼
   ┌─────────────┐
   │   STORAGE   │   ← THIS IS MY PART
   └─────────────┘
       │       │
   in memory   on disk
   m_tables    data/users.bin
```

Storage has **two halves that mirror each other**:

| Half | What it is | Lives in |
|------|------------|----------|
| **In memory** | a map from table name → `Table`, fast to read/change | `m_tables` (RAM) |
| **On disk** | one `.bin` file per table, slow but *permanent* | `data/<name>.bin` |

The rule that ties them together:

> Memory is the **working copy** (fast). Disk is the **saved copy** (permanent).
> After every change, we write memory back to disk so the file always matches.

This is the same split every real database has. In big databases it's far more
clever (indexes, pages, caches), but the core idea is identical: a fast copy you
work with, and a durable copy you trust.

---

## 2. What Storage holds — the data types

These three types (`src/storage/storage.h`) are what a "table" actually *is* in
this project:

```cpp
using Row = std::vector<std::string>;     // one row = a list of cell values

struct Column {
    std::string name;   // e.g. "id"
    std::string type;   // "INT" or "TEXT"
};

struct Table {
    std::string         name;     // "users"
    std::vector<Column> columns;  // [ {id, INT}, {name, TEXT} ]
    std::vector<Row>    rows;      // [ ["1","Ada"], ["2","Linus"] ]
};
```

A picture of one `Table` in memory:

```
Table "users"
┌─────────────────────────────────────────┐
│ name: "users"                            │
│                                          │
│ columns:  [ id : INT ] [ name : TEXT ]   │
│                                          │
│ rows:     ┌──────┬─────────┐             │
│           │  1   │   Ada   │   ← Row 0   │
│           ├──────┼─────────┤             │
│           │  2   │  Linus  │   ← Row 1   │
│           └──────┴─────────┘             │
└─────────────────────────────────────────┘
```

> **Notice:** every value is a `std::string` — even the `INT` `1` is stored as the
> text `"1"`. This keeps storage dead simple: every cell is just text. The
> *meaning* of the type (comparing `id < 5` as a number) is the executor's job,
> not Storage's. Storage only stores and retrieves.

All the tables together live in one map:

```cpp
std::unordered_map<std::string, Table> m_tables;
//                     │           │
//                table name    the Table
//                 "users"  →   {columns, rows}
```

An `unordered_map` is a **hash map**: look up a table by name in roughly constant
time, no matter how many tables there are. That's why `getTable("users")` is fast.

---

## 3. The jobs Storage does (the public functions)

Every function in `storage.h` falls into one of two groups — **memory** work or
**disk** work:

| Function | Group | What it does | Who calls it |
|----------|-------|--------------|--------------|
| `createTable(name, cols)` | memory | add a new empty table; refuse a duplicate name | executor (CREATE TABLE) |
| `getTable(name)` | memory | find a table so its rows can be read/changed | executor (INSERT/SELECT/DELETE) |
| `tableNames()` | memory | list every table name | executor (SHOW TABLES) |
| `dropTable(name, dir)` | both | remove from memory **and** delete the file | executor (DROP TABLE) |
| `saveTable(table, dir)` | disk | write one table to `dir/<name>.bin` | after any change |
| `loadTable(path)` | disk | read one `.bin` back into a `Table` | by `loadAll` |
| `loadAll(dir)` | disk | at startup, load every `.bin` in `data/` | `main` on boot |

The split that matters:

- **Memory functions** are easy — they just touch `m_tables` (a map). Insert,
  look up, list keys, erase.
- **Disk functions** are the heart of this layer — turning a `Table` (a tree of
  strings and vectors) into a flat row of bytes in a file, and back again. That
  process has a name: **serialization**.

---

## 4. Serialization — turning a Table into bytes

A file on disk is just a flat sequence of bytes — no structs, no vectors, no
field names. To save a `Table` we must **flatten** it into bytes; to load it we
must **rebuild** the struct from those bytes. Going one way is *serializing*; the
reverse is *deserializing*.

The whole challenge is one question:

> When reading bytes back, **how do I know where one piece ends and the next
> begins?** The file doesn't have commas or newlines I can trust — a table name
> or a text value could itself contain any character.

The classic, bullet-proof answer is **length-prefixing**: before every piece of
text, write down *how many bytes it is*. Then the reader knows exactly how much
to read.

```
to write the string "Ada":
   ┌──────────────┬─────┬─────┬─────┐
   │   3 (length) │ 'A' │ 'd' │ 'a' │
   └──────────────┴─────┴─────┴─────┘
      4 bytes        the 3 text bytes

to read it back:
   1. read the length  → 3
   2. read exactly 3 more bytes → "Ada"
   3. done — we know precisely where it ended
```

That single trick — *length, then bytes* — is all we need. Everything else is
applying it repeatedly.

### The two tiny primitives

All of serialization is built from just two helper pairs:

| Helper | Writes / reads | How |
|--------|----------------|-----|
| `writeUint32` / `readUint32` | a number (a length or a count) | 4 raw bytes |
| `writeString` / `readString` | a piece of text | a uint32 length, then that many bytes |

Notice `writeString` is *built from* `writeUint32`: write the length as a
uint32, then dump the characters. Once these two exist, saving a whole table is
just calling them in the right order.

---

## 5. The `.bin` file format (the layout on disk)

Here is the exact recipe `saveTable` writes and `loadTable` reads. Read it
top-to-bottom — that's the order the bytes appear in the file.

```
┌──────────────────────────────────────────────────────────────┐
│  MINI_DB  .bin  FILE LAYOUT                                    │
├──────────────────────────────────────────────────────────────┤
│                                                                │
│  [ table name ]        ← writeString : len + "users"          │
│                                                                │
│  [ column count = 2 ]  ← writeUint32                           │
│     ├─ [ col 0 name ]  ← writeString : "id"                    │
│     ├─ [ col 0 type ]  ← writeString : "INT"                   │
│     ├─ [ col 1 name ]  ← writeString : "name"                  │
│     └─ [ col 1 type ]  ← writeString : "TEXT"                  │
│                                                                │
│  [ row count = 2 ]     ← writeUint32                           │
│     ├─ Row 0 :  [ "1" ] [ "Ada" ]     ← 2 strings             │
│     └─ Row 1 :  [ "2" ] [ "Linus" ]   ← 2 strings             │
│                                                                │
└──────────────────────────────────────────────────────────────┘
```

In words, the format is:

1. the **table name** (one string)
2. a **column count**, then for each column: its **name** and its **type** (two
   strings per column)
3. a **row count**, then for each row: one string **per column**

Because we wrote the column count first, the reader knows how many columns each
row has, so it knows exactly how many strings to read per row. Counts before
lists, lengths before text — the file is fully self-describing. Nothing is
guessed.

### A worked example — `users` with two rows

If you run:

```sql
CREATE TABLE users (id INT, name TEXT)
INSERT INTO users VALUES (1, 'Ada')
INSERT INTO users VALUES (2, 'Linus')
```

…then `data/users.bin` contains this byte stream (lengths shown as numbers,
text shown in quotes):

```
5 "users"          ← table name
2                  ← 2 columns
   2 "id"   3 "INT"
   4 "name" 4 "TEXT"
2                  ← 2 rows
   1 "1"   3 "Ada"
   1 "2"   5 "Linus"
```

Reading it back, `loadTable` walks the same order: read the name, read the
column count (2) and that many name/type pairs, read the row count (2) and that
many rows of 2 values each → it has rebuilt the exact `Table` from section 2.

---

## 6. How the two halves stay in sync

The danger with a "fast copy + saved copy" design is they **drift apart** — you
change memory but forget to save, and the next run loses your data. mini_db
avoids that with one simple discipline:

> **Save right after every change.** Whenever the executor changes a table
> (create, insert, delete), it calls `saveTable` so the `.bin` file is rewritten
> to match memory immediately.

```
        ┌─────────────── one run of the program ──────────────────┐
        │                                                          │
 boot ──►  loadAll(data/)        disk ──► memory   (read saved tables)
        │                                                          │
 work  ──►  createTable / getTable+edit                            │
        │        │                                                 │
        │        └──► saveTable()  memory ──► disk  (after change) │
        │                                                          │
 quit  ──►  (nothing to do — disk already matches memory)          │
        └──────────────────────────────────────────────────────────┘
```

- **On boot:** `loadAll` scans `data/` for `*.bin` files and calls `loadTable` on
  each, refilling `m_tables`. Disk → memory.
- **While running:** reads come from memory (fast). Every write is followed by a
  `saveTable`. Memory → disk.
- **On `DROP TABLE`:** `dropTable` erases the table from `m_tables` **and** deletes
  its `.bin` file — otherwise `loadAll` would resurrect it next boot.

This "rewrite the whole table file after each change" approach is deliberately
naïve — real databases append small changes instead of rewriting everything. But
it's *correct* and easy to read, which is the whole point of mini_db.

---

## 7. Where Storage sits in the pipeline

Storage is the only stage that talks to the outside world (the filesystem). The
executor is the only thing that talks to Storage — nothing reaches into
`m_tables` directly.

```
 main.cpp
   │  Storage storage;  storage.loadAll("data");   ← boot: disk → memory
   ▼
 REPL loop, per line:
   Lexer ─► Parser ─► Statement ─► Executor ──┐
                                              │ getTable / createTable /
                                              │ dropTable / saveTable
                                              ▼
                                          Storage  ⇄  data/*.bin
```

The contract is small and clean:

> The **executor** asks Storage to find, create, change, or drop tables. Storage
> handles **all** the memory and file details and hands back plain `Table*` /
> `bool` / `vector<string>` results. No SQL, no tokens, no parsing down here —
> just tables and bytes.

---

## 8. Where the code lives

| File | What's in it |
|------|--------------|
| `src/storage/storage.h` | the `Table` / `Column` / `Row` types and the function declarations |
| `src/storage/storage.cpp` | the actual storage code — `m_tables`, serialization, file I/O |
| `data/` | where the `.bin` files are written at runtime |
| `src/executor/executor.cpp` | the next stage — the only caller of Storage |

---

## 9. One-sentence summary

> "Storage is the part that remembers: it keeps every table in a fast in-memory
> map and mirrors each one to a self-describing, length-prefixed `.bin` file on
> disk — saving after every change and reloading everything on startup — so your
> data survives between runs."
