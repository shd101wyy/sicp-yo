# Chapter 3 — Modularity, Objects, and State

> Following the structure of SICP and of the SICP JS adaptation. The programs
> are real files under `book/examples/chapter-03/`; every output quoted is
> checked by CI.

Chapters 1 and 2 built programs from procedures and data. This chapter adds
**time**: a value that changes, an object that owns it, and the price of
letting state into a language that spent two chapters without it.

Yo's answer to `set!` is a **cell**, `Rc(RefCell(T))`: one place, shared by
every handle, read with `.with` and written with `.with_mut`. That choice is
not an accident of the standard library — it follows from ownership. A closure
that captured a local by `&mut` would freeze the outer binding until the
closure died (E0910), so the way to let two procedures write one variable is
to make the variable a shared cell.

## 3.1 Assignment and Local State

### 3.1.1 Local State Variables

<<< ../../examples/chapter-03/01-accounts.yo#cell

`cell_get` and `cell_set` are two derefs because `Cell` is a type alias for
`Rc(RefCell(i64))`: the `&Cell` parameter gives `&Rc(RefCell(i64))`, `.*`
reaches the `Rc`, `.*` again the `RefCell`.

### 3.1.2 The Benefits of Introducing Assignment

`make-account` is the chapter's central example: a procedure that owns a
balance and dispatches on a message.

<<< ../../examples/chapter-03/01-accounts.yo#account

Its output:

```text
50
-10
30
30
```

The two withdrawals are 100−50 = 50 and 50−60 = −10: the unguarded account
allows an overdraft, exactly as the book's first version does. The point of
the example is that `balance` is **shared**: every call sees the previous
call's write, because every call reaches the same `RefCell`.

Making two accounts makes two independent cells. That is what "an object"
means here: state plus the procedures that see it.

### 3.1.3 The Costs of Introducing Assignment

The book's exercise 3.1 asks for `make-accumulator`; 3.2 adds a counter; and
3.3 introduces `make-monitored`. §3.1.3's **accumulator with `set!`** is:

<<< ../../examples/chapter-03/01-accounts.yo#withdraw

The program's output after the four withdrawals is the book's: `70`, `40`,
`10`, then `Insufficient funds` and the balance stays `10`.

### 3.1.4 The Substitution Model, Again

With assignment, the substitution model **stops working**. `(f 5)` cannot be
reduced by substituting `5` for `x` if `f` writes a variable: the same
expression evaluated twice has two values. Yo makes this explicit by requiring
`mut` on a binding and a cell for shared mutation; there is no way to write
the book's `set!` on a captured local, which is the model's honesty rather
than a limitation.

## 3.2 The Environment Model of Evaluation

### 3.2.1 The Rules for Evaluation

An environment is a chain of frames; a variable is a place in a frame. Yo's
`fn` items have no environment beyond their parameters (a block-level `fn`
cannot capture, §1.1.7); a `=>` closure carries its captures **by value**.
That is a simplification worth understanding: the environment model's
"a closure is code plus a pointer to its defining frame" becomes "a closure is
code plus copies of the values it named, or handles to the cells it named".

### 3.2.2 Applying the Rules

A recursion like `sqrt_iter` still follows the model: each call has its own
frame, parameters are places in it, and the chain of frames is the stack. What
changes with state is that two frames can hold *handles* to one cell.

### 3.2.3 Frames as the Repository of Local State

The environment model's frame is exactly what a `struct` holding an
`Rc(RefCell(...))` field encodes.

## 3.3 Modeling with Mutable Data

### 3.3.1 Mutable List Structure

The book's `set-car!`/`set-cdr!` change a pair in place. In Yo, a mutable pair
is `Rc(RefCell(...))` per field, or one `RefCell` around a tuple. The
`set-car!` of chapter 2's `Datum` is:

```yo ignore
// A mutable pair: one RefCell per field.
MPair :: struct(car : Rc(RefCell(i64)), cdr : Rc(RefCell(i64)));

set_car :: (fn(p : &MPair, v : i64) -> unit)({
  p.car.*.*.with_mut(slot => {
    slot.* = v;
  });
});
```

The circular-list exercises (3.16–3.19) work on that type. The book's warning
about cycles is also Yo's: an `Rc` cycle leaks unless broken by a `Weak` on
the back edge.

### 3.3.2 Queues

Exercise 3.22's queue is a pair of mutable pointers, and Yo's version is two
cells (`Queue` in `src/chapter-03/state.yo`). The real queue is
`std/collections/array-list` with an index, and the comparison is the lesson:
the book builds a queue twice (the pointer version and the `ArrayList` version)
precisely to show that the interface hides the representation.

### 3.3.3 Tables

The two-dimensional table of §3.3.3 is `HashMap` keyed by a pair; `std`'s
map is the production version. The exercise's point — that the table's
representation can be a linear list, a sorted list, or a tree — is chapter 2's
`Tree` again.

## 3.4 Concurrency: Time Is of the Essence

The book's `make-serializer` exists because Scheme has no built-in
synchronization. Yo's async runtime is **single-threaded per thread**: one
event loop owns all I/O, a task never migrates, and nothing preempts a
function body. Within that model a function is already atomic, and
`make_serializer` is the identity:

```yo ignore
make_serializer :: (fn() -> Impl(Fn(f : &Impl(Fn() -> unit)) -> unit))(run_one);
```

The book's `make-account` exercise with a serializer (`(serialized-account
balance)`) is therefore written the same way, with the serializer doing
nothing — and *that* is the interesting Yo lesson: the guarantee the book
builds by hand is a property of the runtime.

### 3.4.1 The Nature of Time in Concurrent Systems

Exercise 3.38's three-process interleaving question is about a runtime with
preemption. Yo's single-threaded event loop removes the interleaving entirely;
the parallelism runtime (`src/codegen/parallelism/`) is a separate, explicit
choice, and `Arc(Mutex(T))` is the tool there.

### 3.4.2 Mechanisms for Controlling Concurrency

`std/sync`'s `Mutex`, `RwLock` and `Atomic*` are for the multi-threaded
runtime. The chapter's *serializer* lesson — that a critical section is a
procedure run to completion — is what `Mutex.with_lock` gives across threads.

## 3.5 Streams

§3.5 is the chapter's most Yo-specific section, and the one place this edition
departs from the book's shape.

### 3.5.1 Streams Are Delayed Lists

A stream is a head plus a **promise** for the tail.

<<< ../../examples/chapter-03/02-streams.yo#stream

<<< ../../examples/chapter-03/02-streams.yo#take

The example's output:

```text
42
42
1
0
1
2
3
4
```

The `42 42 1` is the promise: `force_counted` returns 42 twice and the
counter says the computation ran **once**. The `0 1 2 3 4` is the stream:
`take` walks five heads of `integers-from`.

**The departure.** The book's `(delay e)` captures an expression. Yo cannot:
a type may not name a function that returns itself (a cyclic definition at
type-check time), so a `Stream` field cannot hold a `Fn() -> Rc(Stream)`. The
promise's thunk is therefore **supplied by the caller**:

```yo ignore
stream_cdr :: (fn(s : &Stream, thunk : &Impl(Fn() -> Rc(Stream))) -> Rc(Stream));
```

`take` supplies it, and the memo cell makes sure it runs at most once. The
observable behaviour is §3.5.1's: a tail is computed on first access and never
again.

A second constraint shaped the code: a zero-argument `Dyn(Fn() -> unit)` call
does not transpile in this compiler
(`issues/2026-12-11-a-zero-argument-dyn-fn-unit-call-does-not-transpile.md`),
so the generator is threaded as `Rc(Dyn(Fn(n : i64) -> Rc(Stream)))` — a
`Dyn` with one argument — and the promise captures that handle.

### 3.5.2 Infinite Streams

`integers_from` is infinite and `take` decides how much to look at. The
stream's laziness is what makes that safe: `take(&source, 5)` computes five
nodes and no more, and `stream_map_n` computes each element once.

### 3.5.3 Exploiting the Stream Paradigm

Exercise 3.54's `mul-streams`, 3.55's `partial-sums`, and the `stream-map`
family (`(+ s1 s2)`) all fit the same node type. The **implicit stream**
of §3.5.4 — the integer stream defined by `(cons-stream 1 (add-streams ones
integers))` — is the exercise that shows why memoization matters: without it,
`(stream-ref s n)` is exponential.

### 3.5.4 Streams and Delayed Evaluation

`integral` as a stream (exercise 3.73) and the `solve` procedure of §3.5.4
are where the book's normal-order evaluation becomes essential: a stream's
tail must not be evaluated when the node is built. Yo's `cons_stream` builds
an *empty* memo cell, so the tail is not evaluated — that is the normal-order
behaviour, spelled as a cell.

### 3.5.5 Modularity of Object and Stream Views

The book's finale: `make-account` and the stream form of the same account.
The comparison is the chapter's deepest lesson, and Yo states it plainly —
an object is a closure over cells; a stream is a cell that a closure fills
later.

---

## Exercises

- **3.1–3.8** — accumulators, `make-monitored`, `make-account` with a
  password, and the environment-model questions.
- **3.9–3.20** — the environment model, `set-car!`/`set-cdr!`, cycles, and
  the sharing questions.
- **3.21–3.23** — queues; `src/chapter-03/state.yo`'s `Queue` is the pointer
  version.
- **3.24–3.27** — tables, including the two-dimensional one.
- **3.28–3.37** — digital circuits and constraint propagation (§3.3.5); a
  wire is a cell plus a list of handlers.
- **3.38–3.49** — concurrency: `make-serializer`, the timed tests, and the
  account-exchange exercises. Yo's single-threaded runtime makes 3.38–3.47
  "already serialized", which is worth proving to yourself.
- **3.50–3.62** — streams: `stream-map`, `stream-filter`, `mul-streams`,
  `partial-sums`, the implicit integer stream, and the alternating series for
  `ln 2`.
- **3.63–3.72** — stream exercises on memoization, `sqrt` as a stream, and
  `integral` as a stream.
- **3.73–3.82** — delayed evaluation, `solve`, and the randomized `rand`
  stream.

---

## Yo notes for this chapter

| SICP / SICP JS | Yo |
| --- | --- |
| `(set! x v)` on a captured local | not available by capture; a cell `Rc(RefCell(T))`, `c.*.*.with_mut` |
| a shared variable | one `Rc(RefCell(T))`, cloned into each closure |
| `(define (make-account b) …)` | a closure returning `Impl(Fn(m : Message) -> i64)`, capturing one cell |
| `dispatch` on symbols | `match` on a `Message` enum |
| `(delay e)` | a `Promise` whose memo cell the caller's `&Impl(Fn() -> i64)` fills |
| `(force p)` | `force(&p, &compute)` — the computation is a parameter |
| `cons-stream` / `stream-cdr` | `cons_stream(head)`, `stream_cdr(&s, &thunk)` — the thunk is a parameter |
| a stored thunk (`Rc(Dyn(Fn() -> unit))`) | does not transpile today; thread a `Dyn(Fn(x : i64) -> T)` instead |
| `make-serializer` | the identity: Yo's async runtime is single-threaded per thread |
| `Mutex`, `Atomic*` | `std/sync`, for the multi-threaded runtime only |
