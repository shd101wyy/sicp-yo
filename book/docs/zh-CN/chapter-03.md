# 第三章 —— 模块化、对象与状态

> 结构与 SICP 及 SICP JS 改编版一致。程序都是 `book/examples/chapter-03/`
> 下的真实文件，正文引用的每一行输出都由 CI 校验。

前两章用过程和构造程序。本章加入**时间**：一个会改变的值、一个拥有它的对象，
以及让状态进入一门前两章都没有状态的语言所要付出的代价。

Yo 对 `set!` 的回答是**单元**（cell），`Rc(RefCell(T))`：一个位置，被所有句柄
共享，用 `.with` 读、用 `.with_mut` 写。这个选择不是标准库的偶然——它来自所有
权。以 `&mut` 捕获局部变量的闭包会冻结外层绑定直到闭包消亡（E0910），所以让
两个过程写同一个变量的办法，就是把这个变量做成共享的单元。

## 3.1 赋值和局部状态

### 3.1.1 局部状态变量

<<< ../../examples/chapter-03/01-accounts.yo#cell

`cell_get` 与 `cell_set` 里出现两次 `.*`，因为 `Cell` 是
`Rc(RefCell(i64))` 的类型别名：参数 `&Cell` 是 `&Rc(RefCell(i64))`，
第一个 `.*` 到达 `Rc`，第二个到达 `RefCell`。

### 3.1.2 引进赋值的收益

`make-account` 是本章的核心例子：一个拥有余额、并按消息分发的过程。

<<< ../../examples/chapter-03/01-accounts.yo#account

它的输出：

```text
50
-10
30
30
```

两次取款是 100−50 = 50 和 50−60 = −10：未加保护的账户允许透支，正是书中第一个
版本的行为。例子的要点在于 `balance` 是**共享**的：每次调用都看到上一次调用
的写入，因为每次调用都到达同一个 `RefCell`。

两个账户是两个独立的单元。这就是这里"对象"的意思：状态，加上看得见它的那些
过程。

### 3.1.3 引进赋值的代价

习题 3.1 要求 `make-accumulator`；3.2 加一个计数器；3.3 引入
`make-monitored`。§3.1.3 的**带 `set!` 的累加器**是：

<<< ../../examples/chapter-03/01-accounts.yo#withdraw

四次取款后程序的输出与书中一致：`70`、`40`、`10`，然后是
`Insufficient funds`，余额停在 `10`。

### 3.1.4 再次讨论替换模型

有了赋值，**替换模型就失效了**。如果 `f` 会写一个变量，`(f 5)` 就不能靠把 `5`
代入 `x` 来归约：同一个表达式求值两次有两个值。Yo 把这一点显式化：共享的可变
状态必须写成 `mut` 绑定或单元；书中的"对捕获的局部变量 `set!`"在 Yo 里根本写
不出来——这是模型的诚实，而不是缺陷。

## 3.2 求值的环境模型

### 3.2.1 求值规则

环境是一串框架；变量是框架中的一个位置。Yo 的 `fn` 条目除了参数之外没有环境
（块级 `fn` 不能捕获，§1.1.7）；`=>` 闭包**按值**携带它的捕获。这是一个值得
理解的简化：环境模型说的"闭包是代码加上指向定义框架的指针"，在 Yo 里变成
"闭包是代码，加上它命名的那些值的副本，或那些单元的句柄"。

### 3.2.2 应用规则

像 `sqrt_iter` 这样的递归仍然遵循模型：每次调用有自己的框架，参数是框架中的
位置，框架链就是栈。状态带来的变化是：两个框架可以持有**同一个单元**的句柄。

### 3.2.3 框架作为局部状态的仓库

环境模型中的框架，正是持有 `Rc(RefCell(...))` 字段的 `struct` 所编码的东西。

## 3.3 用可变数据建模

### 3.3.1 可变表结构

书中的 `set-car!`/`set-cdr!` 原地修改一个序对。在 Yo 里，可变序对是每个字段
一个 `Rc(RefCell(...))`，或者一个包住二元组的 `RefCell`。第二章 `Datum` 的
`set-car!` 是：

```yo ignore
// 可变序对：每个字段一个 RefCell。
MPair :: struct(car : Rc(RefCell(i64)), cdr : Rc(RefCell(i64)));

set_car :: (fn(p : &MPair, v : i64) -> unit)({
  p.car.*.*.with_mut(slot => {
    slot.* = v;
  });
});
```

循环表的习题（3.16–3.19）就在这个类型上做。书中关于环的警告也是 Yo 的：除非
在回边上用 `Weak` 打断，`Rc` 的环会泄漏。

### 3.3.2 队列

习题 3.22 的队列是一对可变指针，Yo 版本是两个单元（`src/chapter-03/state.yo`
里的 `Queue`）。真正的队列是带下标的 `std/collections/array-list`，而这个比较
就是本节的课程：书中把队列实现两遍（指针版和 `ArrayList` 版），正是为了说明
接口隐藏了表示。

### 3.3.3 表格

§3.3.3 的二维表格是以二元组为键的 `HashMap`；std 的 map 是生产版本。习题的
要点——表的表示可以是线性表、有序表或树——又是第二章的 `Tree`。

## 3.4 并发：时间是一个本质问题

书中的 `make-serializer` 存在，是因为 Scheme 没有内置同步。Yo 的异步运行时
**每个线程单线程**：一个事件循环拥有全部 I/O，任务不会迁移，函数体不会被抢占。
在这个模型里，函数本身已经是原子的，`make_serializer` 就是恒等：

```yo ignore
make_serializer :: (fn() -> Impl(Fn(f : &Impl(Fn() -> unit)) -> unit))(run_one);
```

因此书中带序列化器的 `make-account` 习题（`(serialized-account balance)`）
写法不变，序列化器什么都不做——而这正是有意思的 Yo 教训：书中手工建立的保证，
在这里是运行时的性质。

### 3.4.1 并发系统中时间的性质

习题 3.38 的三进程交错问题，针对的是一个可抢占的运行时。Yo 的单线程事件循环
把交错整个去掉了；并行运行时（`src/codegen/parallelism/`）是一个独立、显式的
选项，那里用的是 `Arc(Mutex(T))`。

### 3.4.2 控制并发的机制

`std/sync` 的 `Mutex`、`RwLock`、`Atomic*` 属于多线程运行时。本章的*序列化器*
教训——临界区就是一个跑完的过程——在多线程里由 `Mutex.with_lock` 提供。

## 3.5 流

§3.5 是本章最 Yo 化的一节，也是本版与书中形状分道扬镳的地方。

### 3.5.1 流是延迟的表

一个流是一个头部，加上尾部的**承诺**（promise）。

<<< ../../examples/chapter-03/02-streams.yo#stream

<<< ../../examples/chapter-03/02-streams.yo#take

示例程序的输出：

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

`42 42 1` 是那个承诺：`force_counted` 两次返回 42，计数器说计算只执行了
**一次**。`0 1 2 3 4` 是流：`take` 走过 `integers-from` 的五个头部。

**分道之处。** 书中的 `(delay e)` 捕获一个表达式。Yo 不能：一个类型不可以命名
一个返回自身的函数（类型检查阶段是循环定义），所以 `Stream` 字段无法持有
`Fn() -> Rc(Stream)`。因此承诺的 thunk 由**调用者提供**：

```yo ignore
stream_cdr :: (fn(s : &Stream, thunk : &Impl(Fn() -> Rc(Stream))) -> Rc(Stream));
```

`take` 提供它，而 memo 单元保证它最多运行一次。可观察行为就是 §3.5.1 的行为：
尾部在第一次访问时计算，之后不再计算。

还有一个约束塑造了代码：零参数的 `Dyn(Fn() -> unit)` 调用在当前编译器里无法
转译（`issues/2026-12-11-a-zero-argument-dyn-fn-unit-call-does-not-transpile.md`），
所以生成器以 `Rc(Dyn(Fn(n : i64) -> Rc(Stream)))`——带一个参数的 `Dyn`——传递，
而承诺捕获这个句柄。

### 3.5.2 无穷流

`integers_from` 是无穷的，由 `take` 决定看多少。流的惰性使这件事安全：
`take(&source, 5)` 只计算五个结点，不多算；`stream_map_n` 每个元素只算一次。

### 3.5.3 利用流范型

习题 3.54 的 `mul-streams`、3.55 的 `partial-sums`，以及 `stream-map` 家族
（`(+ s1 s2)`）都适合同一个结点类型。§3.5.4 的**隐式流**——用
`(cons-stream 1 (add-streams ones integers))` 定义整数流——正是说明 memo 为何
重要的习题：没有它，`(stream-ref s n)` 是指数级的。

### 3.5.4 流和延迟求值

作为流的 `integral`（习题 3.73）和 §3.5.4 的 `solve`，是书中正规序求值变得
必不可少的地方：构造结点时，尾部不能被求值。Yo 的 `cons_stream` 构造的是一个
*空* memo 单元，所以尾部没有被求值——这就是正规序行为，只是写成了一个单元。

### 3.5.5 函数式程序的模块化和对象的模块化

书中的终章：`make-account` 与同一账户的流形式。这个比较是本章最深的课程，而
Yo 把它讲得很直白——对象是闭包套住单元；流是一个单元，闭包稍后去填它。

---

## 习题

- **3.1–3.8** —— 累加器、`make-monitored`、带密码的 `make-account`，以及
  环境模型的问题。
- **3.9–3.20** —— 环境模型、`set-car!`/`set-cdr!`、环，以及共享问题。
- **3.21–3.23** —— 队列；`src/chapter-03/state.yo` 的 `Queue` 是指针版。
- **3.24–3.27** —— 表格，包括二维表。
- **3.28–3.37** —— 数字电路与约束传播（§3.3.5）；一条 wire 是一个单元加一组
  处理器。
- **3.38–3.49** —— 并发：`make-serializer`、计时测试，以及交换账户的习题。
  Yo 的单线程运行时让 3.38–3.47 "已经串行化"了，值得你自己验证一遍。
- **3.50–3.62** —— 流：`stream-map`、`stream-filter`、`mul-streams`、
  `partial-sums`、隐式整数流，以及 `ln 2` 的交错级数。
- **3.63–3.72** —— 关于 memo 的流习题、作为流的 `sqrt`，以及作为流的
  `integral`。
- **3.73–3.82** —— 延迟求值、`solve`，以及随机的 `rand` 流。

---

## 本章的 Yo 要点

| SICP / SICP JS | Yo |
| --- | --- |
| 对捕获的局部变量 `(set! x v)` | 不能靠捕获写；用单元 `Rc(RefCell(T))`，`c.*.*.with_mut` |
| 共享变量 | 一个 `Rc(RefCell(T))`，克隆进每个闭包 |
| `(define (make-account b) …)` | 返回 `Impl(Fn(m : Message) -> i64)` 的闭包，捕获一个单元 |
| 对符号 `dispatch` | 对 `Message` 枚举做 `match` |
| `(delay e)` | 一个 `Promise`，由调用者的 `&Impl(Fn() -> i64)` 填它的 memo 单元 |
| `(force p)` | `force(&p, &compute)`——计算是参数 |
| `cons-stream` / `stream-cdr` | `cons_stream(head)`、`stream_cdr(&s, &thunk)`——thunk 是参数 |
| 存储的 thunk（`Rc(Dyn(Fn() -> unit))`） | 当前无法转译；改为传递 `Dyn(Fn(x : i64) -> T)` |
| `make-serializer` | 恒等：Yo 的异步运行时每线程单线程 |
| `Mutex`、`Atomic*` | `std/sync`，只用于多线程运行时 |
