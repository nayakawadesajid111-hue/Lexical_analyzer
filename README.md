# 🔍 Lexical Analyzer in C

![Language](https://img.shields.io/badge/language-C-blue.svg)
![Compiler](https://img.shields.io/badge/compiler-gcc-orange.svg)
![Platform](https://img.shields.io/badge/platform-Linux-lightgrey.svg)

A lightweight **lexical analyzer (tokenizer) for C source code**, written in pure C with no external libraries. It reads a `.c` file, splits it into tokens, and writes every token with its **line and column position**, followed by a summary of how many tokens of each type were found.

---

## ✨ Features

- **8 token types:** keywords, identifiers, numbers, strings, characters, operators, punctuation and preprocessor lines
- **Exact position tracking:** every token is reported as `line:column`
- **Longest-match operators:** `<<=` is read as one operator, not `<` `<` `=`
- **Whole-word keyword matching:** `int` is a keyword, `integer` is an identifier
- **Rich number support:** decimal, hex (`0x1F`), floats (`3.14f`), exponents (`1e-9`), leading-dot (`.5`) and suffixes (`10UL`)
- **String and char literals** with escape sequence handling (`"say \"hi\""`)
- **Comments skipped:** both `// line` and `/* block */`
- **Preprocessor directives** captured as a single token, including backslash-continued `#define` lines
- **Error reporting:** unterminated comments, unterminated strings and unknown characters are flagged with their position
- **Summary report:** token count per type at the end of the output
- **Script friendly:** returns a non-zero exit code when lexical errors are found

---

## 📁 Project Structure

```
.
├── lexi_main.c    # Entry point: argument handling, file name checks, --help
├── lexer.c        # Core lexer: tokenizing logic and report writer
├── lexi_main.h    # Shared header (run_lexer prototype, FILENAME_SIZE)
└── README.md
```

---

## 🚀 Getting Started

### Build

```bash
gcc -Wall -Wextra -o lexer lexi_main.c lexer.c
```

### Run

```bash
./lexer input.c [output.txt]
```

| Argument     | Description                                      |
|--------------|--------------------------------------------------|
| `input.c`    | The C source file to tokenize (required)         |
| `output.txt` | Where to write the result (default: `Output.txt`) |
| `--help`     | Show usage instructions                          |

---

## 🧪 Example

**Input (`input.c`)**

```c
#include <stdio.h>
int main() {
    int x = 0x1F; // hex value
    return x >= 5;
}
```

**Output (`Output.txt`)**

```
   1:1   PREPROC    #include <stdio.h>
   2:1   KEYWORD    int
   2:5   IDENTIFIER main
   2:9   PUNCT      (
   2:10  PUNCT      )
   2:12  PUNCT      {
   3:5   KEYWORD    int
   3:9   IDENTIFIER x
   3:11  OPERATOR   =
   3:13  NUMBER     0x1F
   3:17  PUNCT      ;
   ...

--- summary ---
KEYWORD    3
IDENTIFIER 2
NUMBER     2
STRING     0
CHAR       0
OPERATOR   2
PUNCT      ...
PREPROC    1
ERROR      0
```

> The comment on line 3 is skipped, as it produces no token.

---

## ⚙️ How It Works

1. **Read:** the whole source file is loaded into a buffer.
2. **Scan:** a `Lexer` struct tracks the current position, line and column. Helper functions `peek()` (look ahead without consuming) and `advance()` (consume one character and update line/column) drive the scan.
3. **Classify:** at each position the lexer checks, in order:
   whitespace → comments → preprocessor line → identifier/keyword → number → string/char → operator → punctuation → unknown (error).
4. **Match operators longest-first:** 3-character operators, then 2-character, then single-character.
5. **Report:** each token is written as `line:col  TYPE  text`, and counts are printed at the end.

### Design notes

- A `#` starts a directive only if it is the **first non-blank character on its line**, so a `#` used elsewhere (like the `##` paste operator) is not mistaken for one.
- A `+` or `-` is part of a number only **right after an exponent marker** (`e`/`E`, or `p`/`P` for hex floats), so `1e-9` is one token but `x-9` is not.
- Strings and char literals cannot span lines; an unclosed one is reported as an error instead of swallowing the rest of the file.

---

## ⚠️ Known Limitations

- Malformed numbers such as `12abc` are accepted as a single `NUMBER` token (no validation yet)
- Adjacent string literals (`"a" "b"`) are not merged
- Trigraphs and universal character names are not supported

---

## 🔮 Future Improvements

- Validate numeric literals and report malformed ones
- Move to a table-driven / finite state machine design
- Add JSON output for use by other tools
- Add a test suite with sample inputs and expected outputs

---

## 👤 Author

**Sajid Babaso Nayakawade**
Electrical Engineering graduate | Embedded Systems & C Programming



---

⭐ If you found this project useful, consider giving it a star!
