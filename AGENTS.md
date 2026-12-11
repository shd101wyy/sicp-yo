# AGENTS.md

Guidance for AI coding agents working in this project.

This project is written in [Yo](https://github.com/shd101wyy/Yo) — a
programming language that compiles to readable C11. Build, test, and format
it with the yo toolchain:

```bash
yo context       # the language pack + API index — read this first
yo build run     # build and run the app
yo build test    # run the test suite
yo check ./src   # type-check after every edit
yo verify ./spec --strict   # prove the laws in spec/ (fails on assumed)
yo fmt           # format the source
```
