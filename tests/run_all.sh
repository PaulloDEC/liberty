#!/bin/sh
# Run every differential test; prints one summary line per test file.
# (t_fe.py, the front-end programs' screen-by-screen comparison, takes about an hour: run it
# on its own, optionally with a program name, e.g. "python3 port/tests/t_fe.py harry9")
cd "$(dirname "$0")/../.."
for t in port/tests/t_*.py; do
  case "$t" in *t_fe.py) continue ;; esac
  echo "== $t"
  timeout 900 python3 -I "$t" 2>&1 | grep -E "passed|FAIL" | grep -v "^$"
done
