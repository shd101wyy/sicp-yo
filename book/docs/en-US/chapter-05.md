# Chapter 5 — Computing with Register Machines

> Following the structure of SICP and of the SICP JS adaptation. The machine is
> a real program under `book/examples/chapter-05/`; every output quoted is
> checked by CI.

Chapter 4 asked what a program *means*. This chapter asks what a program *is*:
registers, a control sequence, and a stack. The answer SICP gives — a procedure
is a machine — is the bridge from the interpreter of chapter 4 to the compiler
a real language needs, and Yo is a language with a compiler, so the chapter is
closer to home here than anywhere else in the book.

## 5.1 Designing Register Machines

### 5.1.1 A Language for Describing Register Machines

A machine has **registers** (named places), an **operation table**, a
**controller** (a labelled instruction sequence), and a **stack**. The
instruction set:

<<< ../../examples/chapter-05/01-register-machine.yo#instr

`Test` is the book's `(test (op =) (reg b) (const 0))` **and** its following
branch in one instruction: it jumps to its label when the condition holds. That
is a small difference in surface and none in meaning, and it makes the
controller read as a `match` rather than a two-step dance.

**Why the instructions are flat.** The book's `(assign val (op +) (reg a)
(reg b))` is a tree: the operation holds operands. A tree inside an `enum` is a
**cyclic type definition** in Yo as soon as an operand is another
`Self`-holding operation, so this machine's `Assign` names an `Op` and exactly
two operands. That is enough for every controller SICP draws by hand in §5.1–5.2
— `gcd`, factorial, the explicit-control evaluator's arithmetic — and it means
the machine's step function is a `match` on a flat instruction, not a recursive
walk. Exercise 5.2's "make the machine a value" is then a matter of adding
instructions, not restructuring.

### 5.1.2 The Machine as a Value

<<< ../../examples/chapter-05/01-register-machine.yo#machine

The machine is data: a code vector, a label table, a register file and a stack.
That is §5.1.2's point, and it is why a machine can be *built* by a program —
§5.2's assembler, and the compiler of §5.5.

### 5.1.3 The Control Loop

<<< ../../examples/chapter-05/01-register-machine.yo#run

The control loop is a program counter and a `while`. `Goto` and `Branch` write
the counter; `Save` and `Restore` push and pop the stack.

**This is the chapter's tail-call lesson.** In the book, `ev-sequence`'s last
expression runs in tail context and the machine jumps to it — which is why the
explicit-control evaluator runs in constant space. This machine has no
procedure calls at all: `Goto` is a jump, and a jump does not grow the stack.
Chapter 1 had to write a `while` loop for an iterative process because Yo does
not eliminate tail calls; chapter 5 shows what the machine does instead, and
why a compiler can promise what a recursive procedure cannot.

### 5.1.4 The gcd Machine

<<< ../../examples/chapter-05/01-register-machine.yo#gcd

The program prints **2** for `gcd(206, 40)`, which is figure 5.4's answer.

### 5.1.5 The Factorial Machine

<<< ../../examples/chapter-05/01-register-machine.yo#factorial

**720** for `n = 6`.

The example's third output is **5**: a hand-written machine that saves `a`,
overwrites it with `9`, then restores it. The stack is not decoration — it is
what makes a nested computation possible, and §5.1.5's recursive factorial uses
it.

### 5.1.6 The Bank Account Machine

The book's account machine (§5.1.4 in some editions) adds a stack to `gcd`'s
shape: `withdraw` saves the balance, subtracts, and restores on failure. In Yo
it is the same instruction set plus one more register. The example's
`Save`/`Restore` round-trip is the exercise's core.

## 5.2 A Register-Machine Simulator

The simulator is an interpreter of machines, and Yo already has the pieces:
`Machine` is a struct, `run` is a loop, and the assembler is a parser from text
to `Instr` — the same shape as chapter 4's reader.

```yo ignore
// (assign val (op +) (reg a) (reg b)) → Instr.Assign(...)
assemble :: (fn(source : &str) -> Machine);
```

Exercises 5.7–5.13 ask for the assembler's pieces: label resolution (done in
`gcd_machine` by hand), the `(const …)` reader, and the operation table.

## 5.3 Storage Allocation and Garbage Collection

The book's §5.3 is a *memory* chapter: a machine with a heap, `cons` cells, and
a collector. Yo's answer is chapter 3's: `Rc`/`Arc` count, a cycle leaks unless
broken by a `Weak`, and there is no scan-able heap to collect. The chapter's
lesson — that a list is a pair of pointers and that free storage must be
reclaimed — is best taught here by reading `std`'s `Rc` implementation, which
is exactly vector 5.3's `cons`/`car`/`cdr` with a reference count added.

**A machine with a heap** is still writable in Yo: a `Store` of
`ArrayList(Option(Cell))` where a `Cell` holds two indices, and a mark-sweep
over it. Exercises 5.20–5.26 are a good place to do that, and the result is a
collector you can watch.

## 5.4 The Explicit-Control Evaluator

§5.4 takes chapter 4's `eval` and runs it on the machine: the controller is a
label per evaluator case, the stack holds pending operations, and the
environment is a register. The pieces are all in chapters 4 and 5:

| Chapter 4 | Chapter 5 |
| --- | --- |
| `eval`'s `match` | a `Test`/`Branch` chain over the form's tag |
| `apply_value` | a controller section with `Save`/`Restore` |
| the frame store | a heap of frames, with indices (chapter 4's design again) |
| a pending argument list | the stack |

Exercise 5.26–5.30.

## 5.5 Compilation

§5.5 is the chapter's destination: compiling a program to a machine's
instruction sequence. Yo is already a compiler, and its own `src/codegen/`
is the real thing — a program that emits C11 rather than machine instructions,
with the same structure:

| §5.5 | `src/codegen/` in Yo |
| --- | --- |
| `compile` a form to instructions | `generate_*` per expression node |
| the machine's registers | C locals and the emitter's buffers |
| the stack | the C stack, plus the deferred-drop lists |
| the label table | the emitted function names |

The book's exercise 5.38–5.52 (compile `let`, `if`, procedure calls, and
`define`) is what chapter 4's evaluator plus this machine already do; the
interesting Yo version is to read `src/codegen/exprs/` beside the book's
`compile` and see the same recursion one level down.

---

## Exercises

- **5.1–5.6** — the machine as data, the controller's step function, and the
  stack's role.
- **5.7–5.13** — the assembler: labels, `(const …)`, and the operation table.
- **5.14–5.19** — the simulator's monitoring and tracing.
- **5.20–5.26** — storage allocation: a heap, `cons`, and a mark-sweep
  collector over `ArrayList(Option(Cell))`.
- **5.27–5.37** — the explicit-control evaluator: `eval` and `apply` as a
  controller, with the stack as the pending-operations list.
- **5.38–5.52** — compilation: `let`, `if`, calls, and the open-coded
  primitives.

---

## Yo notes for this chapter

| SICP / SICP JS | Yo |
| --- | --- |
| `(assign v (op +) (reg a) (reg b))` | `Instr.Assign(reg, op, a, b)` — flat, two operands, because a tree inside an enum is a cyclic type |
| `(test …)` then `(branch …)` | one `Instr.Test(op, a, b, label)`: jumps when the condition holds |
| the register file | `HashMap(String, i64)` |
| the stack | `ArrayList(i64)`, `Save`/`Restore` |
| the label table | `HashMap(String, usize)` |
| `(goto (label …))` | `Instr.Goto` — a jump that does not grow the stack, which is chapter 1's missing tail call made explicit |
| a heap and a collector | `Rc`/`Arc` count; a cycle leaks; a real collector is a `Store` of cells and a mark-sweep |
| the compiler | `src/codegen/` in the Yo tree: the same `compile` recursion, emitting C |
