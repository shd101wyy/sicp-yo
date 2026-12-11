# Chapter 2 — Building Abstractions with Data

> Following the structure of SICP and of the SICP JS adaptation. Every program
> is a real `.yo` file under `book/examples/chapter-02/`, and every output
> quoted here is checked by CI.

Chapter 1 built abstractions out of procedures. This chapter builds them out
of **data**: a compound value, a way to build it, a way to take it apart, and
the discipline of writing everything else against that interface.

## 2.1 Introduction to Data Abstraction

### 2.1.1 Example: Arithmetic Operations for Rational Numbers

A rational number is a numerator and a denominator. The abstraction is three
functions — build one, read the numerator, read the denominator — and the
point of the exercise is that `add_rat`, `sub_rat`, `mul_rat` and `div_rat`
can be written *without knowing how the rational is represented*.

<<< ../../examples/chapter-02/01-rational.yo#make-rat

<<< ../../examples/chapter-02/01-rational.yo#add-rat

The output of the example:

```text
1/2
1/6
1/2
2/1
-1/3
```

Two design decisions are visible in `make_rat` and worth stating:

- **It reduces to lowest terms at construction.** The book's `make-rat` does
  not, and §2.1.1 uses that as the lesson: only once `make-rat` reduces do
  two equal rationals have equal representations. Here the reduction is in the
  constructor, so `equal_rat` can be a cross-multiplication and a value is
  canonical.
- **A zero denominator traps at construction** (`assert`), not at the later
  division. Yo has no exception to throw (`docs/en-US/CAPABILITIES.md`: a
  failure is a `Result`), and threading a `Result` through every arithmetic
  call would change what the chapter teaches. The book's programs assume a
  valid denominator; the assertion says so where it can be checked.

The **representation is a struct**, but the operations only use `numer` and
`denom`. Exercise 2.2's "change the representation" is therefore a change to
two lines: make `Rational` a different type and rewrite `numer`/`denom`.

### 2.1.2 Abstraction Barriers

| Layer | What it knows |
| --- | --- |
| programs that use rationals | `make_rat`, `add_rat`, … |
| `add_rat`, `equal_rat`, … | `numer`, `denom` |
| `numer`, `denom` | `Rational` is a struct of two `i64` |

Yo does not enforce the barrier — a struct's fields are public within the
module — but a field named `_numer` is private to the module and its
same-directory siblings (E0405), which is exactly the barrier when the
representation must be hidden from another package.

### 2.1.3 What Is Meant by Data?

The book's answer: data is whatever satisfies the selector/constructor
contract. Yo's answer is the same one, written in types: a `Rational` is a
value with those two selectors, and the struct is one way to provide them.

## 2.2 Hierarchical Data and the Closure Property

### 2.2.1 Representing Sequences

`cons` builds a pair out of *anything*, including other pairs — that is the
closure property, and it is what makes lists possible.

<<< ../../examples/chapter-02/02-pairs.yo#datum

The Yo spelling needs three decisions:

1. **The recursion is in a type.** A `Datum` is `Nil`, a number, or a pair.
   Scheme's untyped `cons` accepts anything; a typed language says what
   "anything" is, once.
2. **A pair is one `Rc` to one tuple.** This is not an arbitrary choice — see
   §2.3.1 below. One allocation per pair is what makes identity comparison
   meaningful.
3. **`Datum` is `Clone`.** Cloning copies the *handles*, so two lists can share
   a tail, which is exactly Scheme's sharing.

<<< ../../examples/chapter-02/02-pairs.yo#list

The example program's output:

```text
(1 2 3)
3
2
(10 20 30 4)
30
false
true
```

`list` builds from the far end because `cons` prepends: the loop walks the
`ArrayList` backwards, so `(cons 1 (cons 2 (cons 3 nil)))` comes out in order.
`length` and `list_ref` are the two recursive readers, and `list_ref` shows the
chapter's cost model: reaching element *n* walks *n* pairs.

### 2.2.2 Hierarchical Structures

`(cons (list 1 2) (list 3 4))` is a tree, and the printed form `((1 2) 3 4)`
is what `show` produces when it recurses into the `car`. Exercise 2.24–2.26
ask for `count-leaves` and the tree walks; the `Datum` type above is enough for
all of them.

### 2.2.3 Sequences as Conventional Interfaces

`map`, `filter`, `accumulate` and `enumerate` are the chapter's vocabulary.
In Yo, `map` over a `Datum` list takes the procedure as `&Impl(Fn(...))`
(§1.3's rule: a move-only closure that is called per element must be lent):

```yo ignore
map_datum :: (fn(f : &Impl(Fn(d : &Datum) -> Datum), xs : &Datum) -> Datum)(
  match(
    xs,
    .Nil => Datum.Nil,
    .Cons(p) => cons(&f(&p.*.*.0), &map_datum(f, &p.*.*.1)),
    num => num.clone()
  )
);
```

Exercise 2.33's `accumulate` is a `fold`; `std`'s iterators (`fold`,
`filter`, `map`) are the production version, and §2.2.3 is worth doing twice:
once over `Datum`, once over `ArrayList`.

### 2.2.4 Example: A Picture Language

The book's picture language is about *combining* closures that transform
points. The Yo version is a struct of functions:

```yo ignore
Painter :: struct(transform : Rc(Dyn(Fn(frame : &Frame) -> unit)), …);
```

`Dyn(Fn(...))` is needed here because `segments`, `beside` and `below` all
store a procedure chosen at run time — the static-dispatch limitation from
§1.3.4. That is the right trade: pictures are built once and drawn many times,
so one indirect call per painter is invisible.

## 2.3 Symbolic Data

### 2.3.1 Example: Symbolic Differentiation

An expression is a tree of numbers, variables, sums and products. The
differentiator is a `match` on the constructor:

<<< ../../examples/chapter-02/03-symbolic.yo#expr

<<< ../../examples/chapter-02/03-symbolic.yo#deriv

Its output, in the book's prefix notation, unsimplified:

```text
0
1
(+ 1 0)
(+ (* y 1) (* 0 x))
(+ (* x 1) (* 1 x))
```

Two things to notice. The rule is written in the book's **order** —
`(+ (* (multiplier e) (d (multiplicand e))) (* (d (multiplier e)) (multiplicand e)))`
— so the printed form matches SICP's. And `deriv` is *unsimplified*: `d(x·x)`
prints `(+ (* x 1) (* 1 x))`, not `2x`, because §2.3.2's simplification pass is
a separate exercise (2.56–2.58).

### 2.3.2 Example: Symbolic Sets

We built three set representations (`src/chapter-02/sets.yo`): an unordered
list, an ordered list, and a binary search tree. The point is the **cost
table**:

| Representation | `adjoin` | `member` | Notes |
| --- | --- | --- | --- |
| unordered list | `O(n)` | `O(n)` | the book's first version |
| ordered list | `O(n)` | `O(n)` worst, early exit | a sorted list is a degenerate tree |
| binary search tree | `O(log n)` balanced | `O(log n)` balanced | `O(n)` if inserted sorted |
| `HashSet` (`std`) | `O(1)` expected | `O(1)` expected | what real code uses |

The tree is the interesting one: `tree_adjoin` rebuilds the spine on the way
down, so it is a *functional* insert, and `tree_to_list`'s in-order walk
returns the values sorted. A tree built by inserting `1, 2, 3, …` in order is
a linked list — exercise 2.63–2.65's warning, which balancing fixes.

### 2.3.3 Example: Huffman Encoding Trees

The book's Huffman exercise needs a priority queue keyed by symbol frequency;
`std/collections/priority-queue` has one, and the tree is the same `Tree`
shape as above with `Leaf`/`Branch` variants. Exercises 2.67–2.72.

## 2.4 Multiple Representations for Abstract Data

### 2.4.1 Representations for Complex Numbers

Rectangular and polar representations of a complex number are the canonical
example of *two representations behind one interface*. Yo's answer is an enum
that holds both, with the selectors converting on demand:

```yo ignore
Complex :: enum(
  Rectangular(real : f64, imag : f64),
  Polar(magnitude : f64, angle : f64)
);
```

`real_part` and `imag_part` are `match`es that compute the other form when
needed. That is §2.4.1's "generic selectors" without the tag dispatch.

### 2.4.2 Tagged Data

A tag in Yo is a constructor: `.Sum`, `.Product`, `.Num`, `.Var`. `match`
checks that every tag is handled (E0607) and that no arm is unreachable
(E0608) — the two checks the book does by hand in `cond` chains.

### 2.4.3 Data-Directed Programming and Additivity

The book's `(put 'deriv '+)` table exists to make a system **additive**: a new
operator is a new entry, not an edit to a `cond`. Yo's `match` is not additive
— adding a constructor means editing every exhaustive `match`. The table is
still expressible (`Table` in `src/chapter-02/symbolic.yo`), and it is the
right design when the operators are discovered at run time:

```yo ignore
Table :: struct(entries : HashMap(String, Rc(Dyn(Fn(e : &Expr, var : &str) -> Expr))));
```

The handler type is `Rc(Dyn(Fn(...)))`, not `Impl(Fn(...))`, because a table
holds many different handlers and `Impl` is one concrete type (§1.3.4).

**This is the chapter's deepest Yo lesson.** The book uses a dispatch table
because Scheme's `cond` on symbols cannot be checked. Yo's `match` *can* be
checked, so the additive design is a cost, not a default: use a table when new
cases arrive at run time, and an enum when they arrive at review time.

## 2.5 Systems with Generic Operations

Generic arithmetic over a tower of types (`integer`, `rational`, `real`,
`complex`) is §2.5's project. Yo's numeric tower is `i64`/`f64` only, so the
tower is the book's own `Datum` plus an explicit conversion rule:

```yo ignore
Number :: enum(Int(value : i64), Rat(value : Rational), Real(value : f64));
coerce :: (fn(n : &Number, to : Type) -> Number)( … );
```

Exercise 2.79–2.87's `equ?`, `=zero?`, `raise`, `project` and `apply-generic`
all live in one enum and one `match`. The coercion table is a `HashMap` of
`(from, to) -> Rc(Dyn(Fn(&Number) -> Number))`, the same shape as §2.4.3.

---

## Exercises

- **2.1–2.16** — rationals, including the sign convention (2.1), the
  `make-rat` reduction variants (2.2–2.3), and interval arithmetic (2.7–2.16).
- **2.17–2.23** — lists: `last-pair`, `reverse`, the `same-parity` filter,
  and exercise 2.18's `reverse` written with an accumulator.
- **2.24–2.32** — trees: `count-leaves`, the `Datum` tree walks, and
  exercise 2.30's `square-tree` in both direct and `map` styles.
- **2.33–2.43** — sequences as conventional interfaces: `accumulate`,
  `filter`, `enumerate`, `flatmap`, and the eight-queens puzzle (2.42–2.43),
  which is `O(n!)` and a good place to watch a tree-recursive process.
- **2.44–2.52** — the picture language; needs `Dyn(Fn(...))` for the painters.
- **2.53–2.58** — symbolic differentiation: `deriv` with exponentiation
  (2.56), `make-sum`/`make-product` simplification (2.57), and the
  term-ordering question (2.58).
- **2.59–2.66** — sets and Huffman trees.
- **2.67–2.72** — the Huffman decoder and encoder.
- **2.73–2.76** — data-directed differentiation and the table's additivity.
- **2.77–2.87** — generic arithmetic: `equ?`, `=zero?`, `raise`, `project`,
  and the coercion table.

---

## Yo notes for this chapter

| SICP / SICP JS | Yo |
| --- | --- |
| `(cons a b)` | `Datum.Cons(pair : Rc.new((a.clone(), b.clone())))` — one `Rc` per pair |
| `(car p)` / `(cdr p)` | `match(d, .Cons(p) => p.*.*.0.clone(), …)` — two derefs through `&Datum` |
| `(list 1 2 3)` | `list(&ArrayList(Datum))`, or `Datum.Num(...)` values built by hand |
| `(eq? a b)` | `same_pair`: `Rc.downgrade` both, then `Weak.ptr_eq` (no `Rc.ptr_eq` yet) |
| `(define (f …) …)` with internal helpers | module-level `fn`s, or closures bound with `:=` (§1.1.7) |
| a `cond` on symbols (tags) | `match` on the enum; E0607/E0608 check it |
| a dispatch table (`put`/`get`) | `HashMap(String, Rc(Dyn(Fn(...))))` — `Dyn` because the table holds many handlers |
| an operation that may be a different procedure per tag | `Rc(Dyn(Fn(...)))`; `Impl(Fn(...))` is one concrete type |
| `set!` on a pair field | a mutable pair is `Rc(RefCell(...))` (§3.3) |
| `(set-car! p v)` | `p.*.*.0` on a `&mut` scrutinee, or `RefCell` (§3.3) |
