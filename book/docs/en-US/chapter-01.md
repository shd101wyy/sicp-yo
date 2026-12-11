# Chapter 1 — Building Abstractions with Procedures

> This is a Yo edition of *Structure and Interpretation of Computer Programs*
> (Abelson & Sussman, 1985/1996), following the chapter and section structure
> and the exercise numbering of the **SICP JS** adaptation (Henz & Wrigstad),
> which is the closest reference for a language that is neither Scheme nor
> Lisp. The prose here is written for Yo: every program is a real, runnable
> `.yo` file, and every output quoted in the text is checked in CI.

## 1.1 The Elements of Programming

A powerful language is not a collection of features. It is three things:

1. **primitive expressions** — the simplest entities the language is
   concerned with;
2. **means of combination** — compound entities are built from simpler ones;
3. **means of abstraction** — compound entities are named and manipulated as
   units.

In Yo these are: literals and names, `f(a, b)` application with `(...)`
grouping, and `name :: (fn(x : T) -> R)(body)` definitions.

### 1.1.1 Expressions

In Scheme an expression is read and evaluated by a REPL. In Yo an expression
is compiled: a program is a file whose last act is an exported `main`.

```yo
import("std/math");
{ println } :: import("std/fmt");

main :: (fn() -> unit)({
  println(`${i64(486)}`);
  println(`${f64(2.9).sqrt():.4}`);
});
export(main);
```

The first line of output is `486` and the second is `1.7029`. The `${…}`
form is Yo's interpolation: it writes a `Display` value into a `String`, and
the `:.4` after the colon is a format spec (four decimal places).

> **Scheme → Yo.** `(+ 137 349)`, a prefix list, becomes `(137 + 349)`, an
> infix expression with explicit parentheses. Yo has **no operator
> precedence**: mixed adjacent operators are a parse error, and `(...)` groups
> them. That is the same discipline SICP asks for, made mandatory.

### 1.1.2 Naming and the Environment

A name is bound with `::` at compile time, or `:=` at run time:

```yo
radius :: i64(10); // a compile-time constant
area :: (fn(r : i64) -> f64)((f64(3.14159) * f64(r * r)));
```

`::` values are inlined and cannot be mutated; `:=` introduces a run-time
binding, which is immutable unless written `mut(...)`:

```yo
mut(count) := i64(0);
count = (count + i64(1));
```

That is `(define count 0)` followed by `(set! count (+ count 1))`, and it is
the whole of §1.1.2's "environment" idea: a name is a place that holds a
value, and the place can be written only when declared writable.

### 1.1.3 Evaluating Combinations

To evaluate `(a + b) * c`, Yo evaluates `a`, `b` and `c`, applies `+`, then
applies `*`. The rule is exactly SICP's substitution model — **except** that
Yo's argument evaluation order is left to right and enforced, and that all
operands must already have a type.

### 1.1.4 Compound Procedures

The book's first compound procedure:

```yo
square :: (fn(x : i64) -> i64)(x * x);

sum_of_squares :: (fn(x : i64, y : i64) -> i64)(
  square(x) + square(y)
);
```

A `fn`'s type is written **in full** — parameter names, parameter types, and
the result type — and the body follows in a second pair of parentheses. The
spelling is `name :: (fn(...) -> R)(body);`. There is no `define`, no separate
lambda form, and no overloading: one name, one procedure.

### 1.1.5 The Substitution Model for Procedure Application

Application substitutes arguments for parameters, then evaluates the body.
Yo's `fn` items have one body and one resulting C function; a *closure*
(`=>`, below) carries an environment. The substitution model is how you
reason about a `fn`; §1.3 shows where it stops being the whole story.

### 1.1.6 Conditional Expressions and Predicates

`cond` is a call whose arms are `condition => value`:

```yo
abs_cond :: (fn(x : i64) -> i64)(
  cond((x < i64(0)) => -x, true => x)
);
```

`if(c, then)` and `if(c, then, else)` are sugar for a two- or three-arm
`cond`. The arms of one `cond` must agree on a type.

### 1.1.7 Example: Square Roots by Newton's Method

The book's centrepiece for this section, in Yo:

<<< ../../examples/chapter-01/01-sqrt-newton.yo#sqrt-fn

Its output:

```text
3.000092
1.414216
4.000001
```

Two spellings are worth reading carefully. The first keeps the book's
internal definitions as **module-level helpers** that take `x` as a parameter.
The second makes them **closures** that capture the enclosing `x`:

<<< ../../examples/chapter-01/01-sqrt-newton.yo#sqrt-closure

A `fn` definition written inside a block is a compile-time item: it does not
see the enclosing function's parameters (trying is E0408). A closure does,
which is why `sqrt_closure` uses `Impl(Fn(...))` values bound with `:=`.

**Why a `while` loop?** Because Yo guarantees no tail-call elimination. The
book's `sqrt-iter` is tail-recursive, and in Scheme that means constant
space; in Yo the equivalent guarantee comes from writing the loop, not from
the recursion. Section 1.2 returns to this at length.

---

## 1.2 Procedures and the Processes They Generate

A *procedure* is the text of a recipe. A *process* is what the recipe does
when it runs. Two procedures can look alike and describe very different
processes — which is the subject of this section.

### 1.2.1 Linear Recursion and Iteration

<<< ../../examples/chapter-01/02-processes.yo#factorial

<<< ../../examples/chapter-01/02-processes.yo#factorial-iter

`factorial` must remember `n` multiplications on the way out: its process
grows with `n`. `factorial_iter` carries the answer in `product` and the
count in `counter`: its process is **constant in stack**.

Both print `720` for `n = 6`, and the difference is not visible in the
answer — it is visible in how the computation is shaped. SICP makes this
distinction by showing the substitution model's chain of pending operations.
In Yo you can show the same thing by watching the two functions' stack
depth, and the practical difference is that `factorial_iter` can count to a
million in a loop while `factorial` cannot.

**Tail calls.** SICP relies on Scheme's rule that a tail-recursive call does
not grow the stack. Yo documents the opposite: **no tail-call elimination is
guaranteed** (`docs/en-US/FUNCTIONS.md` in the Yo tree). This book therefore
uses two spellings:

- an explicit `while` loop wherever the text says "this process is
  iterative", which is constant-stack **by construction**;
- `recur(a, b, …)` — a self-call the C compiler may turn into a jump when
  nothing is pending — where the recursion is the clearer expression and the
  depth is bounded.

The `while` spelling is not a workaround for a missing feature. Yo's
ownership model makes a drop run *after* a call returns, so a tail call with
a live local is not a tail call in C; a guarantee would need an explicit form
that errors where it cannot be kept. For the book, `while` is the honest
translation of "iterative process".

### 1.2.2 Tree Recursion

`fib` is the book's first tree-recursive procedure:

<<< ../../examples/chapter-01/02-processes.yo#fib

`fib(10)` is `55`; the interesting number is the *call count*, which is
exponential. SICP uses this to make a point about measuring processes, not
just programs.

### 1.2.3 Orders of Growth

`expt` by repeated multiplication is `Θ(n)`; `fast-expt`, by successive
squaring, is `Θ(log n)`:

```yo
fast_expt :: (fn(b : i64, n : i64) -> i64)(
  cond(
    (n == i64(0)) => i64(1),
    ((n % i64(2)) == i64(0)) => {
      h := fast_expt(b, (n / i64(2)));
      (h * h)
    },
    true => (b * fast_expt(b, (n - i64(1))))
  )
);
```

The recursion here is `O(log n)` **deep**, so the stack is not a concern even
without tail calls: at `n = 10⁹` the depth is about 30.

### 1.2.4 Exponentiation

Covered above; exercises 1.16–1.18 ask for the iterative variant and for
multiplication by repeated addition (`fast_mul` in
`src/chapter-01/processes.yo`).

### 1.2.5 Greatest Common Divisors

Euclid's algorithm:

```yo
gcd :: (fn(a : i64, b : i64) -> i64)(
  cond((b == i64(0)) => a, true => gcd(b, (a % b)))
);
```

`%` keeps the sign of the dividend (C's `remainder`), so `gcd(-4, 6)` is
`2` here, which is what exercise 1.20 asks the reader to compare against
Scheme's `remainder` and `modulo`.

### 1.2.6 Example: Testing for Primality

The book's two algorithms — trial division and the Fermat test — both
translate directly:

```yo
smallest_divisor :: (fn(n : i64) -> i64)({
  mut(d) := i64(2);
  while((d * d) <= n, {
    if((n % d) == i64(0), return(d));
    d = (d + i64(1));
  });
  n
});

prime_by_division :: (fn(n : i64) -> bool)((smallest_divisor(n) == n));
```

The Fermat test needs modular exponentiation, which is `fast_expt` with a
`%` at each step; that is exercise 1.25.

### 1.2.7 Example: The `count-change` Program

<<< ../../examples/chapter-01/02-processes.yo#count-change

`count_change(100, 5)` is `292`, the book's answer. The function is
tree-recursive and exponential in `amount`; exercise 1.11 asks for an
iterative version, which in Yo is a table built with a `mut` local.

---

## 1.3 Formulating Abstractions with Higher-Order Procedures

A procedure that takes a procedure is the language's most powerful
abstraction. In Yo a procedure parameter is `Impl(Fn(x : T) -> R)`: a single
concrete closure type, which a named `fn` or a `=>` literal fills.

### 1.3.1 Procedures as Arguments

<<< ../../examples/chapter-01/03-higher-order.yo#sum

<<< ../../examples/chapter-01/03-higher-order.yo#sum-cubes

`sum_cubes(1, 10)` is `3025` — the book's answer.

Note the `&` on `term` and `next`. `Impl(Fn(...))` is **move-only**: the
closure owns its captures, and a by-value parameter would be consumed by the
first call. A function that calls its argument more than once therefore takes
`&Impl(Fn(...))`, and the call site lends it:

```yo ignore
sum_cubes :: (fn(a : i64, b : i64) -> i64)(sum(cube, a, inc, b));
```

`cube` and `inc` are named `fn` items, and the `&` is applied implicitly to a
function name; a closure *value* needs `&f`.

### 1.3.2 Constructing Procedures Using `lambda`

Yo's counterpart of `lambda` is the `=>` closure:

```yo ignore
pi_sum :: (fn(a : f64, b : f64) -> f64)(
  sum_f64(x => (f64(1.0) / (x * (x + f64(2.0)))), a, x => (x + f64(4.0)), b)
);
```

A closure may name its captures. With no capture list it captures what it
names, by value; `{ &x }` captures by reference and `{ &mut x }` exclusively.
`pi_sum(1, 1000)`, multiplied by 8, is `3.13959` — the book's approximation
to π improves as the upper bound grows (exercise 1.31).

### 1.3.3 Procedures as General Methods

`fixed_point` and `average_damp` give the half-interval and Newton methods
for roots:

<<< ../../examples/chapter-01/03-higher-order.yo#fixed-point

<<< ../../examples/chapter-01/03-higher-order.yo#newton

`newtons_method` finds a root of `x³ - 2` at `1.259921`, which is ∛2. Note
that `newton_transform` returns a closure that captures `g` by reference: the
returned `Impl(Fn(...))` is a value whose lifetime the caller owns, and
capturing `g` by reference works because `fixed_point` keeps `g` alive for
the whole search.

### 1.3.4 Procedures as Returned Values

`compose` and `repeated` are the section's payoff:

```yo
compose :: (
  fn(
    f : &Impl(Fn(x : f64) -> f64),
    g : &Impl(Fn(x : f64) -> f64)
  ) -> Impl(Fn(x : f64) -> f64)
)(x => f(g(x)));
```

A caveat worth knowing: **`Impl` is static dispatch**, so every arm of a
`cond` that returns a closure must return the *same closure type*. Two
different `=>` literals in two arms are E0601 by design; when the program
needs to choose between different closures at run time, the type is
`Rc(Dyn(Fn(x : T) -> R))` (§3.1). `repeated`, in exercise 1.43's recursive
form, hits this and also a codegen defect in the current compiler
(`issues/2026-12-11-…` in the Yo tree); the book's version loops instead:

```yo
repeated_apply :: (fn(f : &Impl(Fn(x : i64) -> i64), n : i64, x : i64) -> i64)({
  mut(result) := x;
  mut(i) := i64(0);
  while(i < n, {
    result = f(result);
    i = (i + i64(1));
  });
  result
});
```

---

## Exercises

The book's exercises are worth doing in Yo for the same reason they are worth
doing in Scheme: each one re-derives a piece of the language. A selection
that this chapter's code already supports:

- **1.1–1.8** — the substitution model; write each as a `fn` and check the
  printed value.
- **1.9** — `+` by `inc`/`dec`, recursive and iterative (the iterative one is
  a `while` loop in Yo).
- **1.10** — `Ackermann`, `f`, `g`, `h` (`src/chapter-01/processes.yo` has all
  four).
- **1.11** — `f(n) = n if n < 3, else f(n-1) + 2f(n-2) + 3f(n-3)`, recursive
  and iterative; the iterative one uses three `mut` locals.
- **1.12** — Pascal's triangle by a recursive `fn`.
- **1.16–1.18** — `fast-expt` iteratively, and `fast_mul` by doubling
  (`src/chapter-01/processes.yo`).
- **1.20** — `gcd` and the number of `remainder` operations.
- **1.21–1.28** — primes, `expmod` (exercise 1.25 needs `fast_expt` with a
  modulus), the Fermat test, and the Carmichael numbers.
- **1.29–1.33** — Simpson's rule, `product`, `accumulate`, `filtered-accumulate`
  (`simpson_integral` in `src/chapter-01/higher-order.yo`).
- **1.34–1.39** — `fixed-point`, `newton-transform`, `compose`, `repeated`,
  and the continued fractions for `e` and `tan`.
- **1.40–1.46** — the cubic solver, `product`, `accumulate`, `smooth`,
  `iterative-improve`.

---

## Yo notes for this chapter

| SICP / SICP JS | Yo |
| --- | --- |
| `(define (f x) e)` | `f :: (fn(x : T) -> R)(e);` |
| internal `(define (g x) …)` | module-level `fn` taking the frame's values as parameters, or a closure `g := Impl(Fn(...) -> R)(…)` |
| `(lambda (x) e)` | `x => e` (captures by value; `{ &x }` / `{ &mut x }` to capture a reference) |
| `(define x e)` / `(set! x v)` | `mut(x) := e;` / `x = v;` |
| `(if c a b)` | `if(c, a, b)` or `cond(c => a, true => b)` |
| tail recursion | `while(...)` for a constant-stack process; `recur(...)` for a bounded-depth self-call |
| procedure argument | `Impl(Fn(...) -> ...)`, by `&` when called more than once |
| a procedure that may differ per arm | `Rc(Dyn(Fn(...) -> ...))` |
