# The Lexer (and how it connects to the Parser)

This file explains, in plain language, what the **lexer** is, what goes *in*,
what comes *out*, how it works line by line, and how it hands its output to the
parser — the **integration** that turns raw SQL text into a runnable command.

---

## 1. What is a lexer?

A database can't act on the text you type. When you write:

```sql
SELECT * FROM users WHERE id = 1
```

…to the computer that's just one long string of characters:
`'S','E','L','E','C','T',' ','*',' ',...`. Before anything can understand it,
the text has to be chopped into meaningful pieces. That first step is the
**lexer** (also called a *scanner* or *tokenizer*).

```
  "SELECT * FROM users WHERE id = 1"   ← raw text you type
            │
            ▼
   ┌─────────────┐
   │   LEXER     │   ← THIS IS MY PART
   └─────────────┘   walks the text char by char and groups it into "tokens"
            │   [SELECT] [*] [FROM] [users] [WHERE] [id] [=] [1] [END_OF_INPUT]
            ▼
   ┌─────────────┐
   │   PARSER    │   reads the tokens and figures out the *meaning*
   └─────────────┘
            │   Statement{ kind = SELECT, table = "users", where = id = 1 }
            ▼
   ┌─────────────┐
   │  EXECUTOR   │   actually does the work (fetches the rows)
   └─────────────┘
```

**The lexer is the first step.** Its only job is:

> Read the raw characters left to right and group them into a flat list of
> **tokens** — small labeled pieces like "this is the keyword SELECT", "this is
> the number 1", "this is the name `users`".

Think of it like splitting a sentence into words. The lexer doesn't care about
grammar (that's the parser's job) — it just decides where one word ends and the
next begins, and what *kind* of word each one is.

---

## 2. Input and output

### Input: one string of raw SQL

```cpp
Lexer lexer("SELECT * FROM users");
```

### Output: a list of `Token`s

A token is a tiny labeled piece of the query. In code (`src/lexer/lexer.h`):

```cpp
struct Token {
    TokenType   type;    // a label, e.g. SELECT, IDENT, INT_LITERAL
    std::string value;   // the actual text, e.g. "users", "1"
};
```

`tokenize()` returns a `std::vector<Token>`, always ending with a special
`END_OF_INPUT` token so the parser knows where the stream stops:

```cpp
std::vector<Token> tokens = lexer.tokenize();
```

So the string `SELECT * FROM users` comes out as:

| type           | value    |
|----------------|----------|
| `SELECT`       | "SELECT" |
| `STAR`         | "*"      |
| `FROM`         | "FROM"   |
| `IDENT`        | "users"  |
| `END_OF_INPUT` | ""       |

**Text in → a list of tokens out.** That is the whole job of the lexer.

---

## 3. The tokens it produces

Every token has a `TokenType` (the label). They fall into a few groups
(`src/lexer/lexer.h`):

| Group           | Token types                                                        | Example text          |
|-----------------|--------------------------------------------------------------------|-----------------------|
| **Keywords**    | `CREATE` `DROP` `INSERT` `INTO` `VALUES` `SELECT` `FROM` `WHERE` `DELETE` `SHOW` `TABLES` `TABLE` | `SELECT`, `FROM`      |
| **Types**       | `TYPE_INT` `TYPE_TEXT`                                              | `INT`, `TEXT`         |
| **Operators**   | `EQ` `NEQ` `LT` `GT`                                                | `=`, `!=`, `<`, `>`   |
| **Punctuation** | `LPAREN` `RPAREN` `COMMA` `STAR`                                    | `(`, `)`, `,`, `*`    |
| **Literals/names** | `IDENT` `INT_LITERAL` `TEXT_LITERAL`                            | `users`, `1`, `'Ada'` |
| **End marker**  | `END_OF_INPUT`                                                      | (none)                |

Two important rules the lexer follows:

- **Keywords are case-insensitive.** `SELECT`, `select`, and `SeLeCt` all become
  the `SELECT` token. (The lexer matches on an upper-cased copy of the word.)
- **Names keep their original case.** A table called `Users` stays `Users` in the
  `IDENT` token — only keywords are normalised.

---

## 4. Worked examples (text → tokens)

The **left** side is what you type; the **right** side is the token list the
lexer produces. (`KEYWORD(value)` notation: the label, then the text it holds.)

### Example A — `CREATE TABLE users (id INT, name TEXT)`

```
CREATE(CREATE) TABLE(TABLE) IDENT(users) LPAREN(()
IDENT(id) TYPE_INT(INT) COMMA(,)
IDENT(name) TYPE_TEXT(TEXT) RPAREN())
END_OF_INPUT
```

### Example B — `INSERT INTO users VALUES (1, 'Ada')`

```
INSERT(INSERT) INTO(INTO) IDENT(users) VALUES(VALUES) LPAREN(()
INT_LITERAL(1) COMMA(,) TEXT_LITERAL(Ada) RPAREN())
END_OF_INPUT
```

> Note the quotes around `'Ada'` are **stripped**: the `TEXT_LITERAL` token holds
> just `Ada`. The quotes were only there to tell the lexer where the text starts
> and ends.

### Example C — `select * from users where name != 'Linus'` (lower-case)

```
SELECT(SELECT) STAR(*) FROM(FROM) IDENT(users)
WHERE(WHERE) IDENT(name) NEQ(!=) TEXT_LITERAL(Linus)
END_OF_INPUT
```

> Even though you typed lower-case keywords, they come out as the proper keyword
> tokens — but the name `users` keeps its case.

### Example D — a bad character `SELECT * FROM users WHERE id @ 1`

The lexer doesn't recognise `@`, so it **throws an error** instead of guessing:

```
ERROR: unexpected character '@'
```

This is the lexer's share of error handling: if it can't even break the text into
valid tokens, the query is rejected before it ever reaches the parser.

---

## 5. How the lexer works (the idea)

The lexer keeps a **cursor** — a position (`m_pos`) pointing at the current
character. It reads left to right using three tiny helpers:

| Helper       | What it does                                                     |
|--------------|------------------------------------------------------------------|
| `peek()`     | look at the current character (don't move) — returns `'\0'` at end |
| `advance()`  | take the current character **and** move the cursor forward one   |
| `isAtEnd()`  | yes/no: has the cursor reached the end of the input?             |

The main `tokenize()` loop repeats until the input runs out:

1. **`skipWhitespace()`** — spaces, tabs and newlines mean nothing in SQL, so skip
   over any run of them.
2. **Look at the current character** and decide what kind of token starts here:
   - a **letter or `_`** → `readIdentifierOrKeyword()`
   - a **digit** → `readIntLiteral()`
   - a **single quote `'`** → `readTextLiteral()`
   - otherwise → it's an **operator or punctuation** (`( ) , * = < > !=`), emitted
     directly. An unknown character throws an error.
3. When the loop ends, append the `END_OF_INPUT` token.

The three "reader" helpers each grab a whole multi-character token:

| Reader                       | Reads…                                | Produces            |
|------------------------------|----------------------------------------|---------------------|
| `readIdentifierOrKeyword()`  | a run of letters/digits/`_`            | a keyword token if the word is reserved, else `IDENT` |
| `readIntLiteral()`           | a run of digits                        | `INT_LITERAL`       |
| `readTextLiteral()`          | everything between `'` … `'`           | `TEXT_LITERAL` (quotes dropped) |

`readTextLiteral()` also guards against a missing closing quote and throws
`unterminated text literal` if the string never closes.

This style — scan once, left to right, one character of look-ahead — is the
standard way to write a lexer by hand.

---

## 6. Integration: handing tokens to the parser

The lexer and parser meet through one shared type: **`Token`**, declared in
`src/lexer/lexer.h`. The parser `#include`s that header, so it speaks the exact
same token vocabulary the lexer produces — no glue code, no conversion. The
contract is simply:

> **Lexer** produces `std::vector<Token>` → **Parser** consumes `std::vector<Token>`.

In real use (and in `src/main.cpp`) the two stages chain together like this:

```cpp
Lexer  lexer(line);                 // 1. text   -> tokens
auto   tokens = lexer.tokenize();
Parser parser(tokens);              // 2. tokens -> Statement
auto   stmt   = parser.parse();
// stmt is now ready for the executor
```

Putting it end to end, `SELECT * FROM users WHERE id = 1` flows like this:

```
"SELECT * FROM users WHERE id = 1"
        │  Lexer.tokenize()
        ▼
[SELECT][STAR][FROM][IDENT users][WHERE][IDENT id][EQ][INT_LITERAL 1][END_OF_INPUT]
        │  Parser.parse()
        ▼
Statement{ kind = SELECT, tableName = "users",
           hasWhere = true, where = { id, "=", "1" } }
```

Errors can come from **either** stage, and both are reported the same way (a
thrown `std::runtime_error` with a clear message):

- **Lexer error** — the text can't be split into valid tokens
  (e.g. `id @ 1` → `unexpected character '@'`).
- **Parser error** — the tokens are valid but the *grammar* is wrong
  (e.g. `CREATE TABLE users (id INT` → `expected ')' after column list`).

---

## 6b. A concrete sample (lexer output → parser input)

Here is one full query shown at every boundary, so you can see the **exact**
thing the lexer returns and the **exact** thing the parser receives — they are
the same object.

**Step 0 — the input string (what you type):**

```sql
INSERT INTO users VALUES (1, 'Ada')
```

**Step 1 — `lexer.tokenize()` returns this `std::vector<Token>`:**

```cpp
// each row is a Token{ type, value }
{
    { TokenType::INSERT,       "INSERT" },
    { TokenType::INTO,         "INTO"   },
    { TokenType::IDENT,        "users"  },
    { TokenType::VALUES,       "VALUES" },
    { TokenType::LPAREN,       "("      },
    { TokenType::INT_LITERAL,  "1"      },
    { TokenType::COMMA,        ","      },
    { TokenType::TEXT_LITERAL, "Ada"    },   // note: quotes stripped
    { TokenType::RPAREN,       ")"      },
    { TokenType::END_OF_INPUT, ""       },   // always last
}
```

**Step 2 — that exact vector is handed to the parser:**

```cpp
Lexer  lexer("INSERT INTO users VALUES (1, 'Ada')");
std::vector<Token> tokens = lexer.tokenize();   // the vector above

Parser parser(tokens);          // <-- the lexer's output IS the parser's input
Statement stmt = parser.parse();
```

The parser does **not** re-read the original string. Its only input is this
vector of tokens. It walks them left to right and never sees raw text again.

**Step 3 — `parser.parse()` returns this `Statement`:**

```cpp
Statement{
    kind      = StatementKind::INSERT,
    tableName = "users",
    values    = { "1", "Ada" },
    hasWhere  = false,
}
```

That `Statement` is what the executor will eventually run. In short:

```
"INSERT INTO users VALUES (1, 'Ada')"   (string)
        │  lexer.tokenize()
        ▼
vector<Token>{ INSERT, INTO, IDENT, VALUES, (, 1, ',', Ada, ), END }
        │  Parser(tokens).parse()
        ▼
Statement{ kind=INSERT, table="users", values=["1","Ada"] }   (struct)
```

This is exactly what `tools/lexer_demo.cpp` prints for you, line by line.

---

## 7. How to run the demo

`tools/lexer_demo.cpp` runs the **integrated** front-end: it feeds real SQL
*strings* through the Lexer and then the Parser, printing both the token stream
and the resulting `Statement` for each query.

```bash
cd build
cmake ..
make lexer_demo
./lexer_demo
```

Expected output (shortened):

```
=== SELECT * FROM users WHERE id = 1 ===
  tokens    : SELECT(SELECT) STAR(*) FROM(FROM) IDENT(users) WHERE(WHERE) IDENT(id) EQ(=) INT_LITERAL(1) END_OF_INPUT
  kind      : SELECT
  table     : users
  where     : id = 1

=== SELECT * FROM users WHERE id @ 1 ===
  ERROR: unexpected character '@'
```

The first case shows both stages working together; the second shows the lexer
catching a bad character before the parser ever runs.

> Compare with `./parser_demo`, which tests the parser **alone** by building
> token lists by hand. `lexer_demo` is the real pipeline: text in, `Statement`
> out.

---

## 8. Where the code lives

| File                      | What's in it                                                  |
|---------------------------|---------------------------------------------------------------|
| `src/lexer/lexer.h`       | the `Token` / `TokenType` definitions and function declarations |
| `src/lexer/lexer.cpp`     | the actual lexer code (my work)                               |
| `tools/lexer_demo.cpp`    | the demo that runs text → Lexer → Parser end to end           |
| `src/parser/parser.h`     | the parser's `Statement` type and its declarations (the next stage) |

---

## 9. One-sentence summary (for the demo)

> "The lexer is the first stage: it walks the raw SQL text one character at a
> time and groups it into a flat list of labeled tokens — text in, tokens out —
> which it then hands straight to the parser through the shared `Token` type."
