#!/bin/sh
# Long end-to-end runs (minutes): every demo to its end, and random play on every mission.
cd "$(dirname "$0")/../.."
for mi in 1 2 3 4; do timeout 3000 python3 -I port/tests/t_e2e.py 20000 $mi 1 | tail -1; done
for mi in 1 2 3 4; do timeout 3000 python3 -I port/tests/t_e2e_play.py 4000 $mi $mi $mi | tail -1; done
