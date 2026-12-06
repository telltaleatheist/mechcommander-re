"""tools/precheck.py (MC1-151) on a small repository: a base commit with a hook declared, a head commit that adds one
comment with no trace, one that has an address, an absence claim in a document, a use of the hook (whose function the
head also ports) and nothing that sets it. The three lists must name each, and the traced comment not at all.

    python3 tests/differential/test_precheck.py
"""
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PRECHECK = ROOT / 'tools' / 'precheck.py'


def git(repo, *args):
    subprocess.run(['git', '-C', str(repo), '-c', 'user.name=t', '-c', 'user.email=t@example.invalid', *args],
                   check=True, capture_output=True)


def write(repo, name, text):
    path = Path(repo) / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text)


def main():
    with tempfile.TemporaryDirectory() as tmp:
        repo = Path(tmp) / 'repo'
        repo.mkdir()
        git(repo, 'init', '-q', '-b', 'main')
        write(repo, 'src/h.h', 'struct ThingHooks {\n  // Thing::go (0x00601000): the call.\n'
                               '  void (*go)() = nullptr;\n};\nextern ThingHooks thingHooks;\n')
        git(repo, 'add', '-A')
        git(repo, 'commit', '-q', '-m', 'base')
        git(repo, 'checkout', '-q', '-b', 'work')
        write(repo, 'src/a.cpp', '// this explains something with no trace\nint x;\n// MCX.EXE 2.99.7.2601 @ 0x00601000 (Thing::go)\n'
                                 '// a wrapped line of the traced comment\nvoid f() { thingHooks.go(); }\n')
        write(repo, 'docs/x.md', 'This never happens in a mission.\n')
        git(repo, 'add', '-A')
        git(repo, 'commit', '-q', '-m', 'head')
        out = subprocess.run([sys.executable, '-I', str(PRECHECK), 'main', '--head', 'HEAD'], cwd=repo,
                             capture_output=True, text=True).stdout
    expect = ['src/a.cpp:1: // this explains something with no trace', 'docs/x.md:1: This never happens in a mission.',
              'thingHooks.go', '0x00601000', 'ported on the head: 0x00601000 (the hook should go)',
              'nothing sets it']
    missing = [e for e in expect if e not in out]
    if missing:
        print(out)
        raise SystemExit(f'FAIL: precheck did not list {missing}')
    if 'src/a.cpp:3' in out or 'src/a.cpp:4' in out:
        print(out)
        raise SystemExit('FAIL: precheck listed the traced comment block')
    print('ok: precheck lists the comment, the claim and the hook, and not the traced comment')


if __name__ == '__main__':
    main()
