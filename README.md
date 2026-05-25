# mini_db

A toy SQL database engine built in C++17.

---

## Stack

- **Language:** C++17
- **Build:** CMake
- **No external libraries** — standard library only

---

## Folder Structure

```
mini_db/
├── src/
│   ├── main.cpp          ← REPL entry point
│   ├── lexer/            ← string → tokens
│   ├── parser/           ← tokens → Statement
│   ├── executor/         ← runs the Statement
│   └── storage/          ← in-memory tables + binary file I/O
├── data/                 ← .bin files saved here at runtime
├── CMakeLists.txt
```

---

## Build & Run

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

## Supported Commands

```sql
CREATE TABLE name (col TYPE, ...)
INSERT INTO name VALUES (v1, v2, ...)
SELECT * FROM name [WHERE col = val]
DELETE FROM name WHERE col = val
DROP TABLE name
SHOW TABLES
```

Meta: `.help` `.tables` `.exit`

---
