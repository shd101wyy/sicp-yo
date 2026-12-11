# 第二章 —— 用数据构建抽象

> 结构与 SICP 及 SICP JS 改编版一致。每个程序都是 `book/examples/chapter-02/`
> 下的真实 `.yo` 文件，正文引用的每一行输出都由 CI 校验。

第一章用过程构建抽象。本章用**数据**构建抽象：一个复合值、一个构造它的方法、
一个拆开它的方法，以及"其余一切都只对着这个接口写"的纪律。

## 2.1 数据抽象导引

### 2.1.1 实例：有理数算术运算

有理数就是分子与分母。抽象是三个函数——构造一个、读分子、读分母——而练习的
要点在于：`add_rat`、`sub_rat`、`mul_rat`、`div_rat` 可以在*不知道有理数
如何表示*的情况下写出来。

<<< ../../examples/chapter-02/01-rational.yo#make-rat

<<< ../../examples/chapter-02/01-rational.yo#add-rat

示例程序的输出：

```text
1/2
1/6
1/2
2/1
-1/3
```

`make_rat` 里有两个值得说明的设计决定：

- **在构造时约到最简。** 书中的 `make-rat` 不约分，§2.1.1 正是用这一点来讲
  课：只有 `make-rat` 约分之后，两个相等的有理数才有相同的表示。这里把约分
  放在构造器里，于是 `equal_rat` 可以写成交叉相乘，而一个值总是规范形式。
- **分母为零时在构造处中止**（`assert`），而不是等到后面的除法。Yo 没有可
  抛出的异常（`docs/en-US/CAPABILITIES.md`：失败是 `Result`），而让每次算术
  都传 `Result` 会改变本章要教的东西。书中的程序假定分母合法；断言在能检查的
  地方把这一点说出来。

**表示是一个 struct**，但所有运算只用到 `numer` 和 `denom`。因此习题 2.2 的
"换一种表示"只改两行：把 `Rational` 换成另一个类型，重写 `numer`/`denom`。

### 2.1.2 抽象屏障

| 层次 | 它知道什么 |
| --- | --- |
| 使用有理数的程序 | `make_rat`、`add_rat`、…… |
| `add_rat`、`equal_rat`、…… | `numer`、`denom` |
| `numer`、`denom` | `Rational` 是两个 `i64` 的 struct |

Yo 不强制这道屏障——struct 的字段在模块内是公开的——但名字以 `_` 开头的字段
对模块及其同目录兄弟是私有的（E0405），当表示必须对其他包隐藏时，这就是那道
屏障。

### 2.1.3 什么是数据？

书中的答案：数据就是满足选择器/构造器契约的东西。Yo 的答案相同，只是用类型
写出来：`Rational` 就是带有这两个选择器的值，而 struct 是提供它们的一种方式。

## 2.2 层次性数据和闭包性质

### 2.2.1 序列的表示

`cons` 可以由*任何东西*构造出一个序对，包括另一个序对——这就是闭包性质，也
是表之所以可能的原因。

<<< ../../examples/chapter-02/02-pairs.yo#datum

Yo 的写法需要三个决定：

1. **递归在类型里。** `Datum` 是 `Nil`、一个数，或一个序对。Scheme 的无类型
   `cons` 接受任何东西；类型语言要一次性说清"任何东西"是什么。
2. **一个序对是一个 `Rc` 指向一个二元组。** 这不是随意的选择——见下面
   §2.3.1。每个序对一次分配，才让同一性比较有意义。
3. **`Datum` 实现了 `Clone`。** 克隆拷贝的是*句柄*，所以两个表可以共享一段
   尾巴，这正是 Scheme 的共享。

<<< ../../examples/chapter-02/02-pairs.yo#list

示例程序的输出：

```text
(1 2 3)
3
2
(10 20 30 4)
30
false
true
```

`list` 从远端开始构造，因为 `cons` 是前插：循环倒着走 `ArrayList`，于是
`(cons 1 (cons 2 (cons 3 nil)))` 按顺序出现。`length` 与 `list_ref` 是两个
递归的读取者，而 `list_ref` 展示了本章的代价模型：取第 *n* 个元素要走 *n* 个
序对。

### 2.2.2 层次性结构

`(cons (list 1 2) (list 3 4))` 是一棵树，打印形式 `((1 2) 3 4)` 正是 `show`
递归进 `car` 时得到的结果。习题 2.24–2.26 要求写 `count-leaves` 和树的遍历；
上面的 `Datum` 类型足够应付全部。

### 2.2.3 序列作为一种约定的接口

`map`、`filter`、`accumulate`、`enumerate` 是本章的词汇。在 Yo 里，对
`Datum` 表做 `map` 时，过程参数取 `&Impl(Fn(...))`（§1.3 的规则：一个会被
逐元素调用、且只能移动的闭包必须借用）：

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

习题 2.33 的 `accumulate` 就是 `fold`；std 的迭代器（`fold`、`filter`、
`map`）是生产版本，而 §2.2.3 值得做两遍：一遍对着 `Datum`，一遍对着
`ArrayList`。

### 2.2.4 实例：一个图形语言

书中的图形语言讲的是*组合*变换点的闭包。Yo 版本是一个装函数的 struct：

```yo ignore
Painter :: struct(transform : Rc(Dyn(Fn(frame : &Frame) -> unit)), …);
```

这里必须用 `Dyn(Fn(...))`，因为 `segments`、`beside`、`below` 都在运行时
保存一个选定的过程——这正是 §1.3.4 的静态分发限制。这个取舍是对的：图形构造
一次、绘制多次，所以每个 painter 多一次间接调用看不出来。

## 2.3 符号数据

### 2.3.1 实例：符号求导

一个表达式是数、变量、和与积组成的树。求导器就是对构造子做 `match`：

<<< ../../examples/chapter-02/03-symbolic.yo#expr

<<< ../../examples/chapter-02/03-symbolic.yo#deriv

它的输出，用书中的前缀记法，未化简：

```text
0
1
(+ 1 0)
(+ (* y 1) (* 0 x))
(+ (* x 1) (* 1 x))
```

注意两件事。规则按书中的**顺序**写出——
`(+ (* (multiplier e) (d (multiplicand e))) (* (d (multiplier e)) (multiplicand e)))`
——所以打印形式与 SICP 一致。而 `deriv` 是*未化简*的：`d(x·x)` 打印为
`(+ (* x 1) (* 1 x))` 而不是 `2x`，因为 §2.3.2 的化简过程是另一组习题
（2.56–2.58）。

### 2.3.2 实例：符号集合

我们写了三种集合表示（`src/chapter-02/sets.yo`）：无序表、有序表、二叉搜索树。
要点是这张**代价表**：

| 表示 | `adjoin` | `member` | 说明 |
| --- | --- | --- | --- |
| 无序表 | `O(n)` | `O(n)` | 书中的第一个版本 |
| 有序表 | `O(n)` | 最坏 `O(n)`，可提前结束 | 有序表就是退化的树 |
| 二叉搜索树 | 平衡时 `O(log n)` | 平衡时 `O(log n)` | 按序插入则退化为 `O(n)` |
| `HashSet`（std） | 期望 `O(1)` | 期望 `O(1)` | 真实代码用的那个 |

树最有意思：`tree_adjoin` 在向下走时重建路径，所以是*函数式*插入；而
`tree_to_list` 的中序遍历按序返回所有值。按 `1, 2, 3, …` 顺序插入得到的树
就是一条链表——这是习题 2.63–2.65 的警告，平衡可以修正它。

### 2.3.3 实例：Huffman 编码树

书中的 Huffman 习题需要一个按符号频率排序的优先队列；
`std/collections/priority-queue` 有现成的，而树与上面的 `Tree` 同形，只需
`Leaf`/`Branch` 两个变体。习题 2.67–2.72。

## 2.4 抽象数据的多重表示

### 2.4.1 复数的表示

复数的直角坐标与极坐标表示是"一种接口、两种表示"的经典例子。Yo 的答案是
一个同时装下两者的枚举，选择器按需换算：

```yo ignore
Complex :: enum(
  Rectangular(real : f64, imag : f64),
  Polar(magnitude : f64, angle : f64)
);
```

`real_part` 与 `imag_part` 是 `match`，需要时算出另一种形式。这就是
§2.4.1 的"通用选择器"，只是没有标签分发。

### 2.4.2 带标志数据

在 Yo 里，标志就是构造子：`.Sum`、`.Product`、`.Num`、`.Var`。`match` 会检查
每个标志都处理到（E0607），没有永远走不到的分支（E0608）——正好是书中在
`cond` 链里手工检查的两件事。

### 2.4.3 数据导向的程序设计与可加性

书中的 `(put 'deriv '+)` 表是为了让系统**可加**：新运算符是一条新记录，而不是
对 `cond` 的修改。Yo 的 `match` 不可加——新增一个构造子就要修改每一处穷尽的
`match`。表仍然可以表达（`src/chapter-02/symbolic.yo` 里的 `Table`），当运算符
在运行时才发现时，它是正确的设计：

```yo ignore
Table :: struct(entries : HashMap(String, Rc(Dyn(Fn(e : &Expr, var : &str) -> Expr))));
```

处理器类型是 `Rc(Dyn(Fn(...)))` 而不是 `Impl(Fn(...))`，因为一张表装的是许多
不同的处理器，而 `Impl` 只是一种具体类型（§1.3.4）。

**这是本章最深的 Yo 教训。** 书中使用分发表，是因为 Scheme 对符号的 `cond`
无法检查。Yo 的 `match` *可以*检查，所以可加的设计是一种代价，而不是默认：
需要在运行时新增分支时用表，在评审时新增分支时用枚举。

## 2.5 通用型算术系统

在类型塔（`integer`、`rational`、`real`、`complex`）上做通用算术是 §2.5 的
项目。Yo 的数值塔只有 `i64`/`f64`，所以塔就是书中自己的 `Datum` 加上一条显式
的转换规则：

```yo ignore
Number :: enum(Int(value : i64), Rat(value : Rational), Real(value : f64));
coerce :: (fn(n : &Number, to : Type) -> Number)( … );
```

习题 2.79–2.87 的 `equ?`、`=zero?`、`raise`、`project`、`apply-generic` 都
活在一个枚举和一个 `match` 里。转换表是 `(from, to) -> Rc(Dyn(Fn(&Number) -> Number))`
的 `HashMap`，形状与 §2.4.3 相同。

---

## 习题

- **2.1–2.16** —— 有理数，包括符号约定（2.1）、`make-rat` 的各种约分方式
  （2.2–2.3），以及区间算术（2.7–2.16）。
- **2.17–2.23** —— 表：`last-pair`、`reverse`、`same-parity` 过滤器，以及
  用累加器写 `reverse`（习题 2.18）。
- **2.24–2.32** —— 树：`count-leaves`、`Datum` 树的遍历，以及习题 2.30 的
  `square-tree` 的两种写法（直接递归与 `map`）。
- **2.33–2.43** —— 序列作为约定的接口：`accumulate`、`filter`、`enumerate`、
  `flatmap`，以及八皇后问题（2.42–2.43）——它是 `O(n!)` 的，是观察树形递归
  计算的好地方。
- **2.44–2.52** —— 图形语言；painter 需要 `Dyn(Fn(...))`。
- **2.53–2.58** —— 符号求导：带乘方的 `deriv`（2.56）、`make-sum`/
  `make-product` 化简（2.57），以及项排序问题（2.58）。
- **2.59–2.66** —— 集合与 Huffman 树。
- **2.67–2.72** —— Huffman 解码器与编码器。
- **2.73–2.76** —— 数据导向的求导与表的可加性。
- **2.77–2.87** —— 通用算术：`equ?`、`=zero?`、`raise`、`project`，以及
  转换表。

---

## 本章的 Yo 要点

| SICP / SICP JS | Yo |
| --- | --- |
| `(cons a b)` | `Datum.Cons(pair : Rc.new((a.clone(), b.clone())))`——每个序对一个 `Rc` |
| `(car p)` / `(cdr p)` | `match(d, .Cons(p) => p.*.*.0.clone(), …)`——透过 `&Datum` 要两次解引用 |
| `(list 1 2 3)` | `list(&ArrayList(Datum))`，或手工构造 `Datum.Num(...)` |
| `(eq? a b)` | `same_pair`：两边 `Rc.downgrade`，再 `Weak.ptr_eq`（目前没有 `Rc.ptr_eq`） |
| 带内部辅助函数的 `(define (f …) …)` | 模块级 `fn`，或用 `:=` 绑定的闭包（§1.1.7） |
| 对符号（标志）的 `cond` | 对枚举做 `match`；E0607/E0608 会检查 |
| 分发表（`put`/`get`） | `HashMap(String, Rc(Dyn(Fn(...))))`——用 `Dyn` 是因为表装多个处理器 |
| 每个标志可能是不同过程 | `Rc(Dyn(Fn(...)))`；`Impl(Fn(...))` 只是一种具体类型 |
| 对序对字段 `set!` | 可变序对是 `Rc(RefCell(...))`（§3.3） |
| `(set-car! p v)` | 在 `&mut`  scrutinee 上写 `p.*.*.0`，或用 `RefCell`（§3.3） |
