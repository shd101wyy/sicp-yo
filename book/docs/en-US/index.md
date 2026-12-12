# SICP in Yo

*Structure and Interpretation of Computer Programs* teaches you to think about
computation — not about a particular language. This edition keeps the book's
chapters, sections and exercises, and writes every program in **Yo**, a
statically typed language that compiles to readable C11.

It follows the structure of the [SICP JS](https://sicp.sourceacademy.org/)
adaptation, whose JavaScript is closer to Yo than Scheme is: both are
statically-shaped, expression-oriented languages without a Lisp reader. Where
SICP JS had to make a translation decision, this book makes the corresponding
one for Yo and says so in the text. The prose is original; the authors of SICP
(Abelson and Sussman) and of SICP JS (Henz and Wrigstad) are credited as the
source of the material.

## Why Yo

- **Ownership is explicit.** Every value has one owner; sharing is `Rc`/`Arc`;
  a borrow is `&T`. SICP's `set!`, mutable pairs and streams each get a
  precise, teachable spelling (§3).
- **No operator precedence.** Mixed adjacent operators need parentheses. That
  is the substitution model's discipline made mandatory.
- **Compiles to C11.** You can read what your program becomes.
- **One kind of exit.** A failure is a `Result`; a handler is a value. §4's
  evaluator never needs an exception.

## How to read it

Every program in the text is a real file under
[`book/examples/`](https://github.com/shd101wyy/sicp-yo/tree/main/book/examples),
and every output quoted is checked by CI. The code included in the chapters is
pulled from those files by file, not retyped, so the text cannot drift from the
programs.

## A caveat this book is honest about

SICP leans on Scheme's tail-call rule. Yo guarantees no tail-call elimination,
so an iterative *process* is written as a `while` loop, and this book says so
the first time it matters (§1.2.1). The result is not a lesser SICP: it is the
same book for a language whose values have owners.

## Chapters

- [Chapter 1 — Building Abstractions with Procedures](/chapter-01)
- [Chapter 2 — Building Abstractions with Data](/chapter-02)
- [Chapter 3 — Modularity, Objects, and State](/chapter-03)
- [Chapter 4 — Metalinguistic Abstraction](/chapter-04)
- [Chapter 5 — Computing with Register Machines](/chapter-05)

## Building locally

```bash
npm install
npm run docs:dev      # http://localhost:5173
npm run docs:build    # static site under book/.vitepress/dist
python3 scripts/check-book-examples.py   # compile and run every example
```
