"""Runs a differential script against a probe built with the address sanitizer (macOS; tests/test_differential.cpp
under ASan, docs/testing.md): the interpreter itself, not the virtual environment's launcher, started again with
ASan's runtime (MCG_ASAN_RUNTIME) put in first, the environment's packages on its path.

    .venv/bin/python -I tests/differential/asan_python.py tests/differential/<script>.py [args]
"""
import os
import sys
import sysconfig

script, args = sys.argv[1], sys.argv[2:]
app = os.path.join(sys.base_prefix, 'Resources', 'Python.app', 'Contents', 'MacOS', 'Python')
python = app if os.path.exists(app) else getattr(sys, '_base_executable', sys.executable)
env = dict(os.environ, DYLD_INSERT_LIBRARIES=os.environ['MCG_ASAN_RUNTIME'], MCG_SITE_PACKAGES=sysconfig.get_paths()['purelib'], MCG_ASAN_PYTHON=python,
           ASAN_OPTIONS=os.environ.get('ASAN_OPTIONS', 'detect_leaks=0'))
boot = ('import runpy, sys; sys.path.insert(0, {site!r}); sys.argv = {argv!r}; '
        'runpy.run_path({script!r}, run_name="__main__")').format(site=sysconfig.get_paths()['purelib'],
                                                                   argv=[script] + args, script=script)
os.execve(python, [python, '-I', '-c', boot], env)
