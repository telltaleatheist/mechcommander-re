"""run_capped.py with a child that can't be killed: macOS can leave a crashed process stuck exiting, where SIGKILL
does nothing and a wait never returns. The child here is a stand-in object, never a real process: its wait always
times out, and fails the test when it is given no limit. Past the time limit, past the memory cap and interrupted,
main() must return its own code (124, 125, 130) and print the child's pid; and say when the child was exiting (ps
state E) before it was killed. A child that a kill does end must print none of it.

    python3 tests/differential/test_run_capped.py [path of a run_capped.py to check instead of the one beside this]
"""
import contextlib
import importlib.util
import io
import signal
import subprocess
import sys
from pathlib import Path
from types import SimpleNamespace

PATH = Path(sys.argv[1]).resolve() if len(sys.argv) > 1 else Path(__file__).with_name('run_capped.py')
PID = 987654


class NoLimit(Exception):
    pass


class Child:
    pid = PID

    def __init__(self, stuck):
        self.stuck, self.killed, self.waits = stuck, False, []

    def poll(self):
        return -9 if self.killed and not self.stuck else None

    def wait(self, timeout=None):
        self.waits.append(timeout)
        if self.poll() is not None:
            return self.poll()
        if timeout is None:
            raise NoLimit('wait() with no limit on a child that never ends')
        raise subprocess.TimeoutExpired('stand-in', timeout)


def run(stuck, state, flags, interrupt=False):
    """main() on the stand-in: its exit code, what it printed and the child"""
    spec = importlib.util.spec_from_file_location('capped_under_test', PATH)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    child = Child(stuck)

    def killpg(pid, sig):
        assert pid == PID
        child.killed = True

    def rss_kb(pid):
        if interrupt:
            raise KeyboardInterrupt
        return 1024

    m.WINDOWS = False
    m.rss_kb = rss_kb
    m.os = SimpleNamespace(killpg=killpg)
    m.signal = SimpleNamespace(SIGKILL=9, SIGTERM=signal.SIGTERM, signal=lambda *a: None)
    m.subprocess = SimpleNamespace(Popen=lambda *a, **k: child, TimeoutExpired=subprocess.TimeoutExpired,
                                   run=lambda *a, **k: SimpleNamespace(stdout=state + '\n'))
    err, argv = io.StringIO(), sys.argv
    sys.argv = ['run_capped.py', *flags, '--', 'stand-in']
    try:
        with contextlib.redirect_stderr(err):
            code = m.main()
    finally:
        sys.argv = argv
    return code, err.getvalue(), child


def main():
    time_, memory = ['--secs', '0'], ['--mem-gb', '0']
    bad = []
    for name, want, flags, interrupt in (('time', 124, time_, False), ('memory', 125, memory, False),
                                         ('interrupted', 130, [], True)):
        for stuck, state in ((True, 'Ss'), (True, 'UEs'), (False, 'Ss')):
            what = f'{name}, {"stuck" if stuck else "killable"}, ps {state}'
            try:
                code, out, child = run(stuck, state, flags, interrupt)
            except NoLimit as e:
                bad.append(f'{what}: {e}')
                continue
            checks = {
                f'exit {code}, not {want}': code == want,
                'never killed': child.killed,
                'the pid and the reboot': (f'pid {PID} is stuck exiting, needs a reboot' in out) == stuck,
                'exiting before the kill': ('before it was killed' in out) == (state == 'UEs'),
                'no last line': out.rstrip().split('\n')[-1].startswith(f'run_capped: exit {want}, '),
            }
            bad += [f'{what}: {k}\n{out}' for k, ok in checks.items() if not ok]
    for b in bad:
        print('FAIL:', b)
    if not bad:
        print('OK: run_capped.py ends on a child that never does, 9 cases')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
