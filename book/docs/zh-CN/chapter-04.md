# 第四章 —— 元语言抽象

> 结构与 SICP 及 SICP JS 改编版一致。求值器是 `book/examples/chapter-04/`
> 下的真实程序，正文引用的每一行输出都由 CI 校验。

第三章给程序加入了状态。本章给它们一门**语言**：一个用 Yo 写成的小型 Scheme
解释器，它能求值第一章教你手写的那些程序。这是本书的核心，也是检验 Yo 能否
表达 SICP 思想的最好方式。

## 4.1 元循环求值器

求值器的形状是 SICP 的：一个 `Value` 类型、一个由框架组成的环境、`eval` 与
`apply`，以及一张基本过程表。`eval` 按形式分派；`apply` 调用基本过程，或在
新框架里绑定闭包的参数。

### 4.1.1 求值器的核心

<<< ../../examples/chapter-04/01-evaluator.yo#value

<<< ../../examples/chapter-04/01-evaluator.yo#store

有两个 Yo 约束塑造了它，都值得说明，因为它们是本版自己的设计决定：

**1. 互递归的类型定义会被拒绝。** 在 Scheme 里，`Value` 装着闭包，闭包装着
框架，框架又装着 `Value`。Yo 在类型检查阶段把这个环报成"循环定义"。突破口是
把环境变成**框架下标**：闭包保存它被创建时所在框架的*编号*，求值器在
`Store` 里按这个编号查找。环境仍然是一串框架——只是这串框架是
`Vec(Frame)`，而链节是数字。

**2. 过程是数据，不是宿主闭包。** §4.1.4 的课程是：求值器应当对自己的过程
表示做抽象。Yo 把这一点变成了强制：`Prim` 是宿主函数表里的一个**下标**，
所以被解释语言的 `Value` 里没有任何 Yo 闭包。这不是权宜之计，而是本章自己的
要点——它意味着一个 `Value` 可以被克隆、存放、比较，而不会拖着一个宿主环境。

### 4.1.2 求值器的构造

<<< ../../examples/chapter-04/01-evaluator.yo#eval

`eval` 是对 `Value` 的一个 `match`：

- 数字、布尔值和基本过程求值为自身；
- 符号沿框架链查找；
- `Cons` 是特殊形式或应用：`if`、`lambda`、`quote`、`define`、`set!`，
  或一次调用；
- 闭包求值为自身。

`is_form` 是一个小辅助函数，因为特殊形式的头部是符号：它问 `v` 是不是符号
`if`、`lambda` 等等。

### 4.1.3 应用过程

<<< ../../examples/chapter-04/01-evaluator.yo#apply

`apply_value` 就是 §4.1.2 的 `apply`：

- `Prim` 用求值后的参数调用 `prim_apply`；
- `Closure` 分配一个子框架、绑定参数，并**在那个框架里**求值函数体——这就是
  §3.2 的环境模型，写成了代码。

参数绑定器同时走过 lambda 表和实参表。`arg_list` 是"按顺序求值实参"，也是
求值器的求值顺序被决定的地方：从左到右，与 Yo 自身一致。

### 4.1.4 求值器的数据抽象

`prim_of` 把一个 `Prim` 下标映射到某个运算，`prim_apply` 执行它。书中的
`apply-primitive-procedure` 调用一个宿主函数；Yo 的则是对枚举做 `match`。
区别很重要：基本过程的集合是**封闭**的，编译器会检查每一个都被处理到。新增
一个基本过程就是新增一个枚举变体和一个分支——这就是 §4.1.4 的"求值器有多大
程度是数据"这个问题在静态方向上的回答。

### 4.1.5 把求值器作为一个程序

示例程序的输出：

```text
42
42
10
25
120
```

按书中的顺序读：

1. `(+ 20 22)` 是 **42**——基本过程的应用。
2. `((lambda (x) (+ x 1)) 41)` 是 **42**——闭包的应用。
3. `(if (< 1 2) 10 20)` 是 **10**——一个特殊形式，由解释器而不是基本过程
   求值。
4. `(define x 5)` 然后 `(* x x)` 是 **25**——改写全局框架。
5. `(define fact (lambda (n) (if (< n 2) 1 (* n (fact (- n 1))))))` 然后
   `(fact 5)` 是 **120**——一个**用被解释语言写的递归程序**，跑在解释器上。

最后这一行是本章的证明。这个解释器不是一个只会算术的玩具：它运行第一章的
程序，用 SICP 教的语法，按 SICP 描述的语义。

### 4.1.6 内部定义

书中的内部定义（§4.1.6）把变量创建在**当前**框架里；Yo 的 `eval_define` 正是
如此。`set!` 沿框架链走，改写最近的绑定，也就是 §4.1.6 的
`set-variable-value!`。

### 4.1.7 把语法分析与执行分开

书中最终的求值器把 `eval` 拆成 `analyze`（返回一个接受环境的函数）与
`execute`。在 Yo 里这是一个自然的重构：

```yo ignore
// analyze 返回一个闭包：接受环境，返回 Value。
Analyzer :: Rc(Dyn(Fn(frame : usize) -> Value));
```

`analyze` 是 §4.1.7 留给读者的习题，而 `Dyn` 句柄是正确的类型：被分析的表达式
是一个*过程*，其行为取决于它来自哪个形式，所以按构造就是动态分派。

## 4.2  Scheme 的变体 —— 惰性求值

书中的惰性求值器延迟实参、在用到时强制它们。Yo 的求值是急切的，所以惰性求值器
就是一个**thunk** 的解释器——正是第三章的 `Promise`：

```yo ignore
LazyValue :: enum(Thunk(compute : Rc(Dyn(Fn() -> Value))), Forced(v : Value));
```

习题的 `force-it` 就是 `Promise` 的 `force`；习题的 `eval-lazy` 就是多了一个
分支的 `eval`。书中的要点——正规序是对求值器的改动，不是对语言的改动——在这里
看得很清楚：同一个 `eval` 结构，只差一个分支。

## 4.3  Scheme 的变体 —— 非确定性计算

`amb` 与回溯是本书**不实现**的唯一构造，原因在计划里已经说明：Yo 没有续延，
而 `amb` 的回溯要从不是选择点持有者的代码处恢复选择点。书中自己的替代方案是
显式的搜索循环：

```yo ignore
// 尝试每一种赋值；第一个通过谓词的就是答案。
solve_queens :: (fn(n : usize) -> Option(ArrayList(usize)));
```

这是教同一个思想的正当方式——SICP 的 Python 版做了同样的选择——习题 4.35–4.49
都按这个方式写。

## 4.4 逻辑程序设计

查询语言是建立在 `Value` 上的解释器：对序对做 `match`/`unify`，以及一个变量
绑定的框架。它几乎完全复用了 §4.1 的机制：

```yo ignore
Binding :: struct(var : String, value : Value);
unify :: (fn(a : &Value, b : &Value, binds : &mut ArrayList(Binding)) -> bool);
```

习题 4.55–4.79。

---

## 习题

- **4.1–4.8** —— 求值器的核心：把 `eval` 与 `apply` 写出来，再扩展
  （`and`、`or`、`let`、`cond`）。
- **4.9–4.16** —— 内部定义、`let*`、`while`，以及"哪些形式是特殊的"。
- **4.17–4.22** —— §4.1.7 的分析过程，以及 scan-out-defines 变换。
- **4.23–4.28** —— 把求值器作为程序：为每个形式写 `analyze`。
- **4.29–4.34** —— 惰性求值：延迟实参并强制它们。
- **4.35–4.49** —— `amb` 与回溯，写成显式搜索。
- **4.50–4.54** —— 查询语言的 `match` 与 `unify`。
- **4.55–4.79** —— 逻辑程序设计：规则、递归，以及 `not` 的问题。

---

## 本章的 Yo 要点

| SICP / SICP JS | Yo |
| --- | --- |
| 装着过程的 `Value` 类型 | `Prim` 是下标；`Closure` 保存框架**下标**（互递归类型会被拒绝） |
| 由框架组成的 `environment` | `Store.frames : ArrayList(Frame)`，每个 `Frame` 有 `parent : Option(usize)` |
| `Value` 里的宿主过程 | 按设计不允许；基本过程表是 `prim_of` + `prim_apply` |
| 在框架里 `(define …)` | `frame_define(&mut s, frame, name, v)` |
| `set!` | 从当前框架沿 `parent` 走，改写最近的绑定 |
| 应用闭包 | `store_child`、`bind_args`，在新框架里 `eval` |
| `(…)` 的 reader | `tokenize` + `read_expr`；游标是一个 `Rc(RefCell(usize))` |
| 被分析的表达式（§4.1.7） | `Rc(Dyn(Fn(frame : usize) -> Value))` |
| 惰性求值的 thunk | 第三章的 `Promise` |
| `amb` | 显式搜索循环；没有续延 |
