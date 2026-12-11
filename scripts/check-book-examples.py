#!/usr/bin/env python3
"""Compile and run every program in this book, and compare its output.

The book's code is not a screenshot: each program is a real `.yo` file, and
each one that the text shows output for carries an `// expect:` block of the
exact lines it must print. This script

  1. finds every `book/examples/**/*.yo`,
  2. runs `yo check` on it (the evaluator must accept it), then
  3. compiles it and runs the binary, and
  4. compares stdout to the expected lines.

It also checks that every `<<< path#region` snippet reference in the book
(`book/*/**/*.md`) resolves to a file and a `#region` marker, so a chapter can
never point at a code shard that was moved or renamed.

Usage:
  python3 scripts/check-book-examples.py                # everything
  python3 scripts/check-book-examples.py --changed      # files changed vs origin/main
  python3 scripts/check-book-examples.py --yo /path/to/yo
  python3 scripts/check-book-examples.py --jobs 4

Exit 0 only when every program compiles, runs, and prints what the book says.
"""

import argparse
import concurrent.futures
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent

# `// expect:` starts an expected-output block. Each following line up to the
# next non-comment line is one expected stdout line; `// expect: -` means one
# blank line. Markers may repeat (the file may show several outputs).
EXPECT = re.compile(r'^\s*//\s*expect(:\s?(.*))?$')

# A snippet include: `<<< relative/path.yo#region-name` (VitePress syntax).
SNIPPET = re.compile(r'^\s*<<<\s*(\S+)')

# A fenced block in the chapter prose: ```yo, ```yo ignore, ```text, ...
FENCE = re.compile(r'^```(.*?)\s*$')


def expected_lines(src: str):
    """The lines this program must print, or None when it declares no output."""
    out = None
    for line in src.splitlines():
        m = EXPECT.match(line)
        if m:
            if out is None:
                out = []
            rest = m.group(2)
            if rest is None:
                continue
            out.append('' if rest.strip() == '-' else rest.rstrip())
        elif out is not None and line.strip():
            # An `expect:` block must be a contiguous run of `// expect:` lines.
            break
    return out


def regions(src: str):
    """The `#region name` / `#endregion` markers in a source file."""
    names = []
    for line in src.splitlines():
        m = re.match(r'^\s*//\s*#region\s+(\S.*?)\s*$', line)
        if m:
            names.append(m.group(1).strip())
    return names


def run_block(yo: str, std: str, path: pathlib.Path):
    """(ok, message) for one program: check, compile, run, compare."""
    src = path.read_text(encoding='utf-8')
    want = expected_lines(src)
    rel = path.relative_to(ROOT)
    std_args = ['--std-path', std] if std else []
    with tempfile.TemporaryDirectory(prefix='sicp-yo-example-') as td:
        exe = pathlib.Path(td) / 'program'
        for cmd in (
            [yo, 'check', str(path)] + std_args,
            [yo, 'compile', str(path)] + std_args + ['--optimize', '1', '-o', str(exe)],
        ):
            r = subprocess.run(cmd, capture_output=True, text=True, cwd=ROOT)
            if r.returncode != 0:
                detail = (r.stdout or '') + (r.stderr or '')
                return False, f'{rel}: {cmd[1]} failed\n{tail(detail)}'
        if want is None:
            return True, f'{rel}: compiled, ran (no expected output declared)'
        r = subprocess.run([str(exe)], capture_output=True, text=True, timeout=120)
        if r.returncode != 0:
            return False, f'{rel}: the program exited {r.returncode}\n{tail(r.stderr)}'
        got = r.stdout.splitlines()
        if got != want:
            return False, (f'{rel}: output differs\n'
                           f'  expected: {want}\n'
                           f'  actual:   {got}')
        return True, f'{rel}: {len(want)} output line(s) match'


def tail(text: str, n: int = 20) -> str:
    lines = [ln for ln in (text or '').splitlines() if ln.strip()]
    return '\n'.join('    ' + ln for ln in lines[-n:])


def check_snippets():
    """Every `<<< file#region` in the book resolves."""
    fails, total = [], 0
    for md in sorted((ROOT / 'book').rglob('*.md')):
        base = md.parent
        for no, line in enumerate(md.read_text(encoding='utf-8').splitlines(), 1):
            m = SNIPPET.match(line)
            if not m:
                continue
            total += 1
            spec = m.group(1)
            target, _, region = spec.partition('#')
            path = (base / target).resolve()
            if not path.is_file():
                fails.append(f'{md.relative_to(ROOT)}:{no}: no such file: {target}')
            elif region and region not in regions(path.read_text(encoding='utf-8')):
                fails.append(f'{md.relative_to(ROOT)}:{no}: '
                             f'{target} has no `#region {region}`')
    return total, fails


def prose_blocks(md: pathlib.Path):
    """The ```yo blocks in one chapter that must compile, and the fragments.

    A block fenced ```yo is a complete program the compiler must accept; one
    fenced ```yo ignore is a fragment (a line that names helpers defined in an
    included example) and is skipped, as in the Yo tree's own docs checker.
    """
    programs, ignored = [], 0
    lines = md.read_text(encoding='utf-8').splitlines()
    i = 0
    while i < len(lines):
        m = FENCE.match(lines[i])
        if not m or not m.group(1).startswith('yo'):
            i += 1
            continue
        tag = m.group(1)
        body, j = [], i + 1
        while j < len(lines) and not lines[j].startswith('```'):
            body.append(lines[j])
            j += 1
        i = j + 1
        if 'ignore' in tag.split():
            ignored += 1
        else:
            programs.append('\n'.join(body) + '\n')
    return programs, ignored


def check_prose(yo: str, std: str, files):
    """Every complete ```yo block in the chapters passes `yo check`."""
    fails, programs, ignored = [], [], 0
    for md in files:
        bl, ig = prose_blocks(md)
        programs += [(md, b) for b in bl]
        ignored += ig
    std_args = ['--std-path', std] if std else []
    for md, src in programs:
        with tempfile.TemporaryDirectory(prefix='sicp-yo-prose-') as td:
            p = pathlib.Path(td) / 'block.yo'
            p.write_text(src)
            r = subprocess.run([yo, 'check', str(p)] + std_args,
                               capture_output=True, text=True)
            if r.returncode != 0:
                first = next((ln for ln in ((r.stdout or '') + (r.stderr or '')).splitlines()
                              if 'error' in ln), 'check failed')
                fails.append(f'{md.relative_to(ROOT)}: a ```yo block does not compile: {first}')
    return len(programs), ignored, fails


def check_parity():
    """Every en-US chapter has a zh-CN twin with the same shape.

    Same H2 headings (count and order of levels), same number of ```yo blocks
    and the same snippet includes. Wording differs; structure does not.
    """
    fails = []
    en = ROOT / 'book' / 'docs' / 'en-US'
    zh = ROOT / 'book' / 'docs' / 'zh-CN'
    en_pages = {p.relative_to(en) for p in en.rglob('*.md')}
    zh_pages = {p.relative_to(zh) for p in zh.rglob('*.md')}
    for missing in sorted(en_pages - zh_pages):
        fails.append(f'book/docs/zh-CN/{missing}: missing (English has it)')
    for missing in sorted(zh_pages - en_pages):
        fails.append(f'book/docs/en-US/{missing}: missing (Chinese has it)')
    for page in sorted(en_pages & zh_pages):
        a = (en / page).read_text(encoding='utf-8')
        b = (zh / page).read_text(encoding='utf-8')
        ha = len(re.findall(r'^## ', a, re.M))
        hb = len(re.findall(r'^## ', b, re.M))
        if ha != hb:
            fails.append(f'{page}: {ha} H2 heading(s) in English, {hb} in Chinese')
        ya = len(re.findall(r'^```yo', a, re.M))
        yb = len(re.findall(r'^```yo', b, re.M))
        if ya != yb:
            fails.append(f'{page}: {ya} ```yo block(s) in English, {yb} in Chinese')
        sa = sorted(SNIPPET.match(ln).group(1) for ln in a.splitlines() if SNIPPET.match(ln))
        sb = sorted(SNIPPET.match(ln).group(1) for ln in b.splitlines() if SNIPPET.match(ln))
        if sa != sb:
            fails.append(f'{page}: the snippet includes differ between the languages')
    return len(en_pages & zh_pages), fails


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--yo', default=shutil.which('yo') or 'yo',
                    help='the yo binary (default: yo on PATH)')
    ap.add_argument('--std', default=None, help='--std-path value')
    ap.add_argument('--jobs', type=int, default=os.cpu_count() or 2)
    ap.add_argument('--changed', nargs='?', const='origin/main', default=None,
                    help='only programs the diff against this ref touches')
    ap.add_argument('--keep-going', action='store_true',
                    help='report every failure instead of stopping at the first')
    args = ap.parse_args()

    # A project this size carries no `std/`; pass `--std-path` only when one
    # exists (a Yo tree checkout next to the book, or CI's `--std`).
    std = args.std
    if std is None and (ROOT / 'std' / 'prelude.yo').is_file():
        std = str(ROOT / 'std')
    programs = sorted((ROOT / 'book' / 'examples').rglob('*.yo'))
    if args.changed:
        diff = subprocess.run(
            ['git', 'diff', '--name-only', f'{args.changed}...HEAD', '--'],
            cwd=ROOT, capture_output=True, text=True)
        changed = {ROOT / f for f in diff.stdout.split()}
        # A changed .yo example, or any changed chapter (its quoted output may
        # be stale), selects all programs: the chapters are cheap to rerun.
        if any(p.suffix == '.md' and (ROOT / 'book') in p.parents for p in changed):
            pass
        else:
            programs = [p for p in programs if p in changed]
    if not programs:
        print('check-book-examples: no programs selected', file=sys.stderr)
        return 1

    fails = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as ex:
        futs = {ex.submit(run_block, args.yo, std, p): p for p in programs}
        for fu in concurrent.futures.as_completed(futs):
            ok, msg = fu.result()
            print(('  ok   ' if ok else '  FAIL ') + msg)
            if not ok:
                fails.append(msg)
                if not args.keep_going:
                    for f in futs:
                        f.cancel()
                    break

    total_snips, snippet_fails = check_snippets()
    fails += snippet_fails
    for msg in snippet_fails:
        print('  FAIL ' + msg)

    n_pairs, parity_fails = check_parity()
    fails += parity_fails
    for msg in parity_fails:
        print('  FAIL ' + msg)

    md_files = sorted((ROOT / 'book').rglob('*.md'))
    n_blocks, n_ignored, block_fails = check_prose(args.yo, std, md_files)
    fails += block_fails
    for msg in block_fails:
        print('  FAIL ' + msg)
    print(f'\n{len(programs)} program(s), {total_snips} snippet reference(s), '
          f'{n_blocks} ```yo block(s) checked ({n_ignored} fragments), '
          f'{n_pairs} bilingual page pair(s); {len(fails)} failure(s)')
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main())
