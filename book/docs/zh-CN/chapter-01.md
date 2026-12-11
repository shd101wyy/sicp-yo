# 第一章 —— 用过程构建抽象

> 这是 *Structure and Interpretation of Computer Programs*（Abelson & Sussman，
> 1985/1996）的 Yo 版本。章节结构与习题编号沿用 **SICP JS** 改编版（Henz &
> Wrigstad）——对于一个既不是 Scheme 也不是 Lisp 的语言，它是最贴近的参照。
> 正文是为 Yo 写的：每个程序都是可运行的 `.yo` 文件，正文里引用的每一行输出
> 都由 CI 校验。

## 1.1 程序设计的基本元素

一门强大的语言不是一堆特性的集合，而是三样东西：

1. **基本表达式** —— 语言所处理的最简单实体；
2. **组合的方法** —— 由简单实体构造复合实体；
3. **抽象的方法** —— 给复合实体命名，并把它们当作单元来操作。

在 Yo 里，这三样分别是：字面量与名字、`f(a, b)` 应用与 `(...)` 分组、
以及 `name :: (fn(x : T) -> R)(body)` 定义。

### 1.1.1 表达式

在 Scheme 里，表达式由 REPL 读取并求值。在 Yo 里，表达式要被编译：一个程序
就是一个文件，它最后的动作是导出一个 `main`。

```yo
import("std/math");
{ println } :: import("std/fmt");

main :: (fn() -> unit)({
  println(`${i64(486)}`);
  println(`${f64(2.9).sqrt():.4}`);
});
export(main);
```

输出的第一行是 `486`，第二行是 `1.7029`。`${…}` 是 Yo 的插值形式：它把一个
`Display` 值写进 `String`，冒号后的 `:.4` 是格式说明（保留四位小数）。

> **Scheme → Yo。** `(+ 137 349)` 这样的前缀列表，在 Yo 里写成中缀的
> `(137 + 349)`，括号显式给出。Yo **没有运算符优先级**：相邻的不同运算符必须
> 加括号，否则是解析错误。这正是 SICP 要求的纪律，只是在 Yo 里成为强制。

### 1.1.2 命名与环境

名字在编译期用 `::` 绑定，或在运行期用 `:=` 绑定：

```yo
radius :: i64(10); // 编译期常量
area :: (fn(r : i64) -> f64)((f64(3.14159) * f64(r * r)));
```

`::` 定义的值会被内联，不可修改；`:=` 引入运行期绑定，默认不可变，要写
`mut(...)` 才能重新赋值：

```yo
mut(count) := i64(0);
count = (count + i64(1));
```

这就是 `(define count 0)` 加上 `(set! count (+ count 1))`。§1.1.2 的"环境"
思想也不过如此：名字是一个存放值的位置，只有声明为可变时才能写。

### 1.1.3 组合式的求值

求值 `(a + b) * c`，Yo 先求 `a`、`b`、`c`，应用 `+`，再应用 `*`。这条规则
正是 SICP 的替换模型——只是 Yo 的参数求值顺序固定为从左到右，并且所有操作数
都必须先有类型。

### 1.1.4 复合过程

书中第一个复合过程：

```yo
square :: (fn(x : i64) -> i64)(x * x);

sum_of_squares :: (fn(x : i64, y : i64) -> i64)(
  square(x) + square(y)
);
```

`fn` 的类型要**完整写出**——参数名、参数类型、返回类型——函数体跟在第二对
括号里。拼写是 `name :: (fn(...) -> R)(body);`。没有 `define`，没有单独的
lambda 形式，也没有重载：一个名字，一个过程。

### 1.1.5 过程应用的替换模型

应用过程就是"用实参替换形参，再求值函数体"。Yo 的 `fn` 只有一份代码、一个
对应的 C 函数；*闭包*（`=>`，见 §1.3）才带有环境。替换模型是推理 `fn` 的
方式；§1.3 会展示它在哪里不再是全部。

### 1.1.6 条件表达式与谓词

`cond` 是一个调用，每个分支写作 `条件 => 值`：

```yo
abs_cond :: (fn(x : i64) -> i64)(
  cond((x < i64(0)) => -x, true => x)
);
```

`if(c, then)` 与 `if(c, then, else)` 是两分支、三分支 `cond` 的语法糖。同一个
`cond` 的各分支必须类型一致。

### 1.1.7 实例：用牛顿法求平方根

本节的核心例子，在 Yo 里：

<<< ../../examples/chapter-01/01-sqrt-newton.yo#sqrt-fn

它的输出：

```text
3.000092
1.414216
4.000001
```

有两种写法值得细读。第一种把书中的内部定义写成**模块级辅助函数**，把 `x`
作为参数传进去。第二种把它们写成**闭包**，捕获外层的 `x`：

<<< ../../examples/chapter-01/01-sqrt-newton.yo#sqrt-closure

在语句块里写的 `fn` 定义是编译期条目：它看不见外层函数的参数（这样写是
E0408）。闭包则看得见，所以 `sqrt_closure` 用 `:=` 绑定 `Impl(Fn(...))` 值。

**为什么用 `while` 循环？** 因为 Yo 不保证尾调用消除。书中的 `sqrt-iter`
是尾递归的，在 Scheme 里这意味着常量空间；在 Yo 里，同样的保证来自把循环写
出来，而不是来自递归。§1.2 会详细讨论这一点。

---

## 1.2 过程与它们所产生的计算

*过程*（procedure）是配方的文字；*计算*（process）是配方运行时的行为。两个
过程可以长得很像，却描述截然不同的计算——这就是本节的主题。

### 1.2.1 线性的递归与迭代

<<< ../../examples/chapter-01/02-processes.yo#factorial

<<< ../../examples/chapter-01/02-processes.yo#factorial-iter

`factorial` 在返回途中要记住 `n` 次乘法：它的计算随 `n` 增长。
`factorial_iter` 把答案放在 `product`、计数放在 `counter`：它的计算在栈上
是**常量**的。

两者对 `n = 6` 都输出 `720`，差别不在答案，而在计算的形状。SICP 用替换模型
的待办操作链来显示这个区别。在 Yo 里，你可以通过观察两个函数的栈深度看到
同样的事；实际的差别是 `factorial_iter` 能在循环里数到一百万，而 `factorial`
做不到。

**尾调用。** SICP 依赖 Scheme 的一条规则：尾递归调用不增长栈。Yo 文档说的
相反：**不保证尾调用消除**（Yo 代码树中的 `docs/en-US/FUNCTIONS.md`）。因此
本书用两种写法：

- 凡是正文说"这个计算是迭代的"的地方，写显式的 `while` 循环——这**按构造**
  就是常量栈的；
- 当递归更能表达意图、且深度有界时，用 `recur(a, b, …)`——一种自调用，C
  编译器在调用之后没有待办操作时可以把它变成跳转。

`while` 写法不是对缺失特性的将就。Yo 的所有权模型让 drop 在调用返回*之后*
执行，因此带有活局部变量的尾调用在 C 里本就无法成为尾调用；要给保证，就得
有一个显式形式，并在无法兑现时报错。对本书而言，`while` 是"迭代计算"最
诚实的翻译。

### 1.2.2 树形递归

`fib` 是书中第一个树形递归过程：

<<< ../../examples/chapter-01/02-processes.yo#fib

`fib(10)` 是 `55`；真正有意思的数字是*调用次数*，它是指数级的。SICP 用这个
例子说明：要度量的是计算，而不只是程序。

### 1.2.3 增长的阶

重复乘法的 `expt` 是 `Θ(n)`；逐次平方的 `fast-expt` 是 `Θ(log n)`：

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

这里的递归**深度**是 `O(log n)`，所以即使没有尾调用消除，栈也不成问题：
`n = 10⁹` 时深度只有 30 左右。

### 1.2.4 求幂

上面已经讨论；习题 1.16–1.18 要求写迭代版本，以及用重复加法实现的乘法
（`src/chapter-01/processes.yo` 里的 `fast_mul`）。

### 1.2.5 最大公约数

欧几里得算法：

```yo
gcd :: (fn(a : i64, b : i64) -> i64)(
  cond((b == i64(0)) => a, true => gcd(b, (a % b)))
);
```

`%` 保留被除数的符号（C 的 `remainder`），所以这里 `gcd(-4, 6)` 是 `2`。习题
1.20 正是要读者比较 Scheme 的 `remainder` 与 `modulo`。

### 1.2.6 实例：素数检测

书中两种算法——试除法与 Fermat 检验——都可以直接翻译：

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

Fermat 检验需要模幂运算，也就是每一步取一次 `%` 的 `fast_expt`；那是习题
1.25。

### 1.2.7 实例：`count-change` 程序

<<< ../../examples/chapter-01/02-processes.yo#count-change

`count_change(100, 5)` 是 `292`，也就是书中的答案。这个函数是树形递归的，
对 `amount` 呈指数级；习题 1.11 要求写迭代版本，在 Yo 里就是用 `mut` 局部
变量建一张表。

---

## 1.3 用高阶函数构建抽象

接受过程作为参数的过程，是语言中最强大的抽象。在 Yo 里，过程参数的类型是
`Impl(Fn(x : T) -> R)`：一个具体的闭包类型，命名 `fn` 或 `=>` 字面量都能填入。

### 1.3.1 过程作为参数

<<< ../../examples/chapter-01/03-higher-order.yo#sum

<<< ../../examples/chapter-01/03-higher-order.yo#sum-cubes

`sum_cubes(1, 10)` 是 `3025`——书中的答案。

注意 `term` 与 `next` 上的 `&`。`Impl(Fn(...))` 是**只能移动**的：闭包拥有
自己的捕获，按值传参会在第一次调用时被消耗掉。所以会多次调用其参数的函数
用 `&Impl(Fn(...))` 接收，调用点用 `&` 借出：

```yo ignore
sum_cubes :: (fn(a : i64, b : i64) -> i64)(sum(cube, a, inc, b));
```

`cube` 与 `inc` 是命名的 `fn` 条目，函数名会自动加 `&`；闭包*值*则需要写
`&f`。

### 1.3.2 用 lambda 构造过程

Yo 中对应 `lambda` 的是 `=>` 闭包：

```yo ignore
pi_sum :: (fn(a : f64, b : f64) -> f64)(
  sum_f64(x => (f64(1.0) / (x * (x + f64(2.0)))), a, x => (x + f64(4.0)), b)
);
```

闭包可以显式写出捕获列表。没有捕获列表时，它按值捕获所命名的变量；`{ &x }`
按引用捕获，`{ &mut x }` 独占捕获。`pi_sum(1, 1000)` 乘以 8 是 `3.13959`
——书中对 π 的近似，上界越大越准（习题 1.31）。

### 1.3.3 过程作为一般性的方法

`fixed_point` 与 `average_damp` 给出了求根的不动点方法与牛顿法：

<<< ../../examples/chapter-01/03-higher-order.yo#fixed-point

<<< ../../examples/chapter-01/03-higher-order.yo#newton

`newtons_method` 求得 `x³ - 2` 的根在 `1.259921`，也就是 ∛2。注意
`newton_transform` 返回的闭包按引用捕获 `g`：返回的 `Impl(Fn(...))` 是一个
调用者拥有的值，而按引用捕获 `g` 之所以可行，是因为 `fixed_point` 在整个
搜索过程中都让 `g` 保持存活。

### 1.3.4 过程作为返回值

`compose` 与 `repeated` 是本节的高潮：

```yo
compose :: (
  fn(
    f : &Impl(Fn(x : f64) -> f64),
    g : &Impl(Fn(x : f64) -> f64)
  ) -> Impl(Fn(x : f64) -> f64)
)(x => f(g(x)));
```

有一个值得知道的限制：**`Impl` 是静态分发**，所以 `cond` 的每个返回闭包的
分支必须返回*同一个闭包类型*。两个不同的 `=>` 字面量放在两个分支里，按设计
就是 E0601；当程序需要在运行时于不同闭包之间选择时，类型是
`Rc(Dyn(Fn(x : T) -> R))`（见 §3.1）。习题 1.43 的递归版 `repeated` 会撞上
这一点，还会撞上当前编译器的一个代码生成缺陷（Yo 树中的
`issues/2026-12-11-…`）；本书的版本改用循环：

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

## 习题

书中的习题值得用 Yo 做一遍，理由和在 Scheme 里一样：每一题都重新推导出语言
的某一部分。本章代码已经支持的一个选集：

- **1.1–1.8** —— 替换模型；每题写成 `fn` 并核对打印值。
- **1.9** —— 用 `inc`/`dec` 实现 `+`，递归版与迭代版（迭代版在 Yo 里是
  `while` 循环）。
- **1.10** —— `Ackermann`、`f`、`g`、`h`（`src/chapter-01/processes.yo` 里
  四个都有）。
- **1.11** —— `f(n) = n (n < 3)，否则 f(n-1) + 2f(n-2) + 3f(n-3)`，递归版与
  迭代版；迭代版用三个 `mut` 局部变量。
- **1.12** —— 用递归 `fn` 打印杨辉三角。
- **1.16–1.18** —— 迭代版 `fast-expt`，以及用倍增实现的 `fast_mul`
  （`src/chapter-01/processes.yo`）。
- **1.20** —— `gcd` 与 `remainder` 的运算次数。
- **1.21–1.28** —— 素数检测、`expmod`（习题 1.25 需要带模的 `fast_expt`）、
  Fermat 检验与 Carmichael 数。
- **1.29–1.33** —— Simpson 法则、`product`、`accumulate`、
  `filtered-accumulate`（`src/chapter-01/higher-order.yo` 里的
  `simpson_integral`）。
- **1.34–1.39** —— `fixed-point`、`newton-transform`、`compose`、`repeated`，
  以及 `e` 与 `tan` 的连分数。
- **1.40–1.46** —— 三次方程求解器、`product`、`accumulate`、`smooth`、
  `iterative-improve`。

---

## 本章的 Yo 要点

| SICP / SICP JS | Yo |
| --- | --- |
| `(define (f x) e)` | `f :: (fn(x : T) -> R)(e);` |
| 内部 `(define (g x) …)` | 模块级 `fn`，把外层值作为参数传入；或闭包 `g := Impl(Fn(...) -> R)(…)` |
| `(lambda (x) e)` | `x => e`（按值捕获；`{ &x }` / `{ &mut x }` 捕获引用） |
| `(define x e)` / `(set! x v)` | `mut(x) := e;` / `x = v;` |
| `(if c a b)` | `if(c, a, b)` 或 `cond(c => a, true => b)` |
| 尾递归 | 常量栈的写 `while(...)`；有界深度的自调用写 `recur(...)` |
| 过程参数 | `Impl(Fn(...) -> ...)`，多次调用时用 `&` |
| 各分支可能是不同过程 | `Rc(Dyn(Fn(...) -> ...))` |
