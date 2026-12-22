#!/usr/bin/env python3
"""Run a test with a memory cap and a wall-clock limit.

    python3 tests/differential/run_capped.py [--mem-gb 4] [--secs 1800] [--log FILE] -- cmd args...

macOS does not enforce `ulimit -v`, so this polls the child's resident size
(ps) twice a second and kills its process group past either limit. With
--log, the size is written every 10 s, to see where a run grows. Exit code:
the child's (128 + N when signal N killed it), or 124 on timeout, 125 over
the memory cap. Ctrl+C, SIGTERM or SIGHUP to the wrapper kill the child's
group too, and anything the child leaves in its group is killed at the end.
A killed child is waited for WAIT_SECS: macOS can leave a crashed process stuck
exiting, where no signal ends it. The wrapper then says so, with its pid, and
exits with the same code (124, 125 or 130).
On Windows (2026-11-29) the child runs in a Job Object: the job's memory is
read for the cap and the peak, and closing the job kills whatever is in it.
"""
import os
import signal
import subprocess
import sys
import time


WINDOWS = os.name == 'nt'
WAIT_SECS = 10.0


class Job:
    """Windows: a Job Object the child is put in, killed with it when closed (KILL_ON_JOB_CLOSE)."""

    def __init__(self, child):
        import ctypes
        from ctypes import wintypes
        self.k = k = ctypes.WinDLL('kernel32', use_last_error=True)
        k.CreateJobObjectW.restype = wintypes.HANDLE
        k.OpenProcess.restype = wintypes.HANDLE
        self.h = k.CreateJobObjectW(None, None)

        class Basic(ctypes.Structure):
            _fields_ = [('a', ctypes.c_int64), ('b', ctypes.c_int64), ('flags', wintypes.DWORD), ('min', ctypes.c_size_t),
                        ('max', ctypes.c_size_t), ('active', wintypes.DWORD), ('affinity', ctypes.c_size_t),
                        ('prio', wintypes.DWORD), ('sched', wintypes.DWORD)]

        class Io(ctypes.Structure):
            _fields_ = [(n, ctypes.c_uint64) for n in ('r', 'w', 'o', 'rb', 'wb', 'ob')]

        class Extended(ctypes.Structure):
            _fields_ = [('basic', Basic), ('io', Io), ('proc_limit', ctypes.c_size_t), ('job_limit', ctypes.c_size_t),
                        ('proc_peak', ctypes.c_size_t), ('job_peak', ctypes.c_size_t)]

        self.Extended, self.ctypes = Extended, ctypes
        info = Extended()
        info.basic.flags = 0x2000  # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
        k.SetInformationJobObject(wintypes.HANDLE(self.h), 9, ctypes.byref(info), ctypes.sizeof(info))
        p = k.OpenProcess(0x1F0FFF, False, child.pid)  # PROCESS_ALL_ACCESS
        k.AssignProcessToJobObject(wintypes.HANDLE(self.h), wintypes.HANDLE(p))
        k.CloseHandle(wintypes.HANDLE(p))

    def kb(self):  # the job's committed memory now is not given; its peak is, and it only grows
        from ctypes import wintypes
        info = self.Extended()
        self.k.QueryInformationJobObject(wintypes.HANDLE(self.h), 9, self.ctypes.byref(info), self.ctypes.sizeof(info), None)
        return info.job_peak // 1024

    def close(self):  # once: the handle value may be reused after
        from ctypes import wintypes
        if self.h:
            self.k.CloseHandle(wintypes.HANDLE(self.h))
            self.h = None


def rss_kb(pid):
    out = subprocess.run(['ps', '-o', 'rss=', '-g', str(os.getpgid(pid))], capture_output=True, text=True).stdout
    return sum(int(x) for x in out.split() if x.isdigit())


def exiting(pid):
    """macOS: the process is on its way out already (ps state E)"""
    return 'E' in subprocess.run(['ps', '-o', 'stat=', '-p', str(pid)], capture_output=True, text=True).stdout


def end(child, job=None):
    """Kills the child and its group; False when it is still there after WAIT_SECS"""
    crashed = not WINDOWS and child.poll() is None and exiting(child.pid)
    if job:
        job.close()
    else:
        try:
            os.killpg(child.pid, signal.SIGKILL)
        except (ProcessLookupError, PermissionError):
            pass
    try:
        child.wait(timeout=WAIT_SECS)
        return True
    except subprocess.TimeoutExpired:
        print(f'run_capped: pid {child.pid} is stuck exiting, needs a reboot'
              + (' (it was exiting before it was killed: the test crashed or ended by itself)' if crashed else ''),
              file=sys.stderr, flush=True)
        return False


def stop(signum, frame):
    raise KeyboardInterrupt


def main():
    argv = sys.argv[1:]
    mem_gb, secs, log = 4.0, 1800.0, None
    while argv and argv[0] != '--':
        flag, val = argv[0], argv[1]
        argv = argv[2:]
        if flag == '--mem-gb':
            mem_gb = float(val)
        elif flag == '--secs':
            secs = float(val)
        elif flag == '--log':
            log = open(val, 'a')
    cmd = argv[1:]
    for sig in (signal.SIGTERM, getattr(signal, 'SIGHUP', None)):
        if sig is not None:
            signal.signal(sig, stop)
    child = subprocess.Popen(cmd) if WINDOWS else subprocess.Popen(cmd, start_new_session=True)
    job = Job(child) if WINDOWS else None
    started = time.time()
    try:
        code, t0, peak = watch(child, mem_gb, secs, log, job)
    except KeyboardInterrupt:
        code, t0, peak = 130, started, 0
        print('run_capped: interrupted, killing the test', file=sys.stderr, flush=True)
    finally:
        end(child, job)
    if code < 0:
        code = 128 - code
    print(f'run_capped: exit {code}, {time.time() - t0:.0f} s, peak {peak / 1048576:.2f} GB', file=sys.stderr)
    return code


def watch(child, mem_gb, secs, log, job=None):
    t0 = last_log = time.time()
    peak = 0
    code = None
    while code is None:
        time.sleep(0.5)
        code = child.poll()
        if code is not None:
            break
        try:
            kb = job.kb() if job else rss_kb(child.pid)
        except (ProcessLookupError, OSError):
            continue
        peak = max(peak, kb)
        now = time.time()
        if log and now - last_log >= 10:
            print(f'{now - t0:7.0f}s rss {kb / 1048576:.2f} GB', file=log, flush=True)
            last_log = now
        why = 125 if kb > mem_gb * 1048576 else 124 if now - t0 > secs else None
        if why:
            print(f'run_capped: killed ({"memory" if why == 125 else "time"}: {kb / 1048576:.2f} GB, '
                  f'{now - t0:.0f} s)', file=sys.stderr, flush=True)
            code = why  # main kills it
    return code, t0, peak


if __name__ == '__main__':
    sys.exit(main())
