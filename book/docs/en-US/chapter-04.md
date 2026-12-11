# Chapter 4 — Metalinguistic Abstraction

> Following the structure of SICP and of the SICP JS adaptation. The evaluator
> is a real program under `book/examples/chapter-04/`; every output quoted is
> checked by CI.

Chapter 3 gave programs state. This chapter gives them a **language**: an
interpreter for a small Scheme, written in Yo, that evaluates the same
programs chapter 1 taught you to write by hand. It is the book's centrepiece,
and it is the best test of whether Yo can express what SICP is about.

## 4.1 The Metacircular Evaluator

The evaluator's shape is SICP's: a `Value` type, an environment of frames,
`eval` and `apply`, and a table of primitives. `eval` dispatches on the form;
`apply` calls a primitive or binds a closure's arguments in a new frame.

### 4.1.1 The Core of the Evaluator

<<< ../../examples/chapter-04/01-evaluator.yo#value

<<< ../../examples/chapter-04/01-evaluator.yo#store

Two Yo constraints shape this, and both are worth stating because they are the
edition's own design decisions:

**1. Mutually recursive types are rejected.** In Scheme, `Value` holds a
closure that holds a frame that holds `Value`. Yo reports that cycle as a
"cyclic definition" at type-check time. The break is to make an environment a
**frame index**: a closure stores the *number* of the frame it was made in, and
the evaluator looks that number up in its `Store`. The environment is still a
chain of frames — the chain is just a `Vec(Frame)` and the links are numbers.

**2. Procedures are data, not host closures.** §4.1.4's lesson is that the
evaluator should abstract over its representation of procedures. Yo enforces
it: a `Prim` is an **index** into a table of host functions, so the interpreted
language's `Value` contains no Yo closure at all. That is not a workaround —
it is the chapter's own point, and it means a `Value` can be cloned, stored,
and compared without dragging a host environment along.

### 4.1.2 The Anatomy of the Evaluator

<<< ../../examples/chapter-04/01-evaluator.yo#eval

`eval` is a `match` on the `Value`:
- a number, boolean or primitive evaluates to itself;
- a symbol is looked up through the frame chain;
- a `Cons` is a form or an application: `if`, `lambda`, `quote`, `define`,
  `set!`, or a call;
- a closure evaluates to itself.

`is_form` is a small helper because the head of a form is a symbol: it asks
whether `v` is the symbol `if`, `lambda`, and so on.

### 4.1.3 Applying Procedures

<<< ../../examples/chapter-04/01-evaluator.yo#apply

`apply_value` is §4.1.2's `apply`:
- a `Prim` calls `prim_apply` with the evaluated arguments;
- a `Closure` allocates a child frame, binds the parameters, and evaluates the
  body **in that frame** — which is the environment model of §3.2, in code.

The parameter binder walks the lambda list and the argument list together.
`evaluating the arguments in order` is `arg_list`, and it is the place where
the evaluator's evaluation order is decided: left to right, as Yo's own is.

### 4.1.4 Data Abstraction of the Evaluator

`prim_of` maps a `Prim` index to an operation, and `prim_apply` performs it.
The book's `apply-primitive-procedure` calls a host function; Yo's calls a
`match` on an enum. The difference matters: the set of primitives is **closed**
and the compiler checks that every one is handled. Adding a primitive is
adding an enum variant and an arm — which is §4.1.4's "how much of the
evaluator is data" question answered in the static direction.

### 4.1.5 The Evaluator as a Program

The example program's output:

```text
42
42
10
25
120
```

Read it in the book's order:

1. `(+ 20 22)` is **42** — primitive application.
2. `((lambda (x) (+ x 1)) 41)` is **42** — closure application.
3. `(if (< 1 2) 10 20)` is **10** — a special form, evaluated by the
   interpreter rather than by a primitive.
4. `(define x 5)` then `(* x x)` is **25** — mutation of the global frame.
5. `(define fact (lambda (n) (if (< n 2) 1 (* n (fact (- n 1))))))` then
   `(fact 5)` is **120** — a **recursive program written in the interpreted
   language**, running on the interpreter.

That last line is the chapter's proof. The interpreter is not a toy that
evaluates arithmetic: it runs the programs of chapter 1, in the syntax SICP
teaches, with the semantics SICP describes.

### 4.1.6 Internal Definitions

The book's `define` in an internal context (§4.1.6) creates the variable in the
**current** frame; Yo's `eval_define` does exactly that. `set!` walks the frame
chain and rebinds the nearest binding, which is §4.1.6's `set-variable-value!`.

### 4.1.7 Separating Syntactic Analysis from Execution

The book's final evaluator splits `eval` into `analyze` (which returns a
procedure of the environment) and `execute`. In Yo that is a natural
refactoring:

```yo ignore
// analyze returns a closure that takes the environment and returns a Value.
Analyzer :: Rc(Dyn(Fn(frame : usize) -> Value));
```

`analyze` is the exercise §4.1.7 leaves to the reader, and the `Dyn` handle is
the right type: an analyzed expression is a *procedure* whose behavior depends
on the form it came from, so it is dynamic dispatch by construction.

## 4.2 Variations on a Scheme — Lazy Evaluation

The book's lazy evaluator delays arguments and forces them on use. Yo's
evaluation is eager, so a lazy evaluator is an interpreter of **thunks** —
exactly chapter 3's `Promise`:

```yo ignore
LazyValue :: enum(Thunk(compute : Rc(Dyn(Fn() -> Value))), Forced(v : Value));
```

The exercise's `force-it` is `Promise`'s `force`; the exercise's
`eval-lazy` is `eval` with one more case. The book's point — normal order is
a change to the evaluator, not to the language — is visible here: the same
`eval` structure, one different case.

## 4.3 Variations on a Scheme — Nondeterministic Computing

`amb` and backtracking are the one construct this book **does not implement**,
and the reason is stated in the plan: Yo has no continuations, and `amb`'s
backtracking resumes a choice point from code that is not its holder. The
book's own alternative is an explicit search loop:

```yo ignore
// try every assignment; the first that passes the predicates wins.
solve_queens :: (fn(n : usize) -> Option(ArrayList(usize)));
```

That is a legitimate way to teach the same idea — the Python edition of SICP
makes the same choice — and exercises 4.35–4.49 are written against it.

## 4.4 Logic Programming

The query language is an interpreter over `Value`: `match`/`unify` on pairs,
and a frame of variable bindings. It reuses §4.1's machinery almost entirely:

```yo ignore
Binding :: struct(var : String, value : Value);
unify :: (fn(a : &Value, b : &Value, binds : &mut ArrayList(Binding)) -> bool);
```

Exercises 4.55–4.79.

---

## Exercises

- **4.1–4.8** — the evaluator's core: `eval` and `apply` written out, then
  extended (`and`, `or`, `let`, `cond`).
- **4.9–4.16** — internal definitions, `let*`, `while`, and the
  "which forms are special" questions.
- **4.17–4.22** — the analysis pass of §4.1.7, and the scan-out-defines
  transformation.
- **4.23–4.28** — the evaluator as a program: `analyze` for each form.
- **4.29–4.34** — lazy evaluation: `delay`-ing arguments and forcing them.
- **4.35–4.49** — `amb` and backtracking, written as an explicit search.
- **4.50–4.54** — the query language's `match` and `unify`.
- **4.55–4.79** — logic programming: rules, recursion, and the `not` question.

---

## Yo notes for this chapter

| SICP / SICP JS | Yo |
| --- | --- |
| a `Value` type holding procedures | `Prim` is an index; a `Closure` stores a frame **index** (mutually recursive types are rejected) |
| `environment` as a chain of frames | `Store.frames : ArrayList(Frame)`, each `Frame` holding a `parent : Option(usize)` |
| a host procedure in `Value` | not allowed by design; the primitive table is `prim_of` + `prim_apply` |
| `(define …)` in a frame | `frame_define(&mut s, frame, name, v)` |
| `set!` | walk `parent` from the current frame and rebind the nearest |
| `apply` a closure | `store_child`, `bind_args`, `eval` in the new frame |
| a reader for `(…)` | `tokenize` + `read_expr`; the cursor is one `Rc(RefCell(usize))` |
| an analyzed expression (§4.1.7) | `Rc(Dyn(Fn(frame : usize) -> Value))` |
| a thunk for lazy evaluation | chapter 3's `Promise` |
| `amb` | an explicit search loop; no continuations |
