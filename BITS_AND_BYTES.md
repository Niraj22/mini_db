# Bits & bytes: what memory really is, and how it gets allocated

[STORAGE_CONCEPTS.md](STORAGE_CONCEPTS.md) explains how mini_db turns tables
into bytes on disk. This doc goes one level *lower*: what a bit and a byte
actually are, how numbers and text live inside them, and what "allocating
memory" means when mini_db creates a `Token`, a `Row`, or a `Table`.

Everything here uses this project's own types as examples.

---

## 1. A bit: the smallest possible fact

A **bit** is one switch that is either off or on — `0` or `1`. That's it.
Physically it's a tiny electric charge (RAM) or a magnetic/electronic state
(disk), but as programmers we only care about the two values.

One bit can distinguish exactly **2** things. Each extra bit *doubles* that:

```
1 bit    0 1                                    → 2 values
2 bits   00 01 10 11                            → 4 values
3 bits   000 001 010 011 100 101 110 111        → 8 values
...
8 bits                                          → 256 values
32 bits                                         → 4,294,967,296 values
64 bits                                         → 18,446,744,073,709,551,616
```

Rule: **n bits → 2ⁿ values.** Every limit you've ever seen in computing
(255, 65535, 4 GB, 9.2 quintillion) is just 2ⁿ or 2ⁿ−1 for some n.

---

## 2. A byte: 8 bits, the unit everything is measured in

Memory isn't addressed bit by bit — the smallest chunk you can read or write
is a **byte**: 8 bits, so 256 possible values (0–255).

```
one byte:   ┌───┬───┬───┬───┬───┬───┬───┬───┐
            │ 0 │ 1 │ 0 │ 0 │ 0 │ 0 │ 0 │ 1 │   = 65
            └───┴───┴───┴───┴───┴───┴───┴───┘
             128  64  32  16   8   4   2   1     ← what each position is worth
```

Reading it: the bits that are ON are worth 64 and 1, so the byte holds
**64 + 1 = 65**. Binary is just place-value counting where each column is
worth ×2 instead of ×10.

The same byte can *mean* different things depending on how you interpret it:

```
0100 0001  read as a number     →  65
0100 0001  read as ASCII text   →  'A'
0100 0001  read as part of a 4-byte int, a pixel, an opcode...
```

**Bytes have no built-in meaning.** The program decides. That's why
`loadTable` must read the `.bin` file in *exactly* the order `saveTable`
wrote it — the bytes themselves don't say what they are.

### Hexadecimal — the notation for bytes

Writing 8 bits is clumsy, so bytes are shown as two **hex** digits
(0–9, A–F; each hex digit = 4 bits):

```
binary   0100 0001      1111 1111      0000 0101
hex         41              FF             05
decimal     65             255              5
```

When earlier docs show file bytes like `05 00 00 00 u s e r s`, those pairs
are hex.

---

## 3. How mini_db's values look as bytes

### Text: one byte per character (ASCII)

Every character has an agreed number, e.g. `'A'`=65, `'a'`=97, `'0'`=48. So
the name `Ada` in `users.bin` is literally three bytes:

```
'A'   'd'   'a'
 65   100    97        (decimal)
 41    64    61        (hex)
```

### Numbers: fixed-width, little-endian

`writeUint32` stores a count as **exactly 4 bytes** (32 bits → values up to
~4.29 billion). The number 5 is:

```
value 5 as uint32:   05 00 00 00
                     ▲
                     least significant byte first  = "little-endian"
```

Why is the 5 *first*? x86/ARM CPUs store multi-byte numbers with the
smallest-value byte at the lowest address (little-endian). `writeUint32`
copies the CPU's own representation, so that's what lands in the file
(see STORAGE_CONCEPTS.md's endianness note).

### The twist: mini_db stores its INTs as text

A cell with id `1` is stored as the *character* `'1'` (byte 49), not the
number 1 (byte 01). The byte for the character `'1'` and the byte for the
number 1 are **different bytes**:

```
the number 1  (uint32):   01 00 00 00
the text "1"  (length-prefixed): 01 00 00 00  31
                                 └── length ──┘ └ '1' is byte 0x31 = 49
```

That's why `WHERE age > 9` needs `std::stoll` — the engine must *convert*
text bytes back into a real number before `<` and `>` mean numeric order.

### Fixed-size C++ types — how many bytes each

| Type | Size | Distinct values | Used in mini_db for |
|------|------|-----------------|---------------------|
| `char` | 1 byte | 256 | each character of a string |
| `bool` | 1 byte | 2 (wasteful, but bytes are the minimum) | `hasWhere` |
| `uint32_t` | 4 bytes | ~4.29 billion | lengths & counts in `.bin` files |
| `long long` | 8 bytes | ~18.4 quintillion | numeric WHERE comparisons (`stoll`) |
| a pointer (`Table*`) | 8 bytes | one per memory address | `getTable()`'s return |

A pointer is just a number too — the *address* (byte-position in RAM) where
something else lives.

---

## 4. RAM as one giant numbered street

Picture all of RAM as billions of boxes in a row, each holding one byte,
each with an address:

```
address:   ...  1000   1001   1002   1003   1004   1005   1006  ...
          ┌────┬──────┬──────┬──────┬──────┬──────┬──────┬────┐
value:    │ .. │  05  │  00  │  00  │  00  │ 'u'  │ 's'  │ .. │
          └────┴──────┴──────┴──────┴──────┴──────┴──────┴────┘
```

"Allocating memory" means: **claiming a run of consecutive boxes so nobody
else uses them, and getting back the address of the first one.** Freeing
means giving them back. Every variable you've ever declared lives at some
address like this.

A program gets two different places to claim boxes from: the **stack** and
the **heap**.

---

## 5. The stack: automatic, fast, small

Every function call gets a **stack frame** — a block of memory for its local
variables, stacked on top of the caller's frame. Returning from the function
pops the frame off; the memory is reclaimed *automatically and instantly*.

When the REPL calls the pipeline, the stack looks like:

```
        │                    │
        ├────────────────────┤
        │ tokenize()'s frame │ ← top: locals of the function running now
        ├────────────────────┤     (dies when tokenize returns)
        │ main()'s loop frame│    line, tokens, stmt live here
        ├────────────────────┤
        │ main()'s frame     │    storage, executor live here
        └────────────────────┘
              the stack (grows and shrinks with calls)
```

Stack allocation is nearly free — just moving one pointer — but the stack is
small (a few MB) and a frame's variables **die when the function returns**.
So: where do a table's ten thousand rows live? They can't all sit in a
frame. That's the heap's job.

---

## 6. The heap: ask for memory, any size, any lifetime

The **heap** is the big open pool of RAM a program can claim from at runtime
(`new` in C++, ultimately `malloc`, ultimately the OS). You ask for N bytes,
you get an address, and the memory stays yours *until you free it* —
regardless of which function is running.

You rarely see `new` in mini_db, because `std::string` and `std::vector` do
the heap work for you. Here's what they actually are:

### Anatomy of a `std::string`

```
on the STACK (the variable itself, small and fixed size):
┌─────────────────────────┐
│ ptr      ──────────────────────┐
│ size     = 5            │      │
│ capacity = 15           │      │
└─────────────────────────┘      ▼
                     on the HEAP: │G│r│a│c│e│ │ │ │ │ │ │ │ │ │ │
                                  └── the actual characters ──────┘
```

The string *object* is a little fixed-size handle (pointer + size +
capacity). The characters live in a heap block it owns. (Small strings get
stored inside the handle itself — the "small string optimization" — which is
why short names like `"id"` may allocate nothing at all.)

### Anatomy of mini_db's actual data

`Row` is `vector<string>`, and `Table` holds `vector<Row>`. So the table
`users` with 2 rows is a **tree of heap blocks**:

```
Table (inside Storage's map, on the heap)
 ├─ name "users"            → heap block: u s e r s
 ├─ columns (vector) ptr    → heap block: [Column{"id","INT"}, Column{"name","TEXT"}]
 └─ rows    (vector) ptr    → heap block: [ Row 0 | Row 1 ]
                                             │       │
                              Row 0 ptr ─────┘       └───── Row 1 ptr
                              → heap: ["1","Ada"]           → heap: ["2","Linus"]
                                        │    │
                                        ▼    ▼
                                    "1"     "Ada"     (each cell: its own chars)
```

Every arrow is a pointer; every box is a separately allocated run of bytes.
This is exactly why the table **can't be written to disk as-is** (the
serialization problem in STORAGE_CONCEPTS.md): the arrows are RAM addresses
that mean nothing after the program exits. `saveTable` flattens this tree
into one straight line of bytes; `loadTable` rebuilds the tree — with brand
new addresses — from that line.

---

## 7. How a vector grows: allocation in action

Watch what the heap does when `INSERT` appends rows with
`table->rows.push_back(...)`:

```
capacity 2, size 2:      [ Row0 | Row1 ]          ← block is full
push_back(Row2):
  1. allocate a NEW block twice as big
  2. move the old rows across
  3. free the old block
capacity 4, size 3:      [ Row0 | Row1 | Row2 |   ]
push_back(Row3):         [ Row0 | Row1 | Row2 | Row3 ]   ← no allocation, fits
push_back(Row4):         → grow again to capacity 8...
```

Two things to take away:

- **`size` vs `capacity`**: size = elements in use; capacity = elements the
  current block *could* hold. Growth doubles capacity so that N appends cost
  only about log₂(N) reallocations.
- **Growing moves everything.** After a `push_back`, the rows may live at
  completely different addresses. This is why `getTable()` returning a
  `Table*` is safe (the map keeps each `Table` at a stable location) but
  keeping a pointer *to a row* across an insert would be a bug.

Freeing is automatic here too — when a `Table` is erased from the map
(`DROP TABLE`), its vectors' destructors run, which free the row blocks,
which free each string's characters. Ownership flows down the tree; nothing
leaks. That's the C++ **RAII** idea: memory lifetime tied to object lifetime.

---

## 8. Structs: allocation with padding

How big is a `Token { TokenType type; std::string value; }`? Not "4 + 32".
The compiler lays fields out in order but inserts **padding** so each field
starts at an address its size divides evenly (alignment — CPUs read aligned
data faster, sometimes *only* aligned data):

```
Token in memory (64-bit build):
byte:   0        4        8                                  40
        ┌────────┬────────┬───────────────────────────────────┐
        │ type   │ PADDING│ value (the string handle)         │
        │ 4 bytes│ 4 bytes│ 32 bytes                          │
        └────────┴────────┴───────────────────────────────────┘
        total: 40 bytes — 4 of them hold nothing at all
```

This is another reason you can't just `write()` a struct to disk and call it
a day: you'd be saving padding garbage and pointer addresses. Real formats —
including mini_db's — write each field *deliberately*, one at a time.

---

## 9. The whole picture on one screen

```
  STACK (per call, automatic)          HEAP (on demand, owned)
 ┌───────────────────────────┐   ┌─────────────────────────────────┐
 │ main(): line, stmt, ...   │   │  Table "users"                  │
 │   handles & small values  │──▶│   ├ columns block               │
 │   (pointers point right)  │   │   └ rows block ─▶ row blocks    │
 └───────────────────────────┘   │        ─▶ string char blocks    │
                                 └─────────────────────────────────┘
        exists while a                 exists until freed
        function runs                  (or program exits)

                    saveTable() flattens the heap tree
                                 │
                                 ▼
  DISK: one straight line of bytes, no addresses, survives exit
  05 00 00 00 u s e r s 02 00 00 00 ...        (data/users.bin)
```

- **Bit** — one 0/1. **Byte** — 8 bits, the addressable unit, shown as hex.
- **Meaning is interpretation**: byte `41` is 65, or 'A', or part of
  something bigger — the reader decides.
- **Allocation** = claiming consecutive bytes: on the **stack** (automatic,
  per-function) or the **heap** (any size, any lifetime, owned by
  string/vector handles here).
- **Containers are handles + heap blocks**, and they *move* their contents
  when they grow.
- **Disk gets a flattened copy** — addresses are meaningless outside the
  running program, so serialization replaces pointers with lengths and
  counts.

Next step if you want to go deeper: `sizeof()` any mini_db struct in a demo
tool and try to predict the number before printing it — padding makes it a
genuinely fun puzzle.
