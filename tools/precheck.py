#!/usr/bin/env python3
"""A list for the dev to answer in the check-in note, from the lines a branch adds (docs/testing.md, "Before a check-in").

    python3 -I tools/precheck.py [base] [--head REV]

base defaults to origin/main, head to HEAD; the diff is from their merge base. It warns and never blocks (exit 0).

1. Comments: an added `//` comment in src/ that is no trace. A trace is an address (0x and 3 or more hex digits), a
   +0xN or +N offset (no space after the +), a range of hex numbers (0x04-0x0f, 0x04..0x0f, 0x04 to 0x0f), a comment
   that is only a hex number (a table's index), a FIX ( marker, or a size: `0xN bytes` or `N bytes` with at most
   four other words in the comment (`// SoundBite (0x18 bytes).`, `// ---- BaseObject: 0x14 bytes.`; the words
   around a size in a longer comment are prose and flagged). A comment block is judged whole: a wrapped line after
   a trace line is part of it.
2. Absence claims: an added line in src/, docs/ or tests/ with never, can't, cannot, unreachable, nothing
   reads/sets/checks/calls, elsewhere, no mission or not in play. Cite the asm address behind each, or drop it.
3. Hooks: each xxxHooks.name the added src lines use, with what its declaring comment says it stands for, whether
   that is ported on the head (then the hook should go) and whether anything in src/ assigns it. The comment names
   its target in one of four ways (docs/testing.md): `stands for Name 0xADDR` (a function: ported when a function at
   that address is), `reads Global 0xADDR +0xN` (data: ported when the global is declared with `// 0xADDR`) or
   `reads Class +0xN` (a field: ported when the class declares it with `// +0xN`), `inline in 0xADDR` (part of a
   function: never ported) and `FIX (A)` (outside the game: no target). A comment with none of the words has its
   addresses taken as functions.
"""
import re
import subprocess
import sys

ADDRESS = re.compile(r'0x[0-9a-fA-F]{3,}|\+0x[0-9a-fA-F]+|FIX \(')
OFFSET = re.compile(r'(?<![\w+])\+\d+(?![\w.])')
HEX = r'0x[0-9a-fA-F]+'
RANGE = re.compile(HEX + r'\s*(?:-|\.\.|to)\s*' + HEX)
INDEX = re.compile(r'\s*' + HEX + r'\s*')
SIZE = re.compile(r'\b(?:' + HEX + r'|\d+) bytes\b')
SIZE_WORDS = 4
CLAIM = re.compile(r"\b(never|can't|can’t|cannot|unreachable|elsewhere|no mission|not in play|"
                   r"nothing (reads|sets|checks|calls))\b", re.I)
HOOK_USE = re.compile(r'\b(\w+Hooks)\.(\w+)\b')
TARGET_WORDS = re.compile(r'\b(stands for|reads|inline in)\b|FIX \(A\)')
ADDR8 = re.compile(r'0x([0-9a-fA-F]{6,8})\b')
FIELD = re.compile(r'\b([A-Z]\w+)\s+\+0x([0-9a-fA-F]+)\b')


def is_trace(comment):
    """Whether a comment's text traces the original: an address, an offset, a range, an index, FIX or a size."""
    if ADDRESS.search(comment) or OFFSET.search(comment) or RANGE.search(comment) or INDEX.fullmatch(comment):
        return True
    size = SIZE.search(comment)
    if size:
        rest = comment[:size.start()] + ' ' + comment[size.end():]
        return len(re.findall(r'[A-Za-z_][\w:]*', rest)) <= SIZE_WORDS
    return False


def git(*args, cwd=None):
    r = subprocess.run(['git', *args], capture_output=True, text=True, cwd=cwd)
    return r.stdout


def added_lines(base, head, cwd):
    """(path, line number, text) of each line the head adds to the merge base's files."""
    merge_base = git('merge-base', base, head, cwd=cwd).strip() or base
    out, path, line = [], None, 0
    for text in git('diff', '-U0', '--no-color', merge_base, head, '--', 'src', 'docs', 'tests', cwd=cwd).splitlines():
        if text.startswith('+++ '):
            path = text[6:] if text.startswith('+++ b/') else None
        elif text.startswith('@@'):
            m = re.search(r'\+(\d+)', text)
            line = int(m.group(1)) - 1 if m else 0
        elif text.startswith('+') and path:
            line += 1
            out.append((path, line, text[1:]))
    return out


def comment_of(text):
    """The text after a // that is a comment (not inside a string, not a URL), or None."""
    in_string = False
    i = 0
    while i < len(text) - 1:
        c = text[i]
        if c == '\\' and in_string:
            i += 2
            continue
        if c == '"':
            in_string = not in_string
        elif not in_string and text[i:i + 2] == '//' and text[i - 1:i] != ':':
            return text[i + 2:]
        i += 1
    return None


def comments(added):
    """Added comments of src/ that no address, offset or FIX marker covers: whole blocks of comment-only lines."""
    found, block, block_ok = [], [], False
    previous = None

    def flush():
        nonlocal block, block_ok
        if block and not block_ok:
            found.extend(block)
        block, block_ok = [], False
    for path, line, text in added:
        if not path.startswith('src/'):
            flush()
            previous = None
            continue
        comment = comment_of(text)
        only = comment is not None and text.strip().startswith('//')
        if only and previous == (path, line - 1):
            pass
        else:
            flush()
        if comment is None:
            previous = None
            continue
        if only:
            block.append((path, line, text.strip()))
            block_ok = block_ok or is_trace(comment)
            previous = (path, line)
        else:  # a trailing comment stands alone
            previous = None
            if not is_trace(comment):
                found.append((path, line, text.strip()))
    flush()
    return found


def claims(added):
    return [(p, n, t.strip()) for p, n, t in added if CLAIM.search(t)]


def classify(text, head, cwd):
    """(kind, addresses, ported addresses) of a hook's declaring comment: what it stands for, reads, is inline in, or
    FIX (A) (see the module's item 3)."""
    marks = list(TARGET_WORDS.finditer(text))
    if not marks:  # an old comment: every address is a function
        kinds = [('stands for', int(a, 16), None) for a in ADDR8.findall(text)]
    else:
        kinds = []
        for i, m in enumerate(marks):
            segment = text[m.end():marks[i + 1].start() if i + 1 < len(marks) else len(text)]
            word = m.group(0)
            if word.startswith('FIX'):
                kinds.append(('FIX (A)', 0, None))
            elif word == 'inline in':
                kinds += [('inline in', int(a, 16), None) for a in ADDR8.findall(segment)]
            elif word == 'reads':
                found = [('reads', int(a, 16), None) for a in ADDR8.findall(segment)]
                kinds += found or [('reads', 0, (f, o)) for f, o in FIELD.findall(segment)]
            else:
                kinds += [('stands for', int(a, 16), None) for a in ADDR8.findall(segment)] or [('stands for', 0, None)]
    ported, targets = [], []
    for kind, a, field in kinds:
        targets.append(f'0x{a:08x}' if a else f'{field[0]} +0x{field[1]}' if field else '')
        if kind == 'stands for' and a and git('grep', '-n', f'@ 0x{a:08x}', head, '--', 'src', cwd=cwd).strip():
            ported.append(f'0x{a:08x}')
        elif kind == 'reads' and a and git('grep', '-n', '-E', rf';[[:space:]]*//[[:space:]]*0x{a:08x}([^0-9a-fA-F]|$)', head, '--', 'src',
                                          cwd=cwd).strip():
            ported.append(f'0x{a:08x}')
        elif kind == 'reads' and field:
            cls, off = field
            for name in git('grep', '-l', '-E', rf'^[[:space:]]*(class|struct)[[:space:]]+{cls}[^;]*$', head, '--', 'src',
                            cwd=cwd).split():
                body = git('show', name if ':' in name else f'{head}:{name}', cwd=cwd)
                start = re.search(rf'^\s*(class|struct)\s+{cls}\b[^;\n]*(\n[^;\n]*)?\{{', body, re.M)
                if start:
                    end = body.find('\n};', start.end())
                    if re.search(rf'//\s*\+0x{off}\b', body[start.end():end if end > 0 else len(body)]):
                        ported.append(f'{cls} +0x{off}')
                        break
    names = sorted({k for k, _, _ in kinds})
    return ('/'.join(names) or 'none', [t for t in targets if t], ported)


def hooks(added, head, cwd):
    uses = {}
    for path, line, text in added:
        if not path.startswith('src/'):
            continue
        for m in HOOK_USE.finditer(text):
            uses.setdefault((m.group(1), m.group(2)), (path, line))
    rows = []
    for (owner, name), (path, line) in sorted(uses.items()):
        addresses = []
        where, number = '', 0
        extern = git('grep', '-h', 'extern', head, '--', 'src', cwd=cwd)
        m = re.search(r'extern\s+(\w+)\s+' + owner + r'\b', extern)
        for hit in git('grep', '-n', '-E', r'\(\*' + name + r'\)', head, '--', 'src', cwd=cwd).splitlines():
            parts = hit.split(':')  # (rev:path:line:text)
            source = git('show', f'{head}:{parts[1]}', cwd=cwd).splitlines()
            start = int(parts[2]) - 1
            while start > 0 and not (m and re.match(r'\s*struct\s+' + m.group(1) + r'\b', source[start])):
                start -= 1
                if int(parts[2]) - start > 400:
                    break
            if m is None or re.match(r'\s*struct\s+' + m.group(1) + r'\b', source[max(start, 0)]):
                where, number = parts[1], int(parts[2])
                break
        text = ''
        if number:
            end = number - 1  # a declaration over several lines carries its comment on the last
            while end + 1 < len(source) and not source[end].split('//')[0].rstrip().endswith(';') and end < number + 4:
                end += 1
            text = source[end] + ' ' if end != number - 1 else ''
            for k in range(number - 1, max(number - 5, 0) - 1, -1):
                line_text = source[k]
                if k != number - 1 and not line_text.strip().startswith('//'):
                    break
                text = line_text + ' ' + text
        kind, addresses, ported = classify(text, head, cwd)
        assigned = git('grep', '-n', '-E', r'[[:alnum:]_]*Hooks\.' + name + r'[[:space:]]*=[^=]', head, '--', 'src', cwd=cwd).strip()
        assigned = assigned.splitlines()[:2]
        if number and not assigned:  # a default member initializer that names a function: set for every instance
            m = re.search(r'\(\*[A-Za-z_0-9]+\)\([^;]*\)\s*=\s*((?:::)?[A-Za-z_][A-Za-z_0-9:]*)\s*;',
                          ' '.join(source[number - 1:end + 1]))
            target = m.group(1) if m else None
            if target and target != 'nullptr':
                assigned = [f'{head}:{where}:{number}:default {target}']
        rows.append((owner, name, path, line, where, addresses, ported, assigned, kind))
    return rows


def main(argv):
    args = [a for a in argv[1:] if not a.startswith('--')]
    head = 'HEAD'
    if '--head' in argv:
        head = argv[argv.index('--head') + 1]
        args = [a for a in args if a != head]
    base = args[0] if args else 'origin/main'
    root = git('rev-parse', '--show-toplevel').strip() or None
    added = added_lines(base, head, root)
    print(f'precheck: {base}...{head}: {len(added)} added lines')
    print('\n1. Comments with no address, offset or FIX marker (traces only; explanations go in docs/):')
    rows = comments(added)
    print('\n'.join(f'  {p}:{n}: {t[:200]}' for p, n, t in rows) or '  none')
    print("\n2. Absence claims (cite the asm address behind each in the check-in, or drop it):")
    rows = claims(added)
    print('\n'.join(f'  {p}:{n}: {t[:200]}' for p, n, t in rows) or '  none')
    print('\n3. Hooks the added src lines use:')
    rows = hooks(added, head, root)
    for owner, name, path, line, where, addresses, ported, assigned, kind in rows:
        shown = ', '.join(addresses) or ('no original function (FIX (A))' if 'FIX' in kind
                                                              else 'a virtual call, no one address' if 'stands' in kind
                                                              else 'no address in its comment')
        print(f'  {owner}.{name} (used at {path}:{line}; declared {where or "?"}): {kind} {shown}')
        print('    ported on the head: ' + (', '.join(ported) + ' (the hook should go)' if ported
                                           else 'no'))
        print('    set in src/: ' + (assigned[0].split(':')[1] + (' (' + assigned[0].split(':', 3)[3] + ')' if 'default' in assigned[0] else '') +
                                      (' ...' if len(assigned) > 1 else '') if assigned
                                      else 'nothing sets it'))
    if not rows:
        print('  none')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
