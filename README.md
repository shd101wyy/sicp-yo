# sicp-yo

A project written in Yo programming language.

## Project layout

| Path | What it is |
| ---- | ---------- |
| `yo.toml` | The package manifest — name, version, `[modules]` (what importers get) and `[dependencies]`. |
| `yo.lock` | Written by `yo install`. Commit it. |
| `build.yo` | The build definition: artifacts and steps, written in Yo. |
| `src/main.yo` | The executable's entry point. |
| `src/lib.yo` | The library root. Importers get it under the package name, through the `[modules] default` entry — which is how `tests/lib.test.yo` imports it. |
| `tests/*.test.yo` | Tests. `yo build test` runs every file in `tests/`. |

## Build

```bash
yo build
```

## Run

```bash
yo build run
```

## Test

```bash
yo build test
```

## Documentation

```bash
yo build doc
```

## Dependencies

Dependencies are declared in `yo.toml` and resolved by Yo's own package manager:

```bash
yo add user/repo       # latest release tag, recorded as a semver range
yo add user/repo@^1.2  # an explicit range
yo add ./path          # a local path dependency
yo remove name
yo install             # fetch what yo.toml declares, write yo.lock
```

`yo build` fetches for you. The other commands — `yo check`, `yo test`,
`yo compile`, `yo doc` — resolve imports but never fetch, so run `yo install`
once after cloning.
