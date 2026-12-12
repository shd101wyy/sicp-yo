# SICP in Yo

*Structure and Interpretation of Computer Programs*, written in
[Yo](https://github.com/shd101wyy/Yo) — a statically typed language that
compiles to readable C11.

**Read the book:** <https://shd101wyy.github.io/sicp-yo/> (English, and 中文
under `/zh-CN/`).

This edition keeps SICP's chapters, sections and exercise numbering, and
follows the structure of the [SICP JS](https://sicp.sourceacademy.org/)
adaptation — the closest reference for a language that is neither Scheme nor
Lisp. Every program is a real, runnable `.yo` file; every output quoted in the
text is checked by CI.

## Status

| Chapter | Code | Prose (en) | Prose (zh) | Tests |
| ------- | ---- | ---------- | ---------- | ----- |
| 1 — Building Abstractions with Procedures | ✅ | ✅ | ✅ | 30 |
| 2 — Building Abstractions with Data | ✅ | ✅ | ✅ | 31 |
| 3 — Modularity, Objects, and State | ✅ | ✅ | ✅ | 11 |
| 4 — Metalinguistic Abstraction | ✅ | ✅ | ✅ | 12 |
| 5 — Computing with Register Machines | ✅ | ✅ | ✅ | 9 |

## Project layout

| Path | What it is |
| ---- | ---------- |
| `src/chapter-NN/` | The book's programs as a tested library (`sicp-yo/chapter-NN/…`). |
| `tests/chapter-NN/` | Tests for those modules. |
| `book/docs/en-US/`, `book/docs/zh-CN/` | The prose, chapter by chapter. |
| `book/examples/chapter-NN/` | The runnable programs the prose quotes, with `// expect:` output. |
| `scripts/check-book-examples.py` | Compiles, runs and verifies every example, every snippet include, and every complete ` ```yo ` block. |
| `book/.vitepress/` | The site: config plus the Yo TextMate grammar for highlighting. |
| `spec/` | Laws for `yo verify`. |
| `build.yo`, `yo.toml` | The Yo project definition. |

## Build and test

```bash
yo build                                # exe + library
yo build test                           # the test suite
yo check ./src                          # type-check
yo fmt book/examples src                # format the examples
python3 scripts/check-book-examples.py  # compile and run every book example
```

## Build the book

```bash
npm install
npm run docs:dev      # live preview at http://localhost:5173
npm run docs:build    # static site under book/.vitepress/dist
```

The site is published to GitHub Pages by `.github/workflows/pages.yml`, which
runs every example first: a chapter whose programs no longer compile is never
published. Enable it under **Settings → Pages → Source: GitHub Actions**.

## Writing a chapter

1. Put the programs in `book/examples/chapter-NN/` with `// #region` markers
   and `// expect:` lines for the output the text shows.
2. Put the tested library versions in `src/chapter-NN/`, with tests in
   `tests/chapter-NN/`.
3. Write `book/docs/en-US/chapter-NN.md` and `book/docs/zh-CN/chapter-NN.md`,
   quoting programs with `<<< ../../examples/chapter-NN/NN-slug.yo#region`.
4. Run `python3 scripts/check-book-examples.py` and `npm run docs:build`.

`AGENTS.md` has the full rules, including the list of Yo limitations this book
works around and why.

## License and attribution

The prose is original, written for this project, and is licensed
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/). It follows the
chapter and exercise structure of *Structure and Interpretation of Computer
Programs* by Harold Abelson and Gerald Jay Sussman, and of the SICP JS
adaptation by Martin Henz and Tobias Wrigstad, both published under
CC BY-SA 4.0. The Yo programs are original and licensed under the MIT License.

## Dependencies

Dependencies are declared in `yo.toml` and resolved by Yo's own package manager:

```bash
yo add user/repo       # latest release tag, recorded as a semver range
yo add user/repo@^1.2  # an explicit range
yo add ./path          # a local path dependency
yo remove name
yo install             # fetch what yo.toml declares, write yo.lock
```

`yo build` fetches for you. The other commands — `yo check`, `yo test`,
`yo compile`, `yo doc` — resolve imports but never fetch, so run `yo install`
once after cloning.
