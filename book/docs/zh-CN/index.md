# SICP in Yo（中文版）

*Structure and Interpretation of Computer Programs*（《计算机程序的构造和解释》）
教的是如何思考计算，而不是某一门语言。本版保留原书的章节、节与习题编号，并把
每一个程序用 **Yo** 写出来——一门编译为可读 C11 代码的静态类型语言。

本版的结构参照 [SICP JS](https://sicp.sourceacademy.org/) 改编版：JavaScript
比 Scheme 更接近 Yo，两者都是静态定型的、以表达式为主的语言，都没有 Lisp
reader。凡是 SICP JS 必须做出翻译决定的地方，本书为 Yo 做出对应的决定，并在
正文中说明。正文是原创的；SICP 的作者（Abelson 与 Sussman）和 SICP JS 的
作者（Henz 与 Wrigstad）作为素材来源予以署名。

## 为什么用 Yo

- **所有权是显式的。** 每个值只有一个所有者；共享用 `Rc`/`Arc`；借用是
  `&T`。SICP 的 `set!`、可变序对与流，各自都有精确、可讲解的写法（§3）。
- **没有运算符优先级。** 相邻的不同运算符必须加括号——这是把替换模型的纪律
  变成强制。
- **编译为 C11。** 你可以读到程序变成了什么。
- **只有一种出口。** 失败是 `Result`；处理器是值。§4 的求值器不需要异常。

## 如何阅读

正文里每个程序都是 [`book/examples/`](https://github.com/shd101wyy/sicp-yo/tree/main/book/examples)
下的真实文件，正文引用的每一行输出都由 CI 校验。章节里嵌入的代码是按区域从
这些文件中抽取的，而不是重抄的，所以正文不会与程序脱节。

## 本书坦然说明的一个限制

SICP 依赖 Scheme 的尾调用规则。Yo 不保证尾调用消除，所以迭代*计算*写成
`while` 循环；本书在第一次需要说明的地方（§1.2.1）就说清楚了。这不是打了
折扣的 SICP：这是同一本书，只是面向一门值有所有者的语言。

## 章节

- [第一章 —— 用过程构建抽象](/zh-CN/chapter-01)
- [第二章 —— 用数据构建抽象](/zh-CN/chapter-02)
- [第三章 —— 模块化、对象与状态](/zh-CN/chapter-03)
- [第四章 —— 元语言抽象](/zh-CN/chapter-04)
- [第五章 —— 寄存器机器上的计算](/zh-CN/chapter-05)

## 本地构建

```bash
npm install
npm run docs:dev      # http://localhost:5173
npm run docs:build    # 静态站点输出到 book/.vitepress/dist
python3 scripts/check-book-examples.py   # 编译并运行每个示例
```
