# Storage concepts: bytes, binary, serialization & the OS

`STORAGE.md` explains *what* the storage layer does. This file explains the
*ideas underneath it* — what "binary" really means, why memory and disk are
different worlds, what the operating system hands us, which C++ libraries we
lean on, and the small techniques that make it all work. Everything is tied back
to the real code in `src/storage/storage.cpp`.

No prior systems knowledge assumed. Read top to bottom.

---

## 1. The core problem in one picture

When `mini_db` is running, your tables live in **RAM** (memory). RAM is fast,
but it is **wiped the instant the program stops**. Close the program → your data
is gone.

```
   program running            program closed
   ┌───────────────┐          ┌───────────────┐
   │  RAM           │          │  RAM           │
   │   users ✓      │  quit →  │   (empty)      │   ← everything vanished
   │   posts ✓      │          │                │
   └───────────────┘          └───────────────┘
```

A **disk** (your SSD/hard drive) is the opposite: slower, but it **keeps things
forever**, even with the power off. So the whole job of storage is to copy your
tables from fast-but-forgetful RAM onto slow-but-permanent disk, and back again.

| | RAM (memory) | Disk (files) |
|--|--------------|--------------|
| Speed | very fast | much slower |
| Survives program exit? | **no** | **yes** |
| Holds | C++ objects (structs, vectors) | a flat stream of bytes |
| In our code | `m_tables` | `data/*.bin` |

That last row is the catch: RAM holds rich *objects*, but a file can only hold a
flat line of **bytes**. Bridging that gap is what this whole layer is about.

---

## 2. What is "binary"? Bits and bytes, simply

Everything in a computer is numbers, and every number is made of **bits**.

- A **bit** is a single 0 or 1. That's the smallest unit — one on/off switch.
- A **byte** is **8 bits** grouped together. With 8 on/off switches you can make
  256 different patterns (0 to 255).

```
 one byte = 8 bits
 ┌─┬─┬─┬─┬─┬─┬─┬─┐
 │0│1│1│0│0│0│0│1│   →  the number 97  →  the letter 'a'
 └─┴─┴─┴─┴─┴─┴─┴─┘
```

That's the key trick: **a byte is just a number from 0–255, and we agree on what
each number *means*.** The letter `'a'` is the number 97. The letter `'A'` is 65.
This agreement is called an **encoding** (ours is ASCII/UTF-8). So text is just
numbers too.

- **"Binary"** = working with the raw bytes/numbers directly.
- **"Text"** = bytes that happen to be a human-readable encoding of characters.

A file on disk is **always just a sequence of bytes**. A `.txt` file and our
`.bin` file are the same kind of thing — a row of bytes. The only difference is
whether those bytes are meant to be *read by a human* (text) or *decoded by a
program* (binary). When you ran `xxd data/users.bin`, you saw those raw bytes:
`05 00 00 00 75 73 65 72 73` — four bytes for the number 5, then the bytes for
`u s e r s`.

---

## 3. The two worlds: objects in RAM vs bytes on disk

In RAM, a `Table` is a **structured object** — a name, a vector of columns, a
vector of rows, all linked by pointers the C++ runtime manages for you:

```
 RAM (structured, lives at scattered addresses):
   Table ──► name: "users"
         ──► columns ──► [ {id,INT}, {name,TEXT} ]
         ──► rows    ──► [ ["1","Ada"], ["2","Linus"] ]
```

A file can't hold that. It has no vectors, no pointers, no fields — just one flat
line of bytes, start to finish:

```
 Disk (flat, one byte after another):
   05 00 00 00 75 73 65 72 73 02 00 00 00 02 00 00 00 69 64 ...
   └──── one continuous ribbon of bytes ────────────────────►
```

So we need a way to **flatten** the structured object into that ribbon, and a way
to **rebuild** the object from the ribbon. Those two operations have names — and
that's the next section.

---

## 4. Serialization & deserialization (the two words)

- **Serialization** = turning an in-memory object into a flat sequence of bytes
  you can store or send. ("Serial" = one-after-another, in a line.)
- **Deserialization** = the reverse — rebuilding the object from those bytes.

```
   Table  ──[ serialize ]──►   bytes   ──[ deserialize ]──►  Table
  (object)    saveTable()    (.bin file)   loadTable()      (object)
```

In our code:

| Direction | Concept | Function |
|-----------|---------|----------|
| object → bytes | serialize | `Storage::saveTable` |
| bytes → object | deserialize | `Storage::loadTable` |

The single hardest question in all of serialization is:

> When reading the bytes back, **where does one piece end and the next begin?**

The file is just `05000000757365727302...` with no spaces, no commas. How does
the reader know `users` is 5 characters and not 4 or 6? Section 7 is the answer.

---

## 5. What the operating system offers

We never touch the disk hardware directly — that would be insane (different
drives, different formats). Instead the **operating system (OS)** — macOS,
Linux, Windows — gives every program the same simple abstraction:

> **A file is a named, ordered stream of bytes you can open, read from, write to,
> and close.**

That's it. The OS hides all the hardware detail and offers a tiny set of
operations (these are **system calls** — requests your program makes to the OS):

| You want to… | The OS gives you (conceptually) |
|--------------|---------------------------------|
| start using a file | `open` |
| pull bytes out of it | `read` |
| push bytes into it | `write` |
| jump to a position | `seek` |
| finish with it | `close` |
| delete / list / check files | filesystem operations |

Two more things the OS provides that we rely on:

- **A filesystem** — the tree of folders and filenames (`data/users.bin`). The OS
  maps that name to actual bytes somewhere on the drive. We just use the name.
- **A cursor (file position).** An open file remembers *where you are* in the
  byte stream. Every `read` or `write` advances it automatically — so reading
  "the next 4 bytes" then "the next string" just works, no manual bookkeeping.
  (It's the same cursor idea as the lexer's `m_pos` and the parser's token
  position, but the OS keeps this one for you.)

We don't call `open`/`read`/`write` by hand, though — C++ wraps them in nicer
objects. That's the next section.

---

## 6. The libraries we use

Three standard C++ libraries do all the heavy lifting. We add nothing external —
this is all built into C++17.

| `#include` | What it gives us | Where in our code |
|-----------|------------------|-------------------|
| `<fstream>` | **file streams** — read/write files as objects | `saveTable`, `loadTable` |
| `<filesystem>` | walk directories, delete/check files (C++17) | `loadAll`, `dropTable` |
| `<cstdint>` | fixed-size integer types like `uint32_t` | the length/count fields |

### `<fstream>` — files as "streams"

A **stream** is C++'s model of "a flow of bytes you read or write one chunk at a
time." Three types matter:

- `std::ofstream` — **o**utput file stream → a file you **write** to (`saveTable`).
- `std::ifstream` — **i**nput file stream → a file you **read** from (`loadTable`).
- The generic `std::ostream` / `std::istream` — what our helpers take, so they
  work with any stream.

The two stream methods we use are the thin wrappers over the OS's `write`/`read`:

```cpp
os.write(pointer, numBytes);   // push numBytes raw bytes into the file
is.read (pointer, numBytes);   // pull numBytes raw bytes out of the file
```

We open files in **binary mode** (`std::ios::binary`) — section 7 explains why
that flag matters.

### `<filesystem>` — working with files *as files*

`<fstream>` reads/writes *inside* a file. `<filesystem>` works *on* files
themselves — listing a folder, deleting, checking existence:

```cpp
std::filesystem::exists(dataDir)                  // is the folder there?
std::filesystem::directory_iterator(dataDir)      // visit each file in it
entry.path().extension() == ".bin"                // is this a .bin file?
std::filesystem::remove(path)                      // delete a file
```

This is how `loadAll` finds every `.bin` at startup and how `dropTable` deletes a
table's file.

### `<cstdint>` — integers of a guaranteed size

A plain `int` can be a different number of bytes on different compilers. On disk
that's dangerous — a file written by one build couldn't be read by another.
`<cstdint>` gives **fixed-size** types:

- `uint32_t` = an **u**nsigned **int**eger that is **always exactly 32 bits
  (4 bytes)**, everywhere.

We use `uint32_t` for every length and count, so each one occupies a predictable
4 bytes in the file. No surprises.

---

## 7. The techniques we use

Five small, classic techniques turn "flat bytes" into a reliable format.

### Technique 1 — Length-prefixing (the big one)

**Problem:** reading text back, where does it end? **Solution:** write the
*length first*, then the bytes. The reader reads the length, then knows exactly
how many bytes to grab.

```
 writing "Ada":   [ 3 ][ A ][ d ][ a ]
                    │     └── 3 bytes ──┘
                    └── "the next 3 bytes are the string"

 reading:  1) read length → 3
           2) read exactly 3 bytes → "Ada"
           3) we know precisely where it ended. No guessing.
```

This is `writeString` / `readString`. It's bullet-proof because the string can
contain *any* byte — even bytes that look like quotes or commas — and the length
still tells us the exact boundary. (A comma-separated format breaks the moment a
value itself contains a comma; length-prefixing never does.)

### Technique 2 — Fixed-width integers

A length or count is itself written as a **fixed 4 bytes** (`writeUint32`). Both
sides agree "a number is always 4 bytes," so the reader always knows to read
exactly 4 to get one. This is the foundation length-prefixing is built on.

### Technique 3 — Count-prefixed lists

The same idea as length-prefixing, but for *lists* instead of text: before a list
of things, write **how many** there are. Then loop that many times.

```
 [ 2 ]  ← two columns follow
   col 0 ...
   col 1 ...
```

That's why `saveTable` writes the column count before the columns and the row
count before the rows, and `loadTable` reads a count then loops. Counts before
lists, lengths before text — the file becomes **self-describing**: it carries the
instructions for reading itself.

### Technique 4 — Binary mode (no text translation)

Files can be opened in *text* or *binary* mode. **Text mode meddles with the
bytes** — most famously, on Windows it turns a newline byte (`\n`, value 10) into
two bytes (`\r\n`). That's helpful for text files and *catastrophic* for our
length numbers (a length that happens to be 10 would get corrupted into 13,10).

So we open with `std::ios::binary`, meaning **"write/read the bytes exactly as
given, change nothing."** Essential for any binary format.

### Technique 5 — RAII (files close themselves)

In C++, an `ofstream`/`ifstream` **opens the file when created and closes it
automatically when the variable goes out of scope** (at the end of the function).
This pattern is called **RAII** — *Resource Acquisition Is Initialization*. We
never call `close()` by hand and never leak an open file, even if an error
happens. The variable's lifetime *is* the file's open period.

```cpp
void Storage::saveTable(...) {
    std::ofstream out(path, std::ios::binary);  // opened here
    ...write...
}                                               // closed here, automatically
```

### Bonus — Endianness (a caveat, kept simple)

When a 4-byte number is written, which byte comes first — the big end or the
little end? That ordering is called **endianness**. Our `xxd` showed the number 5
as `05 00 00 00` (smallest byte first) — that's **little-endian**, what most
machines use.

We write the raw bytes of the integer directly, so a file is only guaranteed
readable on machines with the *same* endianness. For mini_db that's totally fine
— you save and load on your own computer. A "real" portable format would convert
numbers to a fixed byte order on the way out; we skip that to keep the code
readable. Worth *knowing*, not worth doing here.

---

## 8. Why a binary format at all? (vs. just text)

We could have saved tables as a `.csv` or `.txt`. Why bytes?

| | Text format (CSV/JSON) | Binary format (ours) |
|--|------------------------|----------------------|
| Human-readable | yes | no (need `xxd`) |
| Size | larger | compact |
| Speed to parse | slower (parse text) | faster (read raw) |
| Ambiguity | commas/quotes inside values cause bugs | length-prefix has none |
| How real DBs store data | rarely | **almost always binary** |

We chose binary because it's what real databases do, and because length-prefixing
makes it *unambiguous and simple to read back* — no escaping, no quoting rules.
The cost (not human-readable) is exactly why a tool like `xxd` exists.

---

## 9. Putting every concept on one line of the file

Here's `data/users.bin` again, each part labeled with the concept behind it:

```
 05 00 00 00   75 73 65 72 73     2 75 73 65 72 73
 └─uint32, 4─┘ └─the 5 bytes──┘
   fixed-width   length-prefixed string "users"
   (Tech 2)      (Tech 1)

 02 00 00 00   ...                  ...
 └─ count ──┘
   count-prefixed list of columns (Tech 3)
```

- **Bytes/binary** (§2): it's all just numbers on disk.
- **Serialization** (§4): `saveTable` produced this; `loadTable` reverses it.
- **OS + libraries** (§5–6): `<fstream>` in binary mode wrote it via the OS's
  `write`; `<filesystem>` found it at startup.
- **Techniques** (§7): fixed-width ints, length-prefixed strings, count-prefixed
  lists, binary mode, RAII — every one is visible in those bytes.

---

## 10. Mini-glossary

| Term | Plain meaning |
|------|---------------|
| **bit** | a single 0 or 1 |
| **byte** | 8 bits; a number 0–255 |
| **binary** | working with raw bytes/numbers directly |
| **encoding** | the agreement on which number means which character (ASCII/UTF-8) |
| **RAM / memory** | fast storage that is wiped when the program exits |
| **disk** | slow storage that survives power-off |
| **persistence** | keeping data alive across program runs (what storage gives us) |
| **stream** | a flow of bytes you read or write one chunk at a time |
| **serialize** | flatten an object into bytes |
| **deserialize** | rebuild the object from bytes |
| **system call** | a request your program makes to the OS (open/read/write…) |
| **filesystem** | the OS's tree of folders and filenames |
| **length-prefix** | write a string's length before its bytes |
| **fixed-width int** | an integer that's always the same number of bytes (`uint32_t`) |
| **binary mode** | open a file so bytes are read/written verbatim |
| **RAII** | a resource (file) is freed automatically when its variable dies |
| **endianness** | the order bytes of a multi-byte number are stored in |

---

## 11. One-paragraph summary

> RAM is fast but forgetful; disk is slow but permanent. A file is just a flat
> ribbon of **bytes** the **OS** lets us `open`/`read`/`write`/`close`. To save a
> structured `Table` we **serialize** it — flatten it to bytes — and to load it we
> **deserialize** the bytes back. C++'s `<fstream>` (file streams), `<filesystem>`
> (directory operations), and `<cstdint>` (`uint32_t`) give us everything we need.
> The format stays unambiguous through a handful of small techniques —
> **fixed-width integers, length-prefixed strings, count-prefixed lists, binary
> mode, and RAII** — which together make the `.bin` file self-describing: it
> carries the instructions for reading itself.
