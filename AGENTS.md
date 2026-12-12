# AGENTS.md

Guidance for AI coding agents working on **sicp-yo** — a Yo edition of
*Structure and Interpretation of Computer Programs*.

The project is written in [Yo](https://github.com/shd101wyy/Yo), which compiles
to C11. Read the language pack first:

```bash
yo context       # the language pack + API index — read this first
```

## What this project is

Three things, in one tree:

| Path | What it is |
| ---- | ---------- |
| `src/chapter-NN/` | The book's programs as library modules, with tests in `tests/chapter-NN/`. |
| `book/docs/{en-US,zh-CN}/` | The book's prose, chapter by chapter, in both languages. |
| `book/examples/chapter-NN/` | The runnable programs the prose quotes, each with its expected output. |

The prose never retypes code. A chapter pulls a fragment out of an example with
VitePress's snippet syntax:

```text
<<< ../../examples/chapter-01/02-processes.yo#factorial
```

The path is relative to the site's `srcDir` (`book/docs`), not to the chapter
file, and `#factorial` names a `// #region factorial` marker in the `.yo` file.
Renaming a region or moving a file breaks the build; that is deliberate.

## The rules that matter here

### 1. Every example is compiled, run, and compared

- A program the text shows output for carries `// expect:` lines:

  ```yo
  // expect: 720
  main :: (fn() -> unit)({ … });
  ```

  Each `// expect:` line is one exact stdout line (`// expect: -` is a blank
  line). The block continues until the first non-`expect` line.
- `python3 scripts/check-book-examples.py` runs `yo check`, compiles, runs, and
  compares. It also checks region includes and every complete ` ```yo ` block
  in the prose. CI runs it on Linux and macOS (`.github/workflows/examples.yml`).
- Never paste an output you have not seen from a run. If `check` and the binary
  disagree, the binary is right.

### 2. Every chapter is bilingual, and the two stay in sync

- `book/docs/en-US/chapter-NN.md` and `book/docs/zh-CN/chapter-NN.md` carry the
  same H2 headings, the same number of ` ```yo ` blocks, and the same `<<<`
  includes. Chinese is not a summary: it is the same chapter.
- A ` ```yo ` block in the prose must be a **complete program** unless it is a
  fragment, in which case fence it ` ```yo ignore `. The checker enforces this
  for the un-ignored blocks.
- Text inside ` ```text ` output blocks is not compiled; it must match what the
  program prints, which rule 1 checks at the program.

### 3. Check before every longer command

```bash
yo check ./src                     # after every edit
yo test ./tests/chapter-01/elements.test.yo --parallel 1   # one file per run
yo build test                      # the whole suite (fast: 93 tests)
yo fmt book/examples src           # format; --check verifies
python3 scripts/check-book-examples.py
```

`yo test` takes one path per run, so loop over files in a shell if you need
several. Save verbose output: `yo test <file> --bail -v --parallel 1 &> out.txt`
— without `-v` a failing test loses its own printed lines.

`yo fmt` is not cosmetic here: the examples are quoted in a book, and CI checks
them.

### 4. Yo facts learned by trial and error go into the chapter's notes table

Each chapter ends with a "Yo notes for this chapter" table mapping SICP/SICP JS
constructs to their Yo spelling. When you discover a spelling that the
language pack does not state (a borrow that is needed, a type that will not
unify, a form that does not compile), add the row **and** the reason. That
table is the book's contract with the reader.

Do not write a claim about Yo into a chapter without running it. If the
compiler is wrong, file the bug on the Yo repo (`shd101wyy/Yo`) with a
reproducer, and note the workaround in the chapter.

## Known Yo limits this book works around

These are real, filed, and each one changes how an example is written. Check the
Yo tree before assuming a limit still holds.

| Limit | Where it bites | What the book does |
| ---- | ---- | ---- |
| No tail-call elimination | §1.2's iterative processes, §5 | writes `while` loops for constant-stack processes; `recur` only for bounded depth |
| A recursive function returning `Impl(Fn(...))` emits invalid C ([Yo #2425](https://github.com/shd101wyy/Yo/pull/2425)) | exercise 1.43's `repeated` | `repeated_apply` loops instead; the recursive spelling is shown and the defect named |
| `Impl` is static dispatch: two closure literals in two `cond` arms are E0601 | any "return one of two procedures" | `Rc(Dyn(Fn(...)))` when the choice is dynamic |
| `Impl(Fn(...))` is move-only | higher-order procedures | take `&Impl(Fn(...))`, lend with `&` at the call site |
| A block-level `fn` does not capture | §1.1.7's internal definitions | module-level helpers taking parameters, or closures bound with `:=` |
| Mutually recursive type definitions are rejected ("cyclic definition") | §4's `Value` ↔ `Frame`, §5's instruction trees | environment is a **frame index** into `Store`; instructions are **flat** with an `Op` and two `Operand`s |
| No operator precedence | every expression | parentheses, as SICP's own examples do |

## Building the site

```bash
npm install
npm run docs:dev      # live preview
npm run docs:build    # static site → book/.vitepress/dist
```

Deployment is `.github/workflows/pages.yml`: it runs the examples first, then
builds and publishes to GitHub Pages. Pages must be set to source
"GitHub Actions" in the repository settings.

## Layout rules

- Chapter directories are `chapter-01` … `chapter-05` (kebab-case, zero-padded),
  in `src/`, `tests/`, `book/examples/`, and as `chapter-NN.md` in `book/docs/`.
- Module filenames are kebab-case (`higher-order.yo`); identifiers are
  `snake_case`. This matches Yo's own conventions.
- One `book/examples/chapter-NN/NN-slug.yo` file per section-sized topic, with
  `// #region` markers around the parts the prose includes. Give a region a
  name that reads as what it is (`factorial-iter`, not `code-2`).
- The library modules under `src/` and the example programs under
  `book/examples/` are allowed to overlap: `src/` is the tested library, the
  examples are the version the prose shows with `println`s and expected output.
  Keep the two consistent — an example that disagrees with the library is a bug.
