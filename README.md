# md-compiler

A Markdown-to-HTML compiler built from scratch in C++17 — hand-written lexer, recursive descent parser, AST, and HTML5 code generator. No external markdown libraries used.

```
$ ./md_compiler examples/demo.md -o demo.html
Compiled examples/demo.md -> demo.html
```

---

## Architecture

```
Markdown source
      │
      ▼
   Lexer            classifies each line: heading, fence, list item, table row, etc.
      │
      ▼
 Block Parser        recursive descent — builds the block-level AST
      │
      ▼
Inline Parser        parses spans within block text: bold, italic, links, code
      │
      ▼
Code Generator        walks the AST and emits HTML5
      │
      ▼
   HTML output
```

---

## Features

**Block-level**
- Headings (`#` through `######`, plus Setext-style `===` / `---` underlines)
- Fenced code blocks with language tags (` ```python `, rendered with Prism.js syntax highlighting)
- Blockquotes (including nested blockquotes, recursively parsed)
- Ordered and unordered lists
- Task lists (`- [x]` / `- [ ]`) rendered as disabled checkboxes
- GFM tables with header row detection
- Thematic breaks (`---`, `***`, `___`)
- YAML front matter (`title`, `author`, `toc`)
- Footnote definitions and references
- Raw HTML passthrough blocks

**Inline**
- **Bold**, *italic*, ~~strikethrough~~
- `Inline code spans`
- `[Links](url "optional title")` and `![Images](url)`
- Autolinks (`<https://example.com>`)
- Footnote references (`[^1]`)
- Backslash escapes
- Nested emphasis (bold containing italic, etc.)

**Output**
- Valid HTML5 with proper escaping (no XSS from raw `<script>` tags in source text)
- Heading anchor IDs (slugified) for deep linking
- Optional auto-generated table of contents (`toc: true` in front matter)
- Prism.js integration for code syntax highlighting

---

## Why hand-written, not a parser generator?

Markdown's grammar is line-oriented and highly context-sensitive (a `-` means a list item, a thematic break, or plain text depending on surrounding lines) — this doesn't map cleanly onto a single-pass CFG that tools like ANTLR or Bison handle well. A hand-written recursive descent parser with a pre-classification lexer pass gives precise control over these ambiguities, which is also how production parsers like CommonMark's reference implementation work.

---

## Setup

```bash
git clone https://github.com/YOUR_USERNAME/md-compiler
cd md-compiler
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
make -j$(nproc)
```

## Usage

```bash
./md_compiler input.md                  # prints HTML to stdout
./md_compiler input.md -o output.html    # writes to file
```

## Run tests

```bash
cd build
./run_tests
```

40+ unit tests across the lexer, block parser, inline parser, code generator, and a fuzz test suite that feeds malformed/edge-case input (unclosed fences, empty headings, deeply nested brackets, null bytes) to confirm the compiler never crashes.

---

## File structure

```
md-compiler/
├── include/
│   ├── ast.h              # AST node definitions (BlockNode, InlineNode, Document)
│   ├── lexer.h
│   ├── block_parser.h
│   ├── inline_parser.h
│   └── codegen.h
├── src/
│   ├── lexer.cpp          # line classifier
│   ├── block_parser.cpp   # recursive descent block parser
│   ├── inline_parser.cpp  # inline span parser
│   ├── codegen.cpp        # AST -> HTML5
│   └── main.cpp           # CLI entry point
├── tests/
│   └── test_main.cpp      # 40+ unit tests, no external test framework
├── examples/
│   └── demo.md             # showcases every supported feature
└── CMakeLists.txt
```
