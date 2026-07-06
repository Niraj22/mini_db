# UPDATE: how it was added, stage by stage

This document explains how the `UPDATE` statement works in mini_db, starting
from what `UPDATE` even means, then following one statement through all four
stages, and ending with the honest list of caveats — the places where this
implementation is simpler than a real database.

For the general pipeline see [ARCHITECTURE.md](ARCHITECTURE.md) and
[DATA_FLOW.md](DATA_FLOW.md). This file is only about `UPDATE`.

---

## What UPDATE does

`INSERT` adds rows and `DELETE` removes them. `UPDATE` is the third kind of
change: it **edits rows that already exist**, overwriting chosen columns with
new values while leaving every other cell alone.

```sql
UPDATE <table> SET <col> = <value> [, <col> = <value> ...] [WHERE <col> <op> <value>]
```

Examples:

```sql
db> UPDATE users SET name = 'Grace' WHERE id = 2
db> UPDATE users SET name = 'Ada', age = 36 WHERE id = 1   -- multi-column
db> UPDATE users SET age = 0                               -- no WHERE = every row
```

Two things to notice in the grammar:

- **`SET` takes a list.** One statement can change several columns of the same
  row, so the parser must collect *pairs* of (column, value), not a single one.
- **`WHERE` is optional.** With it, only matching rows change; without it,
  *every* row changes. This mirrors real SQL — and is just as dangerous there.

---

## The journey of one UPDATE

We'll follow this line through the pipeline:

```sql
UPDATE users SET name = 'Grace', age = 30 WHERE id = 2
```

### Stage 1 — Lexer: two new words

The lexer's job is unchanged: split the line into tokens. All it needed to
learn was that `UPDATE` and `SET` are **keywords**, not table/column names.
That's one line in the keyword map (`src/lexer/lexer.cpp`) and two new entries
in the `TokenType` enum (`src/lexer/lexer.h`):

```cpp
{"UPDATE", TokenType::UPDATE}, {"SET",    TokenType::SET},
```

Every other token in the statement — identifiers, `=`, literals, commas — was
already handled. Our line becomes:

```
[UPDATE] [IDENT "users"] [SET] [IDENT "name"] [EQ] [TEXT_LITERAL "Grace"]
[COMMA] [IDENT "age"] [EQ] [INT_LITERAL "30"] [WHERE] [IDENT "id"] [EQ]
[INT_LITERAL "2"] [END_OF_INPUT]
```

This is the usual lesson of a hand-written lexer: **new syntax is cheap at
this stage** as long as it's made of existing character shapes.

### Stage 2 — Parser: a new shape of data

Here `UPDATE` needed real work, because no existing `Statement` field could
carry "a list of column = value pairs". `values` (used by INSERT) is just
values with no column names; `Condition` (used by WHERE) is one comparison,
not a list. So a new struct was added (`src/parser/parser.h`):

```cpp
struct Assignment {
    std::string column;   // which column to overwrite
    std::string value;    // the new value (still text — see DATA_FLOW.md)
};
```

and the `Statement` grew one field to hold them:

```cpp
std::vector<Assignment>  assignments;   // UPDATE ... SET
```

`parse()` dispatches on the first token as always — a new `case
TokenType::UPDATE` routes to `parseUpdate()`, which reads the grammar
left to right:

1. `expect` an identifier → `stmt.tableName`
2. `expect` the `SET` keyword
3. Loop: read `IDENT`, `EQ`, then a literal (number or `'text'`) into an
   `Assignment`; if the next token is a comma, `advance` and repeat.
4. If the next token is `WHERE`, reuse the existing `parseCondition()` —
   UPDATE didn't need its own WHERE logic, the one SELECT and DELETE use
   works unchanged.

For our example the parser hands the executor:

```cpp
Statement{
    kind        = UPDATE,
    tableName   = "users",
    assignments = [ {column: "name", value: "Grace"},
                    {column: "age",  value: "30"} ],
    hasWhere    = true,
    where       = { column: "id", op: "=", value: "2" }
}
```

### Stage 3 — Executor: DELETE's scan, but editing instead of dropping

`execUpdate()` (`src/executor/executor.cpp`) is deliberately shaped like
`execDelete()`: look up the table, walk every row, test each against the
WHERE. The difference is what happens to a matching row — DELETE drops it,
UPDATE overwrites cells in it.

The interesting decision is the **two-phase structure**:

**Phase 1 — resolve, before touching anything.** A `Row` is just a
`std::vector<std::string>`, so "column `name`" must be translated to "cell
index 1". This lookup is done for *every* SET column **up front**, and if any
column doesn't exist the whole statement fails with an error *before a single
row has changed*:

```cpp
// Resolve each SET column to its index up front, so a bad column name fails
// before we change anything (no half-applied update).
```

Why this matters: if the lookup happened lazily inside the row loop, a typo
like `SET name = 'x', agee = 5` would rename half the table and *then* error —
leaving data in a state the user never asked for. Checking everything first is
a tiny, hand-rolled version of what real databases guarantee with
transactions: **a statement either applies or it doesn't.**

It also makes the loop cheaper: the name→index search runs once per SET
column, not once per row.

**Phase 2 — scan and overwrite.** Walk the rows; skip any that fail the WHERE
(or skip nothing if there's no WHERE); for the rest, assign each new value
into its resolved cell index. Count the rows touched and report it:

```cpp
for (Row& row : table->rows) {
    if (stmt.hasWhere && !matchesWhere(row, *table, stmt.where)) continue;
    for (size_t k = 0; k < stmt.assignments.size(); ++k) {
        row[targets[k]] = stmt.assignments[k].value;
    }
    ++updated;
}
```

Note the loop takes `Row& row` — a *reference*, not a copy. Assigning through
it edits the real row inside the table. (SELECT's loop uses `const Row&`
because it only reads.)

Finally `m_storage.saveTable(*table, m_dataDir)` persists the table, exactly
like INSERT and DELETE do, and the executor prints `N row(s) updated`.

### Stage 4 — Storage: nothing to do

This is the payoff of the project's storage design. `saveTable()` doesn't
apply *changes* — it **rewrites the table's whole `.bin` file from the
in-memory `Table`** every time it's called (see [STORAGE.md](STORAGE.md)).
Since UPDATE already mutated the in-memory rows, the existing save writes the
new state with zero new storage code. The storage layer never learned that
UPDATE exists.

---

## Recap: what each stage needed

| Stage | Change | Size |
|-------|--------|------|
| Lexer | `UPDATE`, `SET` keywords + token types | 2 lines |
| Parser | `StatementKind::UPDATE`, `Assignment` struct, `assignments` field, `parseUpdate()` | ~55 lines |
| Executor | `execUpdate()`: resolve columns up front, edit matching rows in place, save | ~40 lines |
| Storage | nothing — `saveTable` already rewrites the file | 0 lines |

The pattern generalizes: adding a statement to this engine means *a keyword,
a parse function, an exec function* — storage only changes if the statement
needs a new way to remember things.

---

## Caveats

These are the honest limitations — each one is a place where a real database
does more work, and each is a good exercise to fix.

### 1. No type checking on SET values

`CREATE TABLE` records that a column is `INT` or `TEXT`, but `execUpdate`
never checks the new value against the column's type:

```sql
db> UPDATE users SET age = 'not a number' WHERE id = 1   -- accepted!
```

Because every cell is stored as a string, this "works"… until a later query
runs a numeric comparison on that column. `matchesWhere` calls `std::stoll`
on INT columns for `<` / `>`, and `stoll` **throws** on non-numeric text:

```sql
db> SELECT * FROM users WHERE age > 20
Error: stoll: no conversion
```

The REPL catches the exception so the program survives, but the bad cell is
already saved to disk. Real databases validate (or convert) on write so reads
never explode. *(Note: INSERT has the same gap — it checks the value count,
not the value types.)*

### 2. Values must be literals — no expressions

The parser only accepts a number or a quoted string after `=`. The classic

```sql
UPDATE users SET age = age + 1 WHERE id = 2   -- parse error
```

is not supported: there is no expression evaluator anywhere in the engine,
and `Assignment.value` is a single string, not a tree. Supporting it would
mean parsing expressions into a small AST and evaluating them per-row in the
executor — a whole new (and very instructive) subsystem.

### 3. A thrown WHERE error can leave a half-applied update *in memory*

The "resolve up front" trick protects against bad **SET** column names, but
the **WHERE** clause is only evaluated row by row inside the loop. If
`matchesWhere` throws partway through — say caveat #1 planted `'abc'` in an
INT column and the WHERE uses `>` — rows scanned *before* the bad one have
already been overwritten in memory, and `saveTable` is never reached:

- in memory: some rows updated, some not
- on disk: nothing updated

The two stay out of sync until the next successful save of that table. A real
database would roll the partial change back (transactions again). A cheap fix
here: collect matching row indexes in a first pass, and only assign in a
second pass once the whole scan has succeeded.

### 4. Every UPDATE rewrites the entire table file

Storage's simplicity has a price: changing one cell of one row rewrites the
whole `.bin` file. That's O(table size) disk work per statement — fine for a
learning project, unusable at scale. Real engines organize tables into fixed
size **pages** and write only the dirty ones, with a write-ahead log for
crash safety.

Related: if the process is killed *during* `saveTable`, the file can be left
truncated. There's no journal or atomic rename, so a crash at the wrong
moment can corrupt a table.

### 5. WHERE is one condition, and rows are found by scanning

Both inherited limits apply to UPDATE:

- `WHERE a = 1 AND b = 2` doesn't parse — `Condition` holds exactly one
  comparison (see [PARSER.md](PARSER.md)).
- There are no indexes, so UPDATE always scans every row even when the WHERE
  matches only one. Real databases use an index to jump straight to the
  matching rows.

### 6. Small semantic corner-cases

- **Duplicate SET columns:** `SET name = 'a', name = 'b'` is accepted;
  assignments apply in order, so the *last* one silently wins. Most real
  databases reject the duplicate.
- **The updated count counts matches, not changes:** `UPDATE users SET age =
  30` reports every row as updated even for rows whose age was already 30 —
  the executor doesn't compare old and new values.
- **No `updated_at`, triggers, or constraints:** nothing reacts to a row
  changing; UPDATE is a plain overwrite.

---

## Try it

```sql
db> CREATE TABLE users (id INT, name TEXT, age INT)
db> INSERT INTO users VALUES (1, 'Ada', 36)
db> INSERT INTO users VALUES (2, 'Grace', 45)
db> UPDATE users SET age = 37 WHERE id = 1
1 row(s) updated
db> UPDATE users SET name = 'Grace Hopper', age = 46 WHERE id = 2
1 row(s) updated
db> UPDATE users SET age = 0
2 row(s) updated
db> SELECT * FROM users
```

Restart the program and `SELECT` again — the changes survived, because
`saveTable` rewrote `data/users.bin` after each statement.
