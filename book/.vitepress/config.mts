import { defineConfig } from 'vitepress'
import { readFileSync } from 'node:fs'
import { fileURLToPath } from 'node:url'

// The Yo TextMate grammar is the editor extension's, copied here verbatim so
// the book's ```yo blocks highlight in the browser the way they do in VS Code.
const grammar = JSON.parse(
  readFileSync(fileURLToPath(new URL('./yo.tmLanguage.json', import.meta.url)), 'utf-8')
)

const chapters = [
  { text: 'Chapter 1 — Building Abstractions with Procedures', link: '/chapter-01' },
  { text: 'Chapter 2 — Building Abstractions with Data', link: '/chapter-02' },
  { text: 'Chapter 3 — Modularity, Objects, and State', link: '/chapter-03' },
  { text: 'Chapter 4 — Metalinguistic Abstraction', link: '/chapter-04' },
  { text: 'Chapter 5 — Computing with Register Machines', link: '/chapter-05' },
]

const zhChapters = [
  { text: '第一章 —— 用过程构建抽象', link: '/zh-CN/chapter-01' },
  { text: '第二章 —— 用数据构建抽象', link: '/zh-CN/chapter-02' },
  { text: '第三章 —— 模块化、对象与状态', link: '/zh-CN/chapter-03' },
  { text: '第四章 —— 元语言抽象', link: '/zh-CN/chapter-04' },
  { text: '第五章 —— 寄存器机器上的计算', link: '/zh-CN/chapter-05' },
]

export default defineConfig({
  title: 'SICP in Yo',
  description: 'Structure and Interpretation of Computer Programs, written in the Yo programming language',
  // srcDir is relative to the project root (`book/`), so this is `book/docs`.
  srcDir: 'docs',
  cleanUrls: true,
  lastUpdated: true,

  // `docs/en-US/**` is the site root (`/chapter-01`), `docs/zh-CN/**` its
  // Chinese locale (`/zh-CN/chapter-01`). The two source directories keep the
  // translations side by side; the rewrite is what puts English at `/`.
  rewrites: {
    'en-US/:page*': ':page*',
  },

  markdown: {
    languages: [grammar],
  },

  locales: {
    root: {
      label: 'English',
      lang: 'en-US',
    },
    'zh-CN': {
      label: '中文',
      lang: 'zh-CN',
      title: 'SICP in Yo（中文）',
    },
  },

  themeConfig: {
    search: {
      provider: 'local',
    },
    outline: { level: [2, 3] },

    sidebar: {
      '/': [
        {
          text: 'SICP in Yo',
          items: [
            { text: 'Preface', link: '/' },
          ],
        },
        {
          text: 'Chapters',
          items: chapters,
        },
      ],
      '/zh-CN/': [
        {
          text: 'SICP in Yo',
          items: [
            { text: '前言', link: '/zh-CN/' },
          ],
        },
        {
          text: '章节',
          items: zhChapters,
        },
      ],
    },

    socialLinks: [
      { icon: 'github', link: 'https://github.com/shd101wyy/sicp-yo' },
    ],
  },
})
